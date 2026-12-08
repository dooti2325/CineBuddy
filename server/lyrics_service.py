from bisect import bisect_right
from collections import OrderedDict
import re
from typing import List, Optional, Tuple

import aiohttp
from anyascii import anyascii

TIMESTAMP_RE = re.compile(r"\[(\d{1,3}):(\d{2}(?:\.\d{1,3})?)\]")
INLINE_TAG_RE = re.compile(r"<\d{1,3}:\d{2}(?:\.\d{1,3})?>")
MULTI_SPACE_RE = re.compile(r"\s+")
SPACE_BEFORE_PUNCT_RE = re.compile(r"\s+([,.!?;:])")

SMART_PUNCT_MAP = str.maketrans({
    "\u2018": "'",
    "\u2019": "'",
    "\u201c": '"',
    "\u201d": '"',
    "\u2013": "-",
    "\u2014": "-",
    "\u2026": "...",
    "\u00a0": " ",
})


def clean_lyric_text(raw: str) -> str:
    """Normalizes punctuation, spelling spacing, and ASCII for OLED rendering."""
    text = INLINE_TAG_RE.sub("", raw).translate(SMART_PUNCT_MAP)
    text = anyascii(text)
    text = MULTI_SPACE_RE.sub(" ", text).strip()
    text = SPACE_BEFORE_PUNCT_RE.sub(r"\1", text)
    if text and text[0].islower():
        text = text[0].upper() + text[1:]
    return text


class LyricsService:
    """Async LRCLIB client with connection pooling, LRU cache, and LRC parser."""

    def __init__(self, cache_size: int = 50) -> None:
        self.base_url = "https://lrclib.net/api"
        self.headers = {
            "User-Agent": "CineLyric/2.0 (https://github.com/dooti2325/CineLyrics)"
        }
        self._session: Optional[aiohttp.ClientSession] = None
        self._cache: OrderedDict[Tuple[str, str], List[dict]] = OrderedDict()
        self._cache_size = cache_size

    async def _get_session(self) -> aiohttp.ClientSession:
        if self._session is None or self._session.closed:
            timeout = aiohttp.ClientTimeout(total=5)
            self._session = aiohttp.ClientSession(timeout=timeout, headers=self.headers)
        return self._session

    async def close(self) -> None:
        if self._session and not self._session.closed:
            await self._session.close()
            self._session = None

    async def fetch_lyrics(
        self,
        track_name: str,
        artist_name: str,
        album_name: Optional[str] = None,
        duration_ms: Optional[int] = None,
    ) -> List[dict]:
        cache_key = (track_name.lower().strip(), artist_name.lower().strip())
        if cache_key in self._cache:
            self._cache.move_to_end(cache_key)
            return self._cache[cache_key]

        params = {"track_name": track_name, "artist_name": artist_name}
        if album_name:
            params["album_name"] = album_name
        if duration_ms:
            params["duration"] = duration_ms // 1000

        parsed: List[dict] = []
        try:
            session = await self._get_session()
            async with session.get(f"{self.base_url}/get", params=params) as resp:
                if resp.status == 200:
                    data = await resp.json()
                    if data.get("syncedLyrics"):
                        parsed = self.parse_lrc(data["syncedLyrics"])

            if not parsed and (album_name or duration_ms):
                fallback = {"track_name": track_name, "artist_name": artist_name}
                async with session.get(f"{self.base_url}/get", params=fallback) as resp:
                    if resp.status == 200:
                        data = await resp.json()
                        if data.get("syncedLyrics"):
                            parsed = self.parse_lrc(data["syncedLyrics"])

            if not parsed:
                search_params = {"q": f"{track_name} {artist_name}"}
                async with session.get(f"{self.base_url}/search", params=search_params) as resp:
                    if resp.status == 200:
                        results = await resp.json()
                        if isinstance(results, list):
                            for item in results:
                                if item.get("syncedLyrics"):
                                    parsed = self.parse_lrc(item["syncedLyrics"])
                                    break
        except Exception as exc:
            print(f"[Lyrics] LRCLIB fetch error: {exc}")

        if parsed:
            self._cache[cache_key] = parsed
            if len(self._cache) > self._cache_size:
                self._cache.popitem(last=False)

        return parsed

    @staticmethod
    def parse_lrc(lrc_text: str, ascii_clean: bool = False) -> List[dict]:
        if not lrc_text:
            return []

        lyrics: List[dict] = []
        for raw_line in lrc_text.splitlines():
            line = raw_line.strip()
            if not line:
                continue

            matches = list(TIMESTAMP_RE.finditer(line))
            if not matches:
                continue

            text_part = TIMESTAMP_RE.sub("", line).strip()
            text_part = INLINE_TAG_RE.sub("", text_part).strip()
            if not text_part:
                continue
            final_text = clean_lyric_text(text_part) if ascii_clean else text_part

            for m in matches:
                minutes = int(m.group(1))
                seconds = float(m.group(2))
                lyrics.append({
                    "time": round(minutes * 60 + seconds, 3),
                    "text": final_text,
                })

        lyrics.sort(key=lambda item: item["time"])
        return lyrics

    @staticmethod
    def get_current_and_next_line(
        parsed_lyrics: List[dict], progress_seconds: float
    ) -> Tuple[Optional[dict], Optional[dict]]:
        if not parsed_lyrics:
            return None, None

        times = [line["time"] for line in parsed_lyrics]
        idx = bisect_right(times, progress_seconds) - 1
        if idx < 0:
            return None, parsed_lyrics[0]
        next_line = parsed_lyrics[idx + 1] if idx + 1 < len(parsed_lyrics) else None
        return parsed_lyrics[idx], next_line

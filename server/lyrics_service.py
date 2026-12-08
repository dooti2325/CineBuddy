import re
from typing import List, Optional, Tuple

import aiohttp
from anyascii import anyascii

LRC_LINE_RE = re.compile(r"\[(\d{2}):(\d{2}\.\d{2,3})\](.*)")


class LyricsService:
    """Async LRCLIB client and LRC parser."""

    def __init__(self) -> None:
        self.base_url = "https://lrclib.net/api"
        self.headers = {
            "User-Agent": "CineLyric/2.0 (https://github.com/dooti2325/CineLyrics)"
        }

    async def fetch_lyrics(
        self,
        track_name: str,
        artist_name: str,
        album_name: Optional[str] = None,
        duration_ms: Optional[int] = None,
    ) -> List[dict]:
        params = {"track_name": track_name, "artist_name": artist_name}
        if album_name:
            params["album_name"] = album_name
        if duration_ms:
            params["duration"] = duration_ms // 1000

        timeout = aiohttp.ClientTimeout(total=5)
        try:
            async with aiohttp.ClientSession(timeout=timeout, headers=self.headers) as session:
                async with session.get(f"{self.base_url}/get", params=params) as resp:
                    if resp.status == 200:
                        data = await resp.json()
                        if data.get("syncedLyrics"):
                            return self.parse_lrc(data["syncedLyrics"])

                if album_name or duration_ms:
                    fallback = {"track_name": track_name, "artist_name": artist_name}
                    async with session.get(f"{self.base_url}/get", params=fallback) as resp:
                        if resp.status == 200:
                            data = await resp.json()
                            if data.get("syncedLyrics"):
                                return self.parse_lrc(data["syncedLyrics"])

                search_params = {"q": f"{track_name} {artist_name}"}
                async with session.get(f"{self.base_url}/search", params=search_params) as resp:
                    if resp.status == 200:
                        results = await resp.json()
                        if isinstance(results, list):
                            for item in results:
                                if item.get("syncedLyrics"):
                                    return self.parse_lrc(item["syncedLyrics"])
        except Exception as exc:
            print(f"[Lyrics] LRCLIB fetch error: {exc}")

        return []

    @staticmethod
    def parse_lrc(lrc_text: str) -> List[dict]:
        if not lrc_text:
            return []

        lyrics: List[dict] = []
        for raw_line in lrc_text.splitlines():
            match = LRC_LINE_RE.match(raw_line.strip())
            if not match:
                continue
            minutes = int(match.group(1))
            seconds = float(match.group(2))
            text = match.group(3).strip()
            if not text:
                continue
            lyrics.append({
                "time": round(minutes * 60 + seconds, 3),
                "text": anyascii(text),
            })

        lyrics.sort(key=lambda item: item["time"])
        return lyrics

    @staticmethod
    def get_current_and_next_line(
        parsed_lyrics: List[dict], progress_seconds: float
    ) -> Tuple[Optional[dict], Optional[dict]]:
        if not parsed_lyrics:
            return None, None

        current_line = None
        next_line = None
        for idx, line in enumerate(parsed_lyrics):
            if line["time"] <= progress_seconds:
                current_line = line
                next_line = parsed_lyrics[idx + 1] if idx + 1 < len(parsed_lyrics) else None
            else:
                break
        return current_line, next_line

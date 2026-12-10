from collections import OrderedDict
import asyncio
from typing import List, Optional, Tuple

import aiohttp

from lyrics_service import clean_lyric_text


class LyricsTranslator:
    """Async batched lyric translator with per-track caching and spelling cleanup."""

    ENDPOINT = "https://translate.googleapis.com/translate_a/single"

    def __init__(self, cache_size: int = 50) -> None:
        self._session: Optional[aiohttp.ClientSession] = None
        self._cache: OrderedDict[Tuple[str, str], List[dict]] = OrderedDict()
        self._cache_size = cache_size

    async def _get_session(self) -> aiohttp.ClientSession:
        if self._session is None or self._session.closed:
            timeout = aiohttp.ClientTimeout(total=8)
            self._session = aiohttp.ClientSession(timeout=timeout)
        return self._session

    async def close(self) -> None:
        if self._session and not self._session.closed:
            await self._session.close()
            self._session = None

    async def _translate_single(self, text: str, target_lang: str) -> str:
        params = {
            "client": "gtx",
            "sl": "auto",
            "tl": target_lang,
            "dt": "t",
            "q": text,
        }
        try:
            session = await self._get_session()
            async with session.get(self.ENDPOINT, params=params) as resp:
                if resp.status == 200:
                    data = await resp.json(content_type=None)
                    if isinstance(data, list) and data and isinstance(data[0], list):
                        joined = "".join(
                            seg[0] for seg in data[0] if isinstance(seg, list) and seg and seg[0]
                        ).strip()
                        if joined:
                            return joined
        except Exception as exc:
            print(f"[Translator] Single line error: {exc}")
        return text

    async def _translate_batch(self, lines: List[str], target_lang: str) -> List[str]:
        if not lines:
            return []
        joined = "\n".join(lines)
        params = {
            "client": "gtx",
            "sl": "auto",
            "tl": target_lang,
            "dt": "t",
            "q": joined,
        }
        try:
            session = await self._get_session()
            async with session.get(self.ENDPOINT, params=params) as resp:
                if resp.status == 200:
                    data = await resp.json(content_type=None)
                    if isinstance(data, list) and data and isinstance(data[0], list):
                        translated_text = "".join(
                            seg[0] for seg in data[0] if isinstance(seg, list) and seg and seg[0]
                        )
                        split_lines = [ln.strip() for ln in translated_text.splitlines() if ln.strip()]
                        if len(split_lines) == len(lines):
                            return split_lines
        except Exception as exc:
            print(f"[Translator] Batch error: {exc}")

        # Fallback: translate unique lines in this chunk concurrently
        unique = list(dict.fromkeys(lines))
        translated_unique = await asyncio.gather(
            *(self._translate_single(u, target_lang) for u in unique)
        )
        mapping = dict(zip(unique, translated_unique))
        return [mapping.get(line, line) for line in lines]

    async def translate_lyrics(
        self, track_id: str, parsed_lyrics: List[dict], target_lang: str
    ) -> List[dict]:
        """Translates parsed lyric lines to target_lang, or cleans original if 'off'."""
        if not parsed_lyrics:
            return []

        if not target_lang or target_lang == "off":
            return [
                {"time": item["time"], "text": clean_lyric_text(item["text"])}
                for item in parsed_lyrics
            ]

        cache_key = (track_id or "", target_lang)
        if track_id and cache_key in self._cache:
            self._cache.move_to_end(cache_key)
            return self._cache[cache_key]

        # Translate in chunks of 25 lines to keep URL query size safe
        raw_texts = [item["text"] for item in parsed_lyrics]
        translated_texts: List[str] = []
        chunk_size = 20
        for i in range(0, len(raw_texts), chunk_size):
            chunk = raw_texts[i : i + chunk_size]
            res = await self._translate_batch(chunk, target_lang)
            translated_texts.extend(res)

        output = [
            {"time": parsed_lyrics[idx]["time"], "text": clean_lyric_text(translated_texts[idx])}
            for idx in range(len(parsed_lyrics))
        ]

        if track_id:
            self._cache[cache_key] = output
            if len(self._cache) > self._cache_size:
                self._cache.popitem(last=False)

        return output

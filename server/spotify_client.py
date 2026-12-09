import asyncio
import json
import os
import time
from typing import Any, Optional, Tuple

import spotipy
from spotipy.cache_handler import CacheFileHandler, MemoryCacheHandler
from spotipy.exceptions import SpotifyException
from spotipy.oauth2 import SpotifyOAuth

from config import (
    CACHE_PATH,
    SPOTIFY_CACHE_INFO,
    SPOTIFY_CLIENT_ID,
    SPOTIFY_CLIENT_SECRET,
    SPOTIFY_REDIRECT_URI,
    SPOTIFY_SCOPES,
)


class SpotifyClient:
    """Manages Spotify OAuth, playback state polling, and playback control."""

    def __init__(self) -> None:
        self.sp: Optional[spotipy.Spotify] = None
        self.auth_manager: Optional[SpotifyOAuth] = None
        self.cache_handler: Any = None
        self.rate_limited_until: float = 0.0
        self._init_client()

    def _init_client(self) -> None:
        if not SPOTIFY_CLIENT_ID or not SPOTIFY_CLIENT_SECRET:
            return

        if SPOTIFY_CACHE_INFO:
            try:
                token_info = json.loads(SPOTIFY_CACHE_INFO)
                self.cache_handler = MemoryCacheHandler(token_info=token_info)
                print("[Spotify] Using MemoryCacheHandler from SPOTIFY_CACHE_INFO")
            except json.JSONDecodeError:
                print("[Spotify] Invalid SPOTIFY_CACHE_INFO JSON; falling back to .cache")
                self.cache_handler = CacheFileHandler(cache_path=CACHE_PATH)
        else:
            self.cache_handler = CacheFileHandler(cache_path=CACHE_PATH)

        self.auth_manager = SpotifyOAuth(
            client_id=SPOTIFY_CLIENT_ID,
            client_secret=SPOTIFY_CLIENT_SECRET,
            redirect_uri=SPOTIFY_REDIRECT_URI,
            scope=SPOTIFY_SCOPES,
            cache_handler=self.cache_handler,
            open_browser=False,
            show_dialog=True,
        )

        cached_token = self.cache_handler.get_cached_token()
        if not cached_token:
            print("[Spotify] No cached token found. Visit /login to authenticate.")
            return

        try:
            if self.auth_manager.validate_token(cached_token):
                self.sp = spotipy.Spotify(
                    auth_manager=self.auth_manager,
                    retries=0,
                    status_retries=0,
                    backoff_factor=0,
                )
                print("[Spotify] Authenticated with cached token.")
            else:
                print("[Spotify] Cached token expired/invalid. Visit /login to re-authenticate.")
        except Exception as exc:
            print(f"[Spotify] Token validation failed ({exc}). Visit /login.")
            self.sp = None

    def get_auth_url(self) -> str:
        if not self.auth_manager:
            self._init_client()
        return self.auth_manager.get_authorize_url() if self.auth_manager else ""

    def exchange_code(self, code: str) -> Tuple[bool, str, str]:
        if not self.auth_manager:
            self._init_client()
        if not self.auth_manager:
            return False, "Spotify credentials not configured in .env", ""

        try:
            token_info = self.auth_manager.get_access_token(code, as_dict=True)
            self.sp = spotipy.Spotify(
                auth_manager=self.auth_manager,
                retries=0,
                status_retries=0,
                backoff_factor=0,
            )
            return True, "Authenticated successfully", json.dumps(token_info)
        except Exception as exc:
            return False, str(exc), ""

    def is_authenticated(self) -> bool:
        if not self.sp or not self.auth_manager or not self.cache_handler:
            return False
        token = self.cache_handler.get_cached_token()
        return bool(token and self.auth_manager.validate_token(token))

    def is_rate_limited(self) -> int:
        rem = int(self.rate_limited_until - time.monotonic())
        return max(0, rem)

    def _get_current_playback_sync(self) -> Optional[dict]:
        if not self.sp or self.is_rate_limited() > 0:
            return None
        try:
            return self.sp.current_playback()
        except SpotifyException as exc:
            if exc.http_status == 429:
                retry_after = int((exc.headers or {}).get("Retry-After", 60))
                self.rate_limited_until = time.monotonic() + retry_after
                print(f"[Spotify] Rate limited (429). Cooling down for {retry_after}s.")
                return None
            err = str(exc)
            if "invalid_client" in err or "invalid_grant" in err:
                print(f"[Spotify] Token rejected ({err}); clearing .cache")
                if os.path.exists(CACHE_PATH):
                    try:
                        os.remove(CACHE_PATH)
                    except OSError:
                        pass
                self.sp = None
            else:
                print(f"[Spotify] Playback fetch error: {exc}")
            return None
        except Exception as exc:
            print(f"[Spotify] Playback fetch error: {exc}")
            return None

    def get_track_info(self) -> Optional[dict]:
        playback = self._get_current_playback_sync()
        if not playback or not playback.get("item"):
            return None

        item = playback["item"]
        artists = item.get("artists") or []
        artist_name = ", ".join(a.get("name", "") for a in artists if a.get("name")) or "Unknown Artist"
        album_name = (item.get("album") or {}).get("name", "")

        return {
            "id": item.get("id", ""),
            "name": item.get("name", "Unknown Track"),
            "artist": artist_name,
            "album": album_name,
            "progress_ms": playback.get("progress_ms", 0),
            "duration_ms": item.get("duration_ms", 0),
            "is_playing": playback.get("is_playing", False),
            "device": (playback.get("device") or {}).get("name", ""),
        }

    async def get_track_info_async(self) -> Optional[dict]:
        return await asyncio.to_thread(self.get_track_info)

    def control_playback(self, action: str) -> Tuple[bool, str]:
        """Executes play/pause toggle, next, or previous on the active Spotify device."""
        if not self.sp:
            return False, "Spotify is not authenticated"

        try:
            if action == "toggle":
                playback = self.sp.current_playback()
                if playback and playback.get("is_playing"):
                    self.sp.pause_playback()
                    return True, "Paused playback"
                self.sp.start_playback()
                return True, "Resumed playback"
            if action == "next":
                self.sp.next_track()
                return True, "Skipped to next track"
            if action == "previous":
                self.sp.previous_track()
                return True, "Went to previous track"
            return False, f"Unknown media action: {action}"
        except Exception as exc:
            return False, str(exc)

    async def control_playback_async(self, action: str) -> Tuple[bool, str]:
        return await asyncio.to_thread(self.control_playback, action)

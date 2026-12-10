import asyncio
import json
import os
import time
from contextlib import asynccontextmanager
from typing import Optional

from fastapi import FastAPI, HTTPException, Query, WebSocket, WebSocketDisconnect, status
from fastapi.responses import FileResponse, HTMLResponse, RedirectResponse
from pydantic import BaseModel

from config import DEVICE_WS_TOKEN
from director import Director
from lyrics_service import LyricsService
from spotify_client import SpotifyClient
from translator import LyricsTranslator
from ws_manager import WebSocketManager

STATIC_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "static")

spotify = SpotifyClient()
lyrics_service = LyricsService()
translator = LyricsTranslator()
director = Director()
ws_manager = WebSocketManager(max_connections=10)

# Shared playback & device state
_state = {
    "track": None,
    "track_id": None,
    "raw_lyrics": [],
    "parsed_lyrics": [],
    "last_lyric_time": -999,
    "last_playing": False,
    "last_payload": None,
    "sync_progress_ms": 0,
    "sync_monotonic": 0.0,
    "force_poll": False,
    "device": {
        "mode": "lyrics",
        "clock_face": "modern",
        "translate_to": "en",
        "world_cities": [
            {"label": "IST", "offset": 19800},
            {"label": "LON", "offset": 0},
            {"label": "NYC", "offset": -18000},
            {"label": "TYO", "offset": 32400},
        ],
    },
}


class WorldCityItem(BaseModel):
    label: str
    offset: int


class DeviceControlRequest(BaseModel):
    mode: Optional[str] = None
    clock_face: Optional[str] = None
    clock_format: Optional[str] = None
    animation: Optional[str] = None
    translate_to: Optional[str] = None
    world_cities: Optional[list[WorldCityItem]] = None


async def _build_current_packet(track: dict, progress_sec: float | None = None) -> tuple[dict, dict | None, dict]:
    """Fetches lyrics on track change and composes the current lyric packet."""
    if track["id"] != _state["track_id"]:
        print(f"[Sync] New track: {track['name']} - {track['artist']}")
        _state["track_id"] = track["id"]
        raw = await lyrics_service.fetch_lyrics(
            track["name"],
            track["artist"],
            track.get("album"),
            track.get("duration_ms"),
        )
        _state["raw_lyrics"] = raw
        _state["parsed_lyrics"] = await translator.translate_lyrics(
            track["id"], raw, _state["device"]["translate_to"]
        )
        _state["last_lyric_time"] = -999
        print(f"[Sync] Loaded {len(_state['parsed_lyrics'])} synced lyric lines (lang={_state['device']['translate_to']})")

    if progress_sec is None:
        progress_sec = track.get("progress_ms", 0) / 1000.0

    # Small 0.15s lookahead compensates for WS + OLED frame latency
    parsed = _state["parsed_lyrics"]
    if parsed:
        cur_line, next_line = lyrics_service.get_current_and_next_line(parsed, progress_sec + 0.15)
    else:
        cur_line, next_line = None, None

    if not cur_line:
        cur_line = {"time": -1, "text": f"{track['name']} - {track['artist']}"}
        next_line = {"time": -1, "text": ""}

    return cur_line, next_line, director.compose_packet(cur_line, next_line, track)


def _paused_packet(track: dict | None = None) -> dict:
    return {
        "type": "lyric",
        "time": -1,
        "lyric": track["name"] if track else "Paused",
        "next": track["artist"] if track else "Waiting for Spotify",
        "animation": "fade",
        "emotion": "Calm",
        "scene": "Verse",
        "font": "Medium",
        "shake": False,
        "duration": 5000,
        "title": track["name"] if track else "",
        "artist": track["artist"] if track else "",
        "is_playing": False,
    }


async def spotify_polling_loop() -> None:
    """Polls Spotify every ~0.8s and interpolates lyric timing every 0.1s for crisp sync."""
    last_spotify_poll = 0.0

    while True:
        try:
            now = time.monotonic()
            if ws_manager.active_connections and spotify.is_authenticated():
                # Refresh ground-truth playback state from Spotify every 2.5s (or immediately on media action)
                if _state["force_poll"] or (now - last_spotify_poll) >= 2.5:
                    _state["force_poll"] = False
                    last_spotify_poll = now
                    track = await spotify.get_track_info_async()
                    _state["track"] = track
                    if track and track.get("is_playing"):
                        _state["sync_progress_ms"] = track.get("progress_ms", 0)
                        _state["sync_monotonic"] = time.monotonic()

                track = _state["track"]
                if track and track.get("is_playing"):
                    state_changed = not _state["last_playing"]
                    _state["last_playing"] = True
                    elapsed_ms = (time.monotonic() - _state["sync_monotonic"]) * 1000.0
                    est_progress_sec = (_state["sync_progress_ms"] + elapsed_ms) / 1000.0

                    cur_line, _, payload = await _build_current_packet(track, est_progress_sec)
                    if cur_line["time"] != _state["last_lyric_time"] or state_changed:
                        _state["last_lyric_time"] = cur_line["time"]
                        _state["last_payload"] = payload
                        await ws_manager.broadcast(payload)
                elif _state["last_playing"]:
                    _state["last_playing"] = False
                    _state["last_lyric_time"] = -999
                    payload = _paused_packet(track)
                    _state["last_payload"] = payload
                    await ws_manager.broadcast(payload)
        except Exception as exc:
            print(f"[Loop] Error: {exc}")

        await asyncio.sleep(0.1)


@asynccontextmanager
async def lifespan(_: FastAPI):
    task = asyncio.create_task(spotify_polling_loop())
    try:
        yield
    finally:
        task.cancel()
        await lyrics_service.close()
        await translator.close()


app = FastAPI(title="CineLyric v2 Server", lifespan=lifespan)


@app.websocket("/ws")
async def websocket_endpoint(websocket: WebSocket, token: str = Query(None)):
    if DEVICE_WS_TOKEN and token != DEVICE_WS_TOKEN:
        await websocket.close(code=status.WS_1008_POLICY_VIOLATION)
        return

    if not await ws_manager.connect(websocket):
        return

    try:
        if spotify.is_authenticated():
            track = await spotify.get_track_info_async()
            if track and track.get("is_playing"):
                _, _, payload = await _build_current_packet(track)
            else:
                payload = _paused_packet(track)
            await websocket.send_text(json.dumps(payload))
        # Sync custom world cities & current display mode on connect
        await websocket.send_text(
            json.dumps({
                "type": "control",
                "world_cities": _state["device"]["world_cities"],
                "clock_face": _state["device"]["clock_face"],
                "mode": _state["device"]["mode"],
            })
        )
    except Exception as exc:
        print(f"[WS] Initial push failed: {exc}")

    try:
        while True:
            raw = await websocket.receive_text()
            try:
                msg = json.loads(raw)
            except json.JSONDecodeError:
                continue

            if msg.get("type") == "media":
                action = msg.get("action", "")
                if action in {"toggle", "next", "previous"}:
                    ok, detail = await spotify.control_playback_async(action)
                    _state["force_poll"] = True
                    print(f"[WS->Spotify] {action}: {ok} ({detail})")
                    await websocket.send_text(
                        json.dumps({"type": "media_ack", "action": action, "ok": ok, "detail": detail})
                    )
    except WebSocketDisconnect:
        ws_manager.disconnect(websocket)
    except Exception as exc:
        print(f"[WS] Connection closed: {exc}")
        ws_manager.disconnect(websocket)


@app.get("/")
async def dashboard(code: str = Query(None), error: str = Query(None)):
    if code or error:
        return await _handle_auth_callback(code, error)

    is_auth = spotify.is_authenticated()
    if ws_manager.active_connections or spotify.is_rate_limited() > 0:
        track = _state.get("track")
    elif is_auth:
        track = await spotify.get_track_info_async()
        _state["track"] = track
    else:
        track = None

    status_badge = (
        '<span style="color:#34d399;font-weight:700;">Connected</span>'
        if is_auth
        else '<span style="color:#f87171;font-weight:700;">Not Connected</span>'
    )

    if track:
        state_label = "Playing" if track["is_playing"] else "Paused"
        track_block = f"""
        <div class="box info">
            <div class="label">Currently {state_label} ({track['device'] or 'Spotify'})</div>
            <div class="title">{track['name']}</div>
            <div class="sub">{track['artist']} &bull; {track['album']}</div>
            <div class="controls">
                <button onclick="sendMedia('previous')">Prev</button>
                <button onclick="sendMedia('toggle')">Play / Pause</button>
                <button onclick="sendMedia('next')">Next</button>
            </div>
        </div>
        """
    elif is_auth:
        track_block = """
        <div class="box">
            <p class="sub">Spotify is connected. Start playing a song on any Spotify app, then refresh.</p>
            <div class="controls">
                <button onclick="sendMedia('previous')">Prev</button>
                <button onclick="sendMedia('toggle')">Play / Pause</button>
                <button onclick="sendMedia('next')">Next</button>
            </div>
        </div>
        """
    else:
        track_block = """
        <div class="box warn">
            <p style="margin:0 0 12px 0;">Connect your Spotify account to enable playback sync and media controls.</p>
            <a class="btn primary" href="/login">Connect Spotify</a>
        </div>
        """

    return HTMLResponse(
        f"""<!DOCTYPE html>
<html>
<head>
    <title>CineLyric v2</title>
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <style>
        body {{ font-family: system-ui, sans-serif; background: #0c0f17; color: #f1f5f9; max-width: 720px; margin: 40px auto; padding: 0 20px; }}
        .card {{ background: #161c2d; border: 1px solid #26314d; border-radius: 14px; padding: 20px; margin-bottom: 16px; }}
        .row {{ display: flex; justify-content: space-between; align-items: center; margin-bottom: 16px; }}
        .box {{ background: #101522; border: 1px solid #26314d; border-radius: 10px; padding: 16px; margin-bottom: 16px; }}
        .box.info {{ border-color: #0284c7; }}
        .box.warn {{ border-color: #b91c1c; }}
        .label {{ color: #38bdf8; font-size: 0.85rem; margin-bottom: 4px; }}
        .title {{ font-size: 1.25rem; font-weight: 700; }}
        .sub {{ color: #94a3b8; margin-top: 4px; }}
        .controls {{ display: flex; gap: 10px; margin-top: 14px; }}
        button, .btn {{ background: #1e293b; color: #f1f5f9; border: 1px solid #334155; padding: 8px 14px; border-radius: 8px; cursor: pointer; text-decoration: none; font-weight: 600; display: inline-block; }}
        button:hover, .btn:hover {{ background: #334155; }}
        .btn.primary {{ background: #1db954; border-color: #1db954; color: #fff; }}
        #msg {{ color: #94a3b8; font-size: 0.85rem; margin-top: 10px; }}
        code {{ background: #101522; padding: 2px 6px; border-radius: 4px; color: #38bdf8; }}
    </style>
</head>
<body>
    <h1>CineLyric v2</h1>
    <div class="card">
        <div class="row">
            <strong>Spotify Status</strong>
            {status_badge}
        </div>
        {track_block}
        <a class="btn primary" href="/app">Open Mobile Remote</a>
        <a class="btn" href="/login">Re-authenticate Spotify</a>
        <a class="btn" href="/docs">API Docs</a>
        <div id="msg"></div>
    </div>
    <div class="card">
        <div class="row" style="margin-bottom:6px;">
            <strong>WebSocket Endpoint</strong>
            <span>{len(ws_manager.active_connections)} / {ws_manager.max_connections} connected</span>
        </div>
        <code>ws://&lt;host&gt;:8000/ws</code>
    </div>
    <script>
        async function sendMedia(action) {{
            const res = await fetch('/api/media/' + action, {{ method: 'POST' }});
            const data = await res.json();
            document.getElementById('msg').textContent = data.message || data.detail || JSON.stringify(data);
        }}
    </script>
</body>
</html>"""
    )


@app.get("/login")
async def login():
    auth_url = spotify.get_auth_url()
    if not auth_url:
        return HTMLResponse("<h3>Spotify credentials missing in server/.env</h3>", status_code=500)
    return RedirectResponse(auth_url)


@app.get("/callback")
async def callback(code: str = Query(None), error: str = Query(None)):
    return await _handle_auth_callback(code, error)


async def _handle_auth_callback(code: str | None, error: str | None):
    if error:
        return HTMLResponse(f"<h2>Spotify Auth Error</h2><p>{error}</p><a href='/'>Back</a>", status_code=400)
    if not code:
        return HTMLResponse("<h2>Missing authorization code</h2><a href='/'>Back</a>", status_code=400)

    ok, msg, token_json = spotify.exchange_code(code)
    if not ok:
        return HTMLResponse(f"<h2>Token Exchange Failed</h2><p>{msg}</p><a href='/login'>Try Again</a>", status_code=400)

    return HTMLResponse(
        f"""<!DOCTYPE html>
<html>
<body style="font-family:system-ui,sans-serif;background:#0c0f17;color:#f1f5f9;padding:40px;max-width:680px;margin:auto;">
    <h2 style="color:#34d399;">Spotify Connected</h2>
    <p>Token cached locally in <code>server/.cache</code>.</p>
    <p style="color:#94a3b8;font-size:0.9rem;">For Render deployment, copy this into <code>SPOTIFY_CACHE_INFO</code>:</p>
    <textarea readonly style="width:100%;height:90px;background:#101522;color:#34d399;padding:10px;border-radius:8px;border:1px solid #334155;">{token_json}</textarea>
    <p style="margin-top:20px;"><a href="/" style="color:#38bdf8;">Return to Dashboard</a></p>
</body>
</html>"""
    )


@app.get("/app")
async def mobile_app():
    return FileResponse(os.path.join(STATIC_DIR, "mobile.html"), media_type="text/html")


@app.get("/manifest.json")
async def manifest():
    return FileResponse(os.path.join(STATIC_DIR, "manifest.json"), media_type="application/manifest+json")


@app.get("/api/status")
async def api_status():
    is_auth = spotify.is_authenticated()
    if ws_manager.active_connections or spotify.is_rate_limited() > 0:
        track = _state.get("track")
    elif is_auth:
        track = await spotify.get_track_info_async()
        _state["track"] = track
    else:
        track = None
    last_payload = _state.get("last_payload") or {}
    return {
        "authenticated": is_auth,
        "ws_clients": len(ws_manager.active_connections),
        "track": track,
        "current_lyric": last_payload.get("lyric", ""),
        "device": _state["device"],
    }


@app.post("/api/device/control")
async def api_device_control(req: DeviceControlRequest):
    payload: dict = {"type": "control"}
    if req.mode in {"lyrics", "clock"}:
        _state["device"]["mode"] = req.mode
        payload["mode"] = req.mode
    if req.clock_face in {"modern", "analog", "world", "binary", "next"}:
        if req.clock_face != "next":
            _state["device"]["clock_face"] = req.clock_face
        _state["device"]["mode"] = "clock"
        payload["clock_face"] = req.clock_face
    if req.clock_format == "toggle":
        payload["clock_format"] = "toggle"
    if req.animation == "next":
        payload["animation"] = "next"
    if req.translate_to in {"off", "en", "es", "fr", "de"}:
        _state["device"]["translate_to"] = req.translate_to
        if _state["raw_lyrics"]:
            _state["parsed_lyrics"] = await translator.translate_lyrics(
                _state["track_id"] or "", _state["raw_lyrics"], req.translate_to
            )
            _state["last_lyric_time"] = -999
    if req.world_cities:
        cleaned = [
            {"label": c.label.strip()[:7].upper(), "offset": int(c.offset)}
            for c in req.world_cities[:4]
            if c.label.strip()
        ]
        if cleaned:
            _state["device"]["world_cities"] = cleaned
            _state["device"]["clock_face"] = "world"
            _state["device"]["mode"] = "clock"
            payload["world_cities"] = cleaned

    if len(payload) > 1:
        await ws_manager.broadcast(payload)
    return {"status": "ok", "broadcasted": payload, "device": _state["device"]}


@app.post("/api/media/{action}")
async def api_media(action: str):
    if action not in {"toggle", "next", "previous"}:
        raise HTTPException(status_code=400, detail="Action must be toggle, next, or previous")
    ok, message = await spotify.control_playback_async(action)
    if not ok:
        raise HTTPException(status_code=400, detail=message)
    return {"status": "ok", "action": action, "message": message}

import os
from dotenv import load_dotenv

BASE_DIR = os.path.dirname(os.path.abspath(__file__))
load_dotenv(os.path.join(BASE_DIR, ".env"))

SPOTIFY_CLIENT_ID = os.getenv("SPOTIFY_CLIENT_ID", "").strip()
SPOTIFY_CLIENT_SECRET = os.getenv("SPOTIFY_CLIENT_SECRET", "").strip()
SPOTIFY_REDIRECT_URI = os.getenv(
    "SPOTIFY_REDIRECT_URI", "http://127.0.0.1:8000/callback"
).strip()
SPOTIFY_CACHE_INFO = os.getenv("SPOTIFY_CACHE_INFO", "").strip() or None
DEVICE_WS_TOKEN = os.getenv("DEVICE_WS_TOKEN", "").strip()

SPOTIFY_SCOPES = "user-read-playback-state user-modify-playback-state"
CACHE_PATH = os.path.join(BASE_DIR, ".cache")

if not SPOTIFY_CLIENT_ID or not SPOTIFY_CLIENT_SECRET:
    print("[Config] WARNING: SPOTIFY_CLIENT_ID or SPOTIFY_CLIENT_SECRET not set in .env")

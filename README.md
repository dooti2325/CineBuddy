# CineLyric v2 – Real-Time Synced Lyrics & Media Controller

A rebuilt real-time lyrics display system using an **ESP8266** (NodeMCU / Wemos D1 Mini) and a **1.3" SH1106 128×64 I²C OLED**, backed by a **Python FastAPI** server that syncs with **Spotify**, fetches time-synced lyrics from **LRCLIB**, and supports hardware media controls over WebSockets.

## Project Structure

- `server/` – Python FastAPI backend (Spotify OAuth + playback control, LRCLIB async lyrics, emotion/animation director, WebSocket server)
- `firmware/CineLyric/` – Arduino IDE sketch for ESP8266 (OLED animations, 4 clock faces, WebSocket client, Wi-Fi provisioning portal, touch media controls)
- `mobile/` – Native Android (Kotlin + Jetpack Compose) remote control & Wi-Fi setup app

---

## 1. Backend Setup (`server/`)

### Prerequisites
- Python 3.9+
- A [Spotify Developer](https://developer.spotify.com/dashboard) app (Spotify Premium required for playback control)

### Installation
1. Open a terminal in `server/` and install dependencies:
   ```bash
   pip install -r requirements.txt
   ```
2. Copy `.env.example` to `.env` and fill in `SPOTIFY_CLIENT_ID`, `SPOTIFY_CLIENT_SECRET`, and `SPOTIFY_REDIRECT_URI` (e.g., `http://127.0.0.1:8000/callback`).
3. Start the server:
   ```bash
   python -m uvicorn app:app --host 0.0.0.0 --port 8000
   ```
4. Open `http://127.0.0.1:8000` in your browser and click **Connect Spotify** (grants `user-read-playback-state` and `user-modify-playback-state`).

---

## 2. ESP8266 Firmware Setup (`firmware/CineLyric/`)

### Wiring (NodeMCU / Wemos D1 Mini)
| Pin | ESP8266 Pin | Notes |
| --- | --- | --- |
| OLED `VCC` | `3.3V` | |
| OLED `GND` | `GND` | |
| OLED `SDA` | `D2` (`GPIO 4`) | Configurable in `config.h` |
| OLED `SCL` | `D1` (`GPIO 5`) | Configurable in `config.h` |
| Touch Pad (Media) | `D5` (`GPIO 14`) | Active-HIGH TTP223 (`INPUT_ACTIVE_LOW false`) |

### Arduino IDE Libraries
Install via **Library Manager**:
- **U8g2** (by oliver)
- **ArduinoJson** (by Benoit Blanchon)
- **WebSockets** (by Markus Sattler)

### Configuration & Flashing
1. Open `firmware/CineLyric/CineLyric.ino` in Arduino IDE.
2. *(Optional)* Copy `secrets.h.example` to `secrets.h` with your Wi-Fi & server host (`SECRET_WS_HOST` = your PC LAN IP, `SECRET_WS_PORT` = `8000`, or `cinelyrics.onrender.com` / `443`).
3. Select your ESP8266 board (e.g., **NodeMCU 1.0 (ESP-12E Module)**) and upload.
4. **Zero-Code Wi-Fi Setup**: If Wi-Fi isn't configured (or you hold the `D5` button for 1.5s on boot), the ESP8266 starts the **`CineLyric-Setup`** Wi-Fi AP (`192.168.4.1`) so you can configure Wi-Fi and server host from your phone.

### Touch & Mobile App Controls
- **Touch Pad (`D5` – Media)**:
  - **Single tap**: Play / Pause
  - **Double tap**: Next Track
  - **Long press (>650ms)**: Previous Track
- **Mobile Remote App (`/app` or Android APK in `mobile/`)**:
  - **Web / PWA**: Open `http://<your-pc-ip>:8000/app` (or `https://cinelyrics.onrender.com/app`) on your phone.
  - **Native Android APK**: Download from **GitHub → Releases** (built via `.github/workflows/build-apk.yml`) to switch **Lyrics ↔ Clock**, choose clock faces (**Modern / Analog / Matrix / Binary**), toggle **12H / 24H**, cycle animations, select **Lyric Translation** (`Off`, `EN`, `ES`, `FR`, `DE`), control Spotify, and provision ESP8266 Wi-Fi (`CineLyric-Setup`).

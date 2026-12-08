#ifndef CONFIG_H
#define CONFIG_H

#if __has_include("secrets.h")
#include "secrets.h"
#endif

#ifndef SECRET_WIFI_SSID
#define SECRET_WIFI_SSID ""
#endif
#ifndef SECRET_WIFI_PASSWORD
#define SECRET_WIFI_PASSWORD ""
#endif
#ifndef SECRET_WS_TOKEN
#define SECRET_WS_TOKEN ""
#endif
#ifndef SECRET_WS_HOST
#define SECRET_WS_HOST "cinelyrics.onrender.com"
#endif
#ifndef SECRET_WS_PORT
#define SECRET_WS_PORT 443
#endif

const char* const DEFAULT_WIFI_SSID = SECRET_WIFI_SSID;
const char* const DEFAULT_WIFI_PASSWORD = SECRET_WIFI_PASSWORD;
const char* const WEBSOCKET_TOKEN = SECRET_WS_TOKEN;
const char* const WEBSOCKET_HOST = SECRET_WS_HOST;
const int WEBSOCKET_PORT = SECRET_WS_PORT;
const char* const WEBSOCKET_PATH = "/ws";

// ESP8266 (NodeMCU / Wemos D1 Mini) I2C Pins for 1.3" SH1106 128x64 OLED
// D2 = GPIO 4 (SDA), D1 = GPIO 5 (SCL)
#define OLED_SDA 4
#define OLED_SCL 5

// Touch Pad (D5 = GPIO 14): Media Controls (Play/Pause, Next, Prev)
// Set INPUT_ACTIVE_LOW to false for active-HIGH capacitive touch modules (TTP223).
#define INPUT_PIN 14
#define INPUT_ACTIVE_LOW false

// NTP Timezone Offset in seconds (e.g., IST +05:30 = 19800, UTC = 0)
#define TIMEZONE_OFFSET_SEC 19800

// Display Modes
enum DisplayMode {
    MODE_LYRICS,
    MODE_CLOCK
};

// Captive Portal AP Name
#define SETUP_AP_SSID "CineLyric-Setup"

// Display timing
#define TARGET_FPS 30
#define FRAME_INTERVAL_MS (1000 / TARGET_FPS)

#endif // CONFIG_H

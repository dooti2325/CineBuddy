#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <Wire.h>
#include "animations.h"
#include "clock_display.h"
#include "config.h"
#include "ws_client.h"

static DisplayMode currentMode = MODE_LYRICS;
static unsigned long lastFrameMs = 0;
static unsigned long lastWifiRetryMs = 0;
static bool wsStarted = false;
static WiFiEventHandler disconnectHandler;

// Button / Touch debounce & gesture state (D5)
static bool lastRawInput = false;
static bool debouncedInput = false;
static unsigned long lastDebounceMs = 0;
static unsigned long pressStartMs = 0;
static unsigned long lastReleaseMs = 0;
static int tapCount = 0;
static bool longPressHandled = false;

void setDisplayMode(DisplayMode mode) {
    currentMode = mode;
    Serial.printf("[Mode] Switched to %s\n", currentMode == MODE_CLOCK ? "CLOCK" : "LYRICS");
}

static bool readInputActive() {
    bool raw = digitalRead(INPUT_PIN);
    return INPUT_ACTIVE_LOW ? (raw == LOW) : (raw == HIGH);
}

static void handleInputGestures() {
    bool raw = readInputActive();
    if (raw != lastRawInput) {
        lastDebounceMs = millis();
        lastRawInput = raw;
    }

    if ((millis() - lastDebounceMs) > 40) {
        if (raw != debouncedInput) {
            debouncedInput = raw;
            if (debouncedInput) {
                pressStartMs = millis();
                longPressHandled = false;
            } else if (!longPressHandled) {
                tapCount++;
                lastReleaseMs = millis();
            }
        }

        if (debouncedInput && !longPressHandled && (millis() - pressStartMs > 650)) {
            longPressHandled = true;
            tapCount = 0;
            Serial.println("[Media] Long press -> previous");
            showToast("<< Prev Track");
            wsSendMediaAction("previous");
        }
    }

    if (tapCount > 0 && !debouncedInput && (millis() - lastReleaseMs > 500)) {
        if (tapCount == 1) {
            Serial.println("[Media] Single tap -> toggle");
            showToast("Play / Pause");
            wsSendMediaAction("toggle");
        }
        if (tapCount == 2) {
            Serial.println("[Media] Double tap -> next");
            showToast("Next Track >>");
            wsSendMediaAction("next");
        }
        tapCount = 0;
    }
}

static bool connectWifi(const char* ssid, const char* pass, unsigned long timeoutMs = 15000) {
    if (!ssid || strlen(ssid) == 0) {
        Serial.println("[WiFi] No SSID configured in secrets.h");
        return false;
    }

    Serial.printf("[WiFi] Connecting to %s...\n", ssid);
    disconnectHandler = WiFi.onStationModeDisconnected([](const WiFiEventStationModeDisconnected& evt) {
        Serial.printf("\n[WiFi] Disconnected, reason=%d\n", evt.reason);
    });

    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    WiFi.disconnect();
    delay(100);
    WiFi.begin(ssid, pass);

    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - start) < timeoutMs) {
        delay(250);
        Serial.print(".");
    }
    Serial.println();

    if (WiFi.status() == WL_CONNECTED) {
        Serial.printf("[WiFi] Connected! IP: %s (RSSI: %d dBm)\n",
                      WiFi.localIP().toString().c_str(), WiFi.RSSI());
        return true;
    }

    Serial.printf("[WiFi] Connection failed (status=%d).\n", WiFi.status());
    return false;
}

void setup() {
    Serial.begin(115200);
    delay(500);
    Serial.println("\n=== CineLyric v2 | ESP8266 ===");

    pinMode(INPUT_PIN, INPUT_ACTIVE_LOW ? INPUT_PULLUP : INPUT);

    Wire.begin(OLED_SDA, OLED_SCL);
    displayInit();

    showStatusScreen("CineLyric v2", "Connecting Wi-Fi...");
    if (connectWifi(DEFAULT_WIFI_SSID, DEFAULT_WIFI_PASSWORD)) {
        showStatusScreen("Wi-Fi OK", WiFi.localIP().toString().c_str());
        clockInit();
        delay(800);
        wsSetup(WEBSOCKET_HOST, WEBSOCKET_PORT);
        wsStarted = true;
    } else {
        showStatusScreen("Wi-Fi Offline", "Retrying...");
        delay(1000);
    }
}

void loop() {
    handleInputGestures();

    if (WiFi.status() == WL_CONNECTED) {
        if (!wsStarted) {
            clockInit();
            wsSetup(WEBSOCKET_HOST, WEBSOCKET_PORT);
            wsStarted = true;
        }
        wsLoop();
    } else if (millis() - lastWifiRetryMs > 30000) {
        lastWifiRetryMs = millis();
        if (strlen(DEFAULT_WIFI_SSID) > 0) {
            Serial.printf("[WiFi] Retrying %s...\n", DEFAULT_WIFI_SSID);
            WiFi.disconnect();
            WiFi.begin(DEFAULT_WIFI_SSID, DEFAULT_WIFI_PASSWORD);
        }
    }

    unsigned long now = millis();
    if (now - lastFrameMs >= FRAME_INTERVAL_MS) {
        lastFrameMs = now;
        if (currentMode == MODE_CLOCK) {
            updateClockDisplay(wsIsConnected());
        } else {
            updateAnimation(wsIsConnected());
        }
    }
}

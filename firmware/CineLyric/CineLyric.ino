#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <Wire.h>
#include "animations.h"
#include "clock_display.h"
#include "config.h"
#include "wifi_portal.h"
#include "ws_client.h"

static DeviceConfig deviceCfg;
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
    if (currentMode == MODE_CLOCK) {
        clockForceRedraw();
    }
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
        Serial.println("[WiFi] No SSID configured.");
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

    bool hasCfg = loadDeviceConfig(deviceCfg);

    // Hold D5 touch pad for 1.5s on boot to open Wi-Fi Setup AP
    bool forcePortal = false;
    if (readInputActive()) {
        showStatusScreen("Hold for Setup", "Wi-Fi Config AP");
        unsigned long holdStart = millis();
        while (readInputActive() && (millis() - holdStart) < 1600) {
            delay(50);
        }
        if ((millis() - holdStart) >= 1500) {
            forcePortal = true;
        }
    }

    if (forcePortal || !hasCfg) {
        startCaptivePortal(deviceCfg);
        showStatusScreen("Wi-Fi Setup AP", SETUP_AP_SSID);
        return;
    }

    showStatusScreen("CineLyric v2", "Connecting Wi-Fi...");
    if (connectWifi(deviceCfg.ssid.c_str(), deviceCfg.pass.c_str())) {
        showStatusScreen("Wi-Fi OK", WiFi.localIP().toString().c_str());
        clockInit();
        delay(800);
        wsSetup(deviceCfg.wsHost.c_str(), deviceCfg.wsPort);
        wsStarted = true;
    } else {
        showStatusScreen("Wi-Fi Offline", "Retrying...");
        delay(1000);
    }
}

void loop() {
    if (isCaptivePortalActive()) {
        loopCaptivePortal();
        return;
    }

    handleInputGestures();

    if (WiFi.status() == WL_CONNECTED) {
        if (!wsStarted) {
            clockInit();
            wsSetup(deviceCfg.wsHost.c_str(), deviceCfg.wsPort);
            wsStarted = true;
        }
        wsLoop();
    } else if (millis() - lastWifiRetryMs > 15000) {
        lastWifiRetryMs = millis();
        if (deviceCfg.ssid.length() > 0) {
            Serial.printf("[WiFi] Retrying %s...\n", deviceCfg.ssid.c_str());
            WiFi.disconnect();
            WiFi.begin(deviceCfg.ssid.c_str(), deviceCfg.pass.c_str());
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

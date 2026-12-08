#include "wifi_portal.h"
#include <ArduinoJson.h>
#include <DNSServer.h>
#include <ESP8266WebServer.h>
#include <ESP8266WiFi.h>
#include <LittleFS.h>
#include "config.h"

static const char* CONFIG_FILE = "/config.json";
static DNSServer dnsServer;
static ESP8266WebServer webServer(80);
static bool portalActive = false;
static DeviceConfig portalCfg;

bool loadDeviceConfig(DeviceConfig& cfg) {
    cfg.ssid = DEFAULT_WIFI_SSID;
    cfg.pass = DEFAULT_WIFI_PASSWORD;
    cfg.wsHost = WEBSOCKET_HOST;
    cfg.wsPort = WEBSOCKET_PORT;

    if (!LittleFS.begin()) {
        Serial.println("[FS] LittleFS mount failed, formatting...");
        if (!LittleFS.format() || !LittleFS.begin()) {
            Serial.println("[FS] LittleFS unavailable, using defaults");
            return cfg.ssid.length() > 0;
        }
    }

    if (!LittleFS.exists(CONFIG_FILE)) {
        return cfg.ssid.length() > 0;
    }

    File f = LittleFS.open(CONFIG_FILE, "r");
    if (!f) {
        return cfg.ssid.length() > 0;
    }

#if ARDUINOJSON_VERSION_MAJOR >= 7
    JsonDocument doc;
#else
    StaticJsonDocument<512> doc;
#endif
    DeserializationError err = deserializeJson(doc, f);
    f.close();
    if (err) {
        Serial.printf("[FS] Config parse error: %s\n", err.c_str());
        return cfg.ssid.length() > 0;
    }

    const char* s = doc["ssid"] | "";
    if (strlen(s) > 0) {
        cfg.ssid = s;
        cfg.pass = doc["pass"] | "";
    }
    const char* h = doc["wsHost"] | "";
    if (strlen(h) > 0) {
        cfg.wsHost = h;
    }
    int p = doc["wsPort"] | 0;
    if (p > 0) {
        cfg.wsPort = p;
    }
    return cfg.ssid.length() > 0;
}

bool saveDeviceConfig(const DeviceConfig& cfg) {
    if (!LittleFS.begin()) {
        return false;
    }
    File f = LittleFS.open(CONFIG_FILE, "w");
    if (!f) {
        return false;
    }

#if ARDUINOJSON_VERSION_MAJOR >= 7
    JsonDocument doc;
#else
    StaticJsonDocument<512> doc;
#endif
    doc["ssid"] = cfg.ssid;
    doc["pass"] = cfg.pass;
    doc["wsHost"] = cfg.wsHost;
    doc["wsPort"] = cfg.wsPort;

    serializeJson(doc, f);
    f.close();
    return true;
}

static void handleRoot() {
    String html = F(
        "<!DOCTYPE html><html><head><meta name='viewport' content='width=device-width,initial-scale=1'>"
        "<title>CineLyric Setup</title><style>"
        "body{font-family:system-ui,sans-serif;background:#0c0f17;color:#f1f5f9;max-width:420px;margin:30px auto;padding:0 16px;}"
        ".card{background:#161c2d;border:1px solid #26314d;border-radius:12px;padding:20px;}"
        "label{display:block;margin-top:12px;font-size:0.9rem;color:#94a3b8;}"
        "input{width:100%;box-sizing:border-box;padding:10px;margin-top:4px;border-radius:8px;border:1px solid #334155;background:#0f172a;color:#f1f5f9;}"
        "button{width:100%;margin-top:18px;padding:12px;border:0;border-radius:8px;background:#1db954;color:#fff;font-weight:700;cursor:pointer;}"
        "</style></head><body><div class='card'><h2>CineLyric Setup</h2>"
        "<form method='POST' action='/save'>"
        "<label>Wi-Fi SSID</label><input name='ssid' required value='"
    );
    html += portalCfg.ssid;
    html += F("'><label>Wi-Fi Password</label><input name='pass' type='password' value='");
    html += portalCfg.pass;
    html += F("'><label>Server Host (IP or domain)</label><input name='wsHost' required value='");
    html += portalCfg.wsHost;
    html += F("'><label>Server Port (8000 local / 443 Render)</label><input name='wsPort' type='number' required value='");
    html += String(portalCfg.wsPort);
    html += F("'><button type='submit'>Save &amp; Reboot</button></form></div></body></html>");
    webServer.send(200, "text/html", html);
}

static void handleSave() {
    DeviceConfig nextCfg;
    nextCfg.ssid = webServer.arg("ssid");
    nextCfg.pass = webServer.arg("pass");
    nextCfg.wsHost = webServer.arg("wsHost");
    nextCfg.wsPort = webServer.arg("wsPort").toInt();
    if (nextCfg.wsPort <= 0) nextCfg.wsPort = 8000;

    nextCfg.ssid.trim();
    nextCfg.wsHost.trim();

    saveDeviceConfig(nextCfg);
    LittleFS.end();
    webServer.send(200, "text/html",
                   "<html><body style='font-family:system-ui;background:#0c0f17;color:#34d399;padding:40px;text-align:center;'>"
                   "<h2>Saved! Rebooting CineLyric...</h2></body></html>");
    delay(1000);
    ESP.restart();
}

void startCaptivePortal(const DeviceConfig& currentCfg) {
    portalCfg = currentCfg;
    WiFi.mode(WIFI_AP);
    WiFi.softAP(SETUP_AP_SSID);
    IPAddress apIP = WiFi.softAPIP();
    Serial.printf("[Portal] AP '%s' started at %s\n", SETUP_AP_SSID, apIP.toString().c_str());

    dnsServer.start(53, "*", apIP);
    webServer.on("/", HTTP_GET, handleRoot);
    webServer.on("/save", HTTP_POST, handleSave);
    webServer.onNotFound(handleRoot);
    webServer.begin();
    portalActive = true;
}

void loopCaptivePortal() {
    if (!portalActive) return;
    dnsServer.processNextRequest();
    webServer.handleClient();
}

bool isCaptivePortalActive() {
    return portalActive;
}

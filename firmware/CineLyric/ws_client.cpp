#include "ws_client.h"
#include <Arduino.h>
#include <ArduinoJson.h>
#include <WebSocketsClient.h>
#include "animations.h"
#include "clock_display.h"
#include "config.h"

extern void setDisplayMode(DisplayMode mode);

static WebSocketsClient webSocket;
static bool connected = false;

static void onWsEvent(WStype_t type, uint8_t* payload, size_t length) {
    switch (type) {
        case WStype_DISCONNECTED:
            connected = false;
            Serial.printf("[WS] Disconnected (heap=%u)\n", (unsigned int)ESP.getFreeHeap());
            break;
        case WStype_CONNECTED:
            connected = true;
            Serial.printf("[WS] Connected: %.*s\n", (int)length, (char*)payload);
            break;
        case WStype_TEXT: {
#if ARDUINOJSON_VERSION_MAJOR >= 7
            JsonDocument doc;
#else
            StaticJsonDocument<1024> doc;
#endif
            DeserializationError err = deserializeJson(doc, payload, length);
            if (err) {
                Serial.printf("[WS] JSON error: %s\n", err.c_str());
                return;
            }

            const char* msgType = doc["type"] | "lyric";
            if (strcmp(msgType, "media_ack") == 0) {
                Serial.printf("[WS] Media ACK: %s (%s)\n", doc["action"] | "", doc["detail"] | "");
                return;
            }
            if (strcmp(msgType, "control") == 0) {
                const char* mode = doc["mode"] | "";
                if (strcmp(mode, "clock") == 0) {
                    setDisplayMode(MODE_CLOCK);
                } else if (strcmp(mode, "lyrics") == 0) {
                    setDisplayMode(MODE_LYRICS);
                }
                const char* face = doc["clock_face"] | "";
                if (strlen(face) > 0) {
                    clockSetFace(face);
                    setDisplayMode(MODE_CLOCK);
                }
                if (strcmp(doc["clock_format"] | "", "toggle") == 0) {
                    clockToggleFormat();
                }
                if (strcmp(doc["animation"] | "", "next") == 0) {
                    cycleAnimation();
                    showToast("Anim Changed");
                }
                if (doc["world_cities"].is<JsonArray>()) {
                    JsonArray arr = doc["world_cities"].as<JsonArray>();
                    int idx = 0;
                    for (JsonObject item : arr) {
                        if (idx >= 4) break;
                        const char* lbl = item["label"] | "";
                        long off = item["offset"] | 0L;
                        if (strlen(lbl) > 0) {
                            clockSetWorldCity(idx, lbl, off);
                        }
                        idx++;
                    }
                    clockSetFace("world");
                    setDisplayMode(MODE_CLOCK);
                }
                return;
            }

            AnimPacket pkt;
            memset(&pkt, 0, sizeof(pkt));
            strncpy(pkt.lyric, doc["lyric"] | "", sizeof(pkt.lyric) - 1);
            strncpy(pkt.nextLyric, doc["next"] | "", sizeof(pkt.nextLyric) - 1);
            strncpy(pkt.animType, doc["animation"] | "fade", sizeof(pkt.animType) - 1);
            strncpy(pkt.font, doc["font"] | "Medium", sizeof(pkt.font) - 1);
            strncpy(pkt.title, doc["title"] | "", sizeof(pkt.title) - 1);
            strncpy(pkt.artist, doc["artist"] | "", sizeof(pkt.artist) - 1);
            pkt.duration = doc["duration"] | 5000;
            pkt.shake = doc["shake"] | false;
            pkt.isPlaying = doc["is_playing"] | false;

            if (strlen(pkt.lyric) == 0 && strlen(pkt.title) > 0) {
                strncpy(pkt.lyric, pkt.title, sizeof(pkt.lyric) - 1);
            }

            setAnimationState(pkt);
            break;
        }
        default:
            break;
    }
}

void wsSetup(const char* host, int port) {
    String cleanHost = host;
    cleanHost.replace("https://", "");
    cleanHost.replace("http://", "");
    cleanHost.replace("wss://", "");
    cleanHost.replace("ws://", "");
    cleanHost.trim();
    while (cleanHost.endsWith("/")) {
        cleanHost.remove(cleanHost.length() - 1);
    }

    String path = WEBSOCKET_PATH;
    if (strlen(WEBSOCKET_TOKEN) > 0) {
        path += "?token=";
        path += WEBSOCKET_TOKEN;
    }

    if (port == 443) {
        Serial.printf("[WS] Connecting WSS %s:%d%s\n", cleanHost.c_str(), port, path.c_str());
        webSocket.beginSSL(cleanHost.c_str(), port, path.c_str());
    } else {
        Serial.printf("[WS] Connecting WS %s:%d%s\n", cleanHost.c_str(), port, path.c_str());
        webSocket.begin(cleanHost.c_str(), port, path.c_str());
    }

    webSocket.onEvent(onWsEvent);
    webSocket.setReconnectInterval(5000);
    webSocket.enableHeartbeat(15000, 3000, 2);
}

void wsLoop() {
    webSocket.loop();
}

bool wsIsConnected() {
    return connected;
}

void wsSendMediaAction(const char* action) {
    if (!connected) {
        Serial.println("[WS] Cannot send media action: disconnected");
        return;
    }
    char buf[96];
    snprintf(buf, sizeof(buf), "{\"type\":\"media\",\"action\":\"%s\"}", action);
    webSocket.sendTXT(buf);
}

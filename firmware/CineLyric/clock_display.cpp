#include "clock_display.h"
#include <ESP8266WiFi.h>
#include <math.h>
#include <time.h>
#include "animations.h"
#include "config.h"

static bool use24Hour = false;
static int currentFace = CLOCK_MODERN;

static const char* const FACE_NAMES[] = {"Modern", "Analog", "Flip", "Binary"};

void clockInit() {
    configTime(TIMEZONE_OFFSET_SEC, 0, "pool.ntp.org", "time.nist.gov");
    Serial.println("[Clock] NTP time sync configured");
}

void clockToggleFormat() {
    use24Hour = !use24Hour;
    Serial.printf("[Clock] Format -> %s\n", use24Hour ? "24H" : "12H");
}

void clockCycleFace() {
    currentFace = (currentFace + 1) % CLOCK_FACE_COUNT;
    Serial.printf("[Clock] Face -> %s\n", FACE_NAMES[currentFace]);
}

void clockSetFace(const char* name) {
    if (!name) return;
    if (strcasecmp(name, "next") == 0) {
        clockCycleFace();
        return;
    }
    for (int i = 0; i < CLOCK_FACE_COUNT; i++) {
        if (strcasecmp(name, FACE_NAMES[i]) == 0) {
            currentFace = i;
            Serial.printf("[Clock] Face -> %s\n", FACE_NAMES[currentFace]);
            return;
        }
    }
}

const char* clockGetFaceName() {
    return FACE_NAMES[currentFace];
}

static int displayHour(const struct tm* t) {
    if (use24Hour) return t->tm_hour;
    int h = t->tm_hour % 12;
    return h == 0 ? 12 : h;
}

static void drawModernFace(const struct tm* t) {
    char timeBuf[16], secBuf[8], dateBuf[24];
    int h = displayHour(t);
    if (use24Hour) {
        snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d", h, t->tm_min);
        snprintf(secBuf, sizeof(secBuf), "%02d", t->tm_sec);
    } else {
        snprintf(timeBuf, sizeof(timeBuf), "%2d:%02d", h, t->tm_min);
        snprintf(secBuf, sizeof(secBuf), "%02d %s", t->tm_sec, t->tm_hour >= 12 ? "PM" : "AM");
    }

    u8g2.setFont(u8g2_font_logisoso24_tn);
    int tw = u8g2.getStrWidth(timeBuf);
    int timeX = use24Hour ? (128 - tw) / 2 - 10 : (128 - tw) / 2 - 14;
    if (timeX < 4) timeX = 4;
    u8g2.drawStr(timeX, 42, timeBuf);

    u8g2.setFont(u8g2_font_6x12_tr);
    u8g2.drawStr(timeX + tw + 4, 42, secBuf);

    strftime(dateBuf, sizeof(dateBuf), "%a, %b %d", t);
    int dw = u8g2.getStrWidth(dateBuf);
    u8g2.drawStr((128 - dw) / 2, 56, dateBuf);

    // 60-second progress bar
    int barW = (t->tm_sec * 128) / 59;
    u8g2.drawBox(0, 62, barW, 2);
}

static void drawAnalogFace(const struct tm* t) {
    const int cx = 33, cy = 37, r = 24;
    u8g2.drawCircle(cx, cy, r);

    // 12 hour tick marks
    for (int i = 0; i < 12; i++) {
        float ang = (i * 30.0f - 90.0f) * DEG_TO_RAD;
        int x1 = cx + (int)(cosf(ang) * (r - 3));
        int y1 = cy + (int)(sinf(ang) * (r - 3));
        int x2 = cx + (int)(cosf(ang) * (r - 1));
        int y2 = cy + (int)(sinf(ang) * (r - 1));
        u8g2.drawLine(x1, y1, x2, y2);
    }

    // Hour hand
    float hAng = (((t->tm_hour % 12) + t->tm_min / 60.0f) * 30.0f - 90.0f) * DEG_TO_RAD;
    u8g2.drawLine(cx, cy, cx + (int)(cosf(hAng) * 12), cy + (int)(sinf(hAng) * 12));

    // Minute hand
    float mAng = ((t->tm_min + t->tm_sec / 60.0f) * 6.0f - 90.0f) * DEG_TO_RAD;
    u8g2.drawLine(cx, cy, cx + (int)(cosf(mAng) * 18), cy + (int)(sinf(mAng) * 18));

    // Second hand
    float sAng = (t->tm_sec * 6.0f - 90.0f) * DEG_TO_RAD;
    u8g2.drawLine(cx, cy, cx + (int)(cosf(sAng) * 20), cy + (int)(sinf(sAng) * 20));
    u8g2.drawDisc(cx, cy, 2);

    // Digital readout on right half
    char hm[12], dayStr[12], dateStr[12];
    snprintf(hm, sizeof(hm), "%02d:%02d", displayHour(t), t->tm_min);
    strftime(dayStr, sizeof(dayStr), "%A", t);
    strftime(dateStr, sizeof(dateStr), "%b %d", t);

    u8g2.setFont(u8g2_font_helvB14_tr);
    u8g2.drawStr(66, 33, hm);

    u8g2.setFont(u8g2_font_6x12_tr);
    u8g2.drawStr(66, 47, dayStr);
    u8g2.drawStr(66, 59, dateStr);
}

static void drawFlipFace(const struct tm* t) {
    char hBuf[4], mBuf[4], sBuf[8], dateBuf[20];
    snprintf(hBuf, sizeof(hBuf), "%02d", displayHour(t));
    snprintf(mBuf, sizeof(mBuf), "%02d", t->tm_min);
    snprintf(sBuf, sizeof(sBuf), "%02d", t->tm_sec);

    // Two flip cards: Hours (x=10) & Minutes (x=58)
    u8g2.drawRFrame(10, 15, 42, 34, 4);
    u8g2.drawRFrame(58, 15, 42, 34, 4);

    u8g2.setFont(u8g2_font_logisoso24_tn);
    int hw = u8g2.getStrWidth(hBuf);
    int mw = u8g2.getStrWidth(mBuf);
    u8g2.drawStr(10 + (42 - hw) / 2, 44, hBuf);
    u8g2.drawStr(58 + (42 - mw) / 2, 44, mBuf);

    // Split-flap horizontal seam
    u8g2.setDrawColor(0);
    u8g2.drawHLine(11, 32, 40);
    u8g2.drawHLine(59, 32, 40);
    u8g2.setDrawColor(1);

    // Blinking colon
    if ((t->tm_sec % 2) == 0) {
        u8g2.drawDisc(55, 27, 1);
        u8g2.drawDisc(55, 37, 1);
    }

    // Seconds badge & AM/PM on right
    u8g2.drawRFrame(104, 21, 20, 22, 3);
    u8g2.setFont(u8g2_font_6x12_tr);
    u8g2.drawStr(108, 33, sBuf);
    if (!use24Hour) {
        u8g2.setFont(u8g2_font_5x7_tr);
        u8g2.drawStr(109, 41, t->tm_hour >= 12 ? "PM" : "AM");
    }

    strftime(dateBuf, sizeof(dateBuf), "%a, %b %d %Y", t);
    u8g2.setFont(u8g2_font_6x12_tr);
    int dw = u8g2.getStrWidth(dateBuf);
    u8g2.drawStr((128 - dw) / 2, 61, dateBuf);
}

static void drawBinaryFace(const struct tm* t) {
    int h = displayHour(t);
    int digits[6] = {
        h / 10, h % 10,
        t->tm_min / 10, t->tm_min % 10,
        t->tm_sec / 10, t->tm_sec % 10
    };
    const int colX[6] = {16, 30, 50, 64, 84, 98};
    const int maxBits[6] = {2, 4, 3, 4, 3, 4};

    for (int c = 0; c < 6; c++) {
        for (int b = 0; b < maxBits[c]; b++) {
            int y = 46 - b * 10;
            if ((digits[c] >> b) & 1) {
                u8g2.drawDisc(colX[c], y, 3);
            } else {
                u8g2.drawCircle(colX[c], y, 3);
            }
        }
    }

    char fullBuf[16];
    snprintf(fullBuf, sizeof(fullBuf), "%02d:%02d:%02d", h, t->tm_min, t->tm_sec);
    u8g2.setFont(u8g2_font_6x12_tr);
    int fw = u8g2.getStrWidth(fullBuf);
    u8g2.drawStr((128 - fw) / 2, 61, fullBuf);
}

void updateClockDisplay(bool wsConnected) {
    u8g2.clearBuffer();

    // Top status bar
    u8g2.setFont(u8g2_font_5x7_tr);
    char header[24];
    snprintf(header, sizeof(header), "Clock: %s", FACE_NAMES[currentFace]);
    u8g2.drawStr(2, 8, header);

    const char* status = (WiFi.status() == WL_CONNECTED)
                             ? (wsConnected ? "WS OK" : "Wi-Fi")
                             : "Offline";
    int sw = u8g2.getStrWidth(status);
    u8g2.drawStr(126 - sw, 8, status);
    u8g2.drawHLine(0, 10, 128);

    time_t now = time(nullptr);
    struct tm* t = localtime(&now);

    if (!t || t->tm_year < (2020 - 1900)) {
        u8g2.setFont(u8g2_font_6x12_tr);
        const char* msg = "Syncing NTP time...";
        int mw = u8g2.getStrWidth(msg);
        u8g2.drawStr((128 - mw) / 2, 38, msg);
        u8g2.sendBuffer();
        return;
    }

    switch (currentFace) {
        case CLOCK_ANALOG:
            drawAnalogFace(t);
            break;
        case CLOCK_FLIP:
            drawFlipFace(t);
            break;
        case CLOCK_BINARY:
            drawBinaryFace(t);
            break;
        case CLOCK_MODERN:
        default:
            drawModernFace(t);
            break;
    }

    u8g2.sendBuffer();
}

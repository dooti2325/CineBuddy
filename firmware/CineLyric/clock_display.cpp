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

static void drawCenteredInBox(const char* text, int boxX, int boxW, int y) {
    int w = u8g2.getStrWidth(text);
    u8g2.drawStr(boxX + (boxW - w) / 2, y, text);
}

static void drawModernFace(const struct tm* t) {
    char timeBuf[16], secBuf[8], ampmBuf[4], dateBuf[24];
    int h = displayHour(t);
    snprintf(timeBuf, sizeof(timeBuf), use24Hour ? "%02d:%02d" : "%d:%02d", h, t->tm_min);
    snprintf(secBuf, sizeof(secBuf), "%02d", t->tm_sec);
    snprintf(ampmBuf, sizeof(ampmBuf), "%s", t->tm_hour >= 12 ? "PM" : "AM");

    u8g2.setFont(u8g2_font_logisoso24_tn);
    int tw = u8g2.getStrWidth(timeBuf);

    u8g2.setFont(u8g2_font_profont12_tr);
    int sw = u8g2.getStrWidth(secBuf);
    int sideW = sw + 2;
    int totalW = tw + 5 + sideW;
    int startX = (128 - totalW) / 2;

    u8g2.setFont(u8g2_font_logisoso24_tn);
    u8g2.drawStr(startX, 41, timeBuf);

    // Stacked seconds + AM/PM aligned to the main digits
    u8g2.setFont(u8g2_font_profont12_tr);
    u8g2.drawStr(startX + tw + 5, 29, secBuf);
    if (!use24Hour) {
        u8g2.setFont(u8g2_font_5x8_tr);
        u8g2.drawStr(startX + tw + 5, 41, ampmBuf);
    }

    // Crisp date line
    strftime(dateBuf, sizeof(dateBuf), "%a, %b %d", t);
    u8g2.setFont(u8g2_font_profont12_tr);
    drawCenteredInBox(dateBuf, 0, 128, 56);

    // 60-second progress bar
    int barW = (t->tm_sec * 128) / 59;
    u8g2.drawHLine(0, 63, 128);
    u8g2.drawBox(0, 62, barW, 2);
}

static void drawAnalogFace(const struct tm* t) {
    const int cx = 31, cy = 37, r = 23;
    u8g2.drawCircle(cx, cy, r);

    // 12 hour ticks (major ticks at 12, 3, 6, 9)
    for (int i = 0; i < 12; i++) {
        float ang = (i * 30.0f - 90.0f) * DEG_TO_RAD;
        int inner = (i % 3 == 0) ? (r - 4) : (r - 2);
        int x1 = cx + (int)(cosf(ang) * inner);
        int y1 = cy + (int)(sinf(ang) * inner);
        int x2 = cx + (int)(cosf(ang) * (r - 1));
        int y2 = cy + (int)(sinf(ang) * (r - 1));
        u8g2.drawLine(x1, y1, x2, y2);
    }

    // Hour, Minute, Second hands
    float hAng = (((t->tm_hour % 12) + t->tm_min / 60.0f) * 30.0f - 90.0f) * DEG_TO_RAD;
    u8g2.drawLine(cx, cy, cx + (int)(cosf(hAng) * 11), cy + (int)(sinf(hAng) * 11));

    float mAng = ((t->tm_min + t->tm_sec / 60.0f) * 6.0f - 90.0f) * DEG_TO_RAD;
    u8g2.drawLine(cx, cy, cx + (int)(cosf(mAng) * 17), cy + (int)(sinf(mAng) * 17));

    float sAng = (t->tm_sec * 6.0f - 90.0f) * DEG_TO_RAD;
    u8g2.drawLine(cx, cy, cx + (int)(cosf(sAng) * 19), cy + (int)(sinf(sAng) * 19));
    u8g2.drawDisc(cx, cy, 2);

    // Subtle vertical divider
    u8g2.drawVLine(61, 15, 45);

    // Right half (x = 64..126, width = 62)
    char hm[12], dayStr[12], dateStr[16];
    snprintf(hm, sizeof(hm), "%02d:%02d", displayHour(t), t->tm_min);
    strftime(dayStr, sizeof(dayStr), "%A", t);
    strftime(dateStr, sizeof(dateStr), "%b %d", t);

    u8g2.setFont(u8g2_font_helvB14_tr);
    drawCenteredInBox(hm, 64, 62, 32);

    u8g2.setFont(u8g2_font_profont11_tr);
    drawCenteredInBox(dayStr, 64, 62, 45);
    drawCenteredInBox(dateStr, 64, 62, 57);
}

static void drawFlipFace(const struct tm* t) {
    char hBuf[4], mBuf[4], sBuf[8], dateBuf[24];
    snprintf(hBuf, sizeof(hBuf), "%02d", displayHour(t));
    snprintf(mBuf, sizeof(mBuf), "%02d", t->tm_min);
    snprintf(sBuf, sizeof(sBuf), "%02d", t->tm_sec);

    // Balanced flip cards: Hours (8..48) & Minutes (54..94)
    u8g2.drawRFrame(8, 15, 40, 33, 4);
    u8g2.drawRFrame(54, 15, 40, 33, 4);

    u8g2.setFont(u8g2_font_logisoso24_tn);
    drawCenteredInBox(hBuf, 8, 40, 44);
    drawCenteredInBox(mBuf, 54, 40, 44);

    // Split-flap horizontal seam
    u8g2.setDrawColor(0);
    u8g2.drawHLine(9, 31, 38);
    u8g2.drawHLine(55, 31, 38);
    u8g2.setDrawColor(1);

    // Blinking colon
    if ((t->tm_sec % 2) == 0) {
        u8g2.drawDisc(51, 26, 1);
        u8g2.drawDisc(51, 36, 1);
    }

    // Seconds + AM/PM badge on right (98..120)
    u8g2.drawRFrame(98, 19, 22, 25, 3);
    u8g2.setFont(u8g2_font_profont12_tr);
    drawCenteredInBox(sBuf, 98, 22, 31);
    if (!use24Hour) {
        u8g2.setFont(u8g2_font_5x8_tr);
        drawCenteredInBox(t->tm_hour >= 12 ? "PM" : "AM", 98, 22, 41);
    }

    strftime(dateBuf, sizeof(dateBuf), "%a, %b %d %Y", t);
    u8g2.setFont(u8g2_font_profont11_tr);
    drawCenteredInBox(dateBuf, 0, 128, 60);
}

static void drawBinaryFace(const struct tm* t) {
    int h = displayHour(t);
    int digits[6] = {
        h / 10, h % 10,
        t->tm_min / 10, t->tm_min % 10,
        t->tm_sec / 10, t->tm_sec % 10
    };
    // Symmetrical 6-column layout centered around x=64
    const int colX[6] = {20, 34, 57, 71, 94, 108};
    const int maxBits[6] = {2, 4, 3, 4, 3, 4};

    for (int c = 0; c < 6; c++) {
        for (int b = 0; b < maxBits[c]; b++) {
            int y = 45 - b * 9;
            if ((digits[c] >> b) & 1) {
                u8g2.drawDisc(colX[c], y, 3);
            } else {
                u8g2.drawCircle(colX[c], y, 3);
            }
        }
    }

    char fullBuf[16];
    snprintf(fullBuf, sizeof(fullBuf), "%02d:%02d:%02d", h, t->tm_min, t->tm_sec);
    u8g2.setFont(u8g2_font_profont12_tr);
    drawCenteredInBox(fullBuf, 0, 128, 60);
}

void updateClockDisplay(bool wsConnected) {
    u8g2.clearBuffer();

    // Top status bar (y = 0..11)
    u8g2.setFont(u8g2_font_5x8_tr);
    char header[24];
    snprintf(header, sizeof(header), "Clock: %s", FACE_NAMES[currentFace]);
    u8g2.drawStr(2, 9, header);

    const char* status = (WiFi.status() == WL_CONNECTED)
                             ? (wsConnected ? "LIVE" : "WIFI")
                             : "OFF";
    int sw = u8g2.getStrWidth(status);
    u8g2.drawStr(126 - sw, 9, status);
    u8g2.drawHLine(0, 11, 128);

    time_t now = time(nullptr);
    struct tm* t = localtime(&now);

    if (!t || t->tm_year < (2020 - 1900)) {
        u8g2.setFont(u8g2_font_profont12_tr);
        drawCenteredInBox("Syncing NTP time...", 0, 128, 38);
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

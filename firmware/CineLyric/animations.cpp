#include "animations.h"
#include <math.h>
#include <string.h>

U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, /* reset=*/U8X8_PIN_NONE);

static AnimPacket currentPacket = {
    "CineLyric v2", "Waiting for Spotify...", "fade", "Medium", "", "", 5000, false, false
};
static unsigned long animStartMs = 0;
static int animIndex = 0;
static bool animOverridden = false;
static char toastMsg[32] = {0};
static unsigned long toastUntilMs = 0;

static const char* const ANIM_LIST[] = {
    "fade", "slide_left", "slide_up", "typewriter", "karaoke", "shake", "wave", "glitch"
};
static const int NUM_ANIMS = 8;

void showToast(const char* msg, unsigned long durationMs) {
    strncpy(toastMsg, msg, sizeof(toastMsg) - 1);
    toastMsg[sizeof(toastMsg) - 1] = '\0';
    toastUntilMs = millis() + durationMs;
}

void displayInit() {
    u8g2.begin();
    u8g2.setContrast(255);
}

void showStatusScreen(const char* line1, const char* line2) {
    u8g2.clearBuffer();
    u8g2.drawRFrame(2, 2, 124, 60, 4);

    u8g2.setFont(u8g2_font_helvB10_tr);
    int w1 = u8g2.getStrWidth(line1);
    u8g2.drawStr((128 - w1) / 2, 28, line1);

    u8g2.setFont(u8g2_font_profont12_tr);
    int w2 = u8g2.getStrWidth(line2);
    u8g2.drawStr((128 - w2) / 2, 46, line2);
    u8g2.sendBuffer();
}

static void drawTruncatedText(const char* text, int x, int y, int maxW) {
    if (u8g2.getStrWidth(text) <= maxW) {
        u8g2.drawStr(x, y, text);
        return;
    }
    char buf[64];
    strncpy(buf, text, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';
    int len = strlen(buf);
    while (len > 3) {
        buf[len - 3] = '.';
        buf[len - 2] = '.';
        buf[len - 1] = '.';
        buf[len] = '\0';
        if (u8g2.getStrWidth(buf) <= maxW) {
            break;
        }
        len--;
    }
    u8g2.drawStr(x, y, buf);
}

static int wrapText(const char* text, int maxW, char lines[3][64]) {
    for (int i = 0; i < 3; i++) lines[i][0] = '\0';

    char buf[128];
    strncpy(buf, text, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';

    int lineIdx = 0;
    char* word = strtok(buf, " ");
    while (word != nullptr && lineIdx < 3) {
        char candidate[64];
        if (lines[lineIdx][0] == '\0') {
            snprintf(candidate, sizeof(candidate), "%s", word);
        } else {
            snprintf(candidate, sizeof(candidate), "%s %s", lines[lineIdx], word);
        }

        if (u8g2.getStrWidth(candidate) <= maxW || lines[lineIdx][0] == '\0') {
            strncpy(lines[lineIdx], candidate, 63);
            lines[lineIdx][63] = '\0';
        } else {
            lineIdx++;
            if (lineIdx < 3) {
                strncpy(lines[lineIdx], word, 63);
                lines[lineIdx][63] = '\0';
            } else {
                return 4; // Overflowed 3 lines
            }
        }
        word = strtok(nullptr, " ");
    }
    return (lines[0][0] != '\0') ? (lineIdx + 1) : 0;
}

static const uint8_t* pickBestFont(const char* style, const char* text) {
    const uint8_t* candidates[3] = {
        u8g2_font_helvB14_tr,
        u8g2_font_helvB10_tr,
        u8g2_font_profont12_tr
    };
    int startIdx = 1; // Medium default
    if (strcmp(style, "Large") == 0) startIdx = 0;
    else if (strcmp(style, "Small") == 0) startIdx = 2;

    char lines[3][64];
    for (int i = startIdx; i < 3; i++) {
        u8g2.setFont(candidates[i]);
        int count = wrapText(text, 118, lines);
        if (count <= 3) {
            return candidates[i];
        }
    }
    return u8g2_font_profont12_tr;
}

static void drawWrappedCentered(const char* text, int xOff, int yOff, const uint8_t* font, int maxChars = -1) {
    u8g2.setFont(font);
    char lines[3][64];
    int lineCount = wrapText(text, 118, lines);
    if (lineCount > 3) lineCount = 3;
    if (lineCount == 0) return;

    int ascent = u8g2.getAscent();
    int descent = u8g2.getDescent(); // negative
    int lineStep = ascent - descent + 2;
    int blockH = (lineCount - 1) * lineStep + ascent;

    // Content zone: y = 13..60 (height = 47)
    int startY = 13 + (47 - blockH) / 2 + ascent + yOff;

    int remaining = maxChars;
    for (int i = 0; i < lineCount; i++) {
        char renderLine[64];
        strncpy(renderLine, lines[i], sizeof(renderLine) - 1);
        renderLine[sizeof(renderLine) - 1] = '\0';

        // Center using full line width so typewriter doesn't jitter left-to-right
        int fullW = u8g2.getStrWidth(renderLine);
        int x = (128 - fullW) / 2 + xOff;

        if (maxChars >= 0) {
            int len = strlen(renderLine);
            if (remaining <= 0) {
                continue;
            }
            if (remaining < len) {
                renderLine[remaining] = '\0';
            }
            remaining -= len;
        }
        u8g2.drawStr(x, startY + i * lineStep, renderLine);
    }
}

void cycleAnimation() {
    animIndex = (animIndex + 1) % NUM_ANIMS;
    strncpy(currentPacket.animType, ANIM_LIST[animIndex], sizeof(currentPacket.animType) - 1);
    currentPacket.animType[sizeof(currentPacket.animType) - 1] = '\0';
    animOverridden = true;
    animStartMs = millis();
}

void setAnimationState(const AnimPacket& pkt) {
    if (strcmp(currentPacket.title, pkt.title) != 0) {
        animOverridden = false;
    }
    currentPacket = pkt;
    if (animOverridden) {
        strncpy(currentPacket.animType, ANIM_LIST[animIndex], sizeof(currentPacket.animType) - 1);
        currentPacket.animType[sizeof(currentPacket.animType) - 1] = '\0';
    } else {
        for (int i = 0; i < NUM_ANIMS; i++) {
            if (strcmp(ANIM_LIST[i], currentPacket.animType) == 0) {
                animIndex = i;
                break;
            }
        }
    }
    animStartMs = millis();
}

void updateAnimation(bool wsConnected) {
    unsigned long elapsed = millis() - animStartMs;
    const uint8_t* font = pickBestFont(currentPacket.font, currentPacket.lyric);

    u8g2.clearBuffer();

    // Top status bar (y = 0..11)
    u8g2.setFont(u8g2_font_5x8_tr);
    if (millis() < toastUntilMs && strlen(toastMsg) > 0) {
        drawTruncatedText(toastMsg, 2, 9, 102);
    } else if (strlen(currentPacket.title) > 0) {
        drawTruncatedText(currentPacket.title, 2, 9, 102);
    } else {
        u8g2.drawStr(2, 9, "CineLyric");
    }

    const char* statusTag = wsConnected ? "LIVE" : "OFF";
    int sw = u8g2.getStrWidth(statusTag);
    u8g2.drawStr(126 - sw, 9, statusTag);
    u8g2.drawHLine(0, 11, 128);

    int xOff = 0;
    int yOff = 0;
    int maxChars = -1;
    uint8_t contrast = 255;

    const char* anim = currentPacket.animType;
    if (strcmp(anim, "fade") == 0) {
        if (elapsed < 450) {
            contrast = (uint8_t)((elapsed * 255) / 450);
        }
    } else if (strcmp(anim, "slide_left") == 0) {
        if (elapsed < 420) {
            xOff = 128 - (int)((elapsed * 128) / 420);
        }
    } else if (strcmp(anim, "slide_up") == 0) {
        if (elapsed < 420) {
            yOff = 42 - (int)((elapsed * 42) / 420);
        }
    } else if (strcmp(anim, "typewriter") == 0) {
        int len = strlen(currentPacket.lyric);
        int dur = currentPacket.duration > 600 ? (currentPacket.duration * 2) / 3 : 800;
        if ((int)elapsed < dur && len > 0) {
            maxChars = 1 + (int)((elapsed * len) / dur);
        }
    } else if (strcmp(anim, "shake") == 0 || currentPacket.shake) {
        if (elapsed < 450) {
            xOff = random(-2, 3);
            yOff = random(-2, 3);
        }
    } else if (strcmp(anim, "wave") == 0) {
        yOff = (int)(sin(elapsed * 0.007f) * 2.5f);
    } else if (strcmp(anim, "glitch") == 0) {
        if ((elapsed % 450) < 70) {
            xOff = random(-4, 5);
        }
    }

    u8g2.setContrast(contrast);
    drawWrappedCentered(currentPacket.lyric, xOff, yOff, font, maxChars);

    // Subtle 2px progress bar at bottom when playing
    if (currentPacket.isPlaying && currentPacket.duration > 0) {
        int barW = (int)((elapsed * 128UL) / (unsigned long)currentPacket.duration);
        if (barW > 128) barW = 128;
        u8g2.drawHLine(0, 63, 128);
        u8g2.drawBox(0, 62, barW, 2);
    }

    u8g2.sendBuffer();
}

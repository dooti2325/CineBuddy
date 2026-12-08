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

void showToast(const char* msg, unsigned long durationMs) {
    strncpy(toastMsg, msg, sizeof(toastMsg) - 1);
    toastMsg[sizeof(toastMsg) - 1] = '\0';
    toastUntilMs = millis() + durationMs;
}

static const char* const ANIM_LIST[] = {
    "fade", "slide_left", "slide_up", "typewriter", "karaoke", "shake", "wave", "glitch"
};
static const int NUM_ANIMS = 8;

void displayInit() {
    u8g2.begin();
    u8g2.setContrast(255);
}

void showStatusScreen(const char* line1, const char* line2) {
    u8g2.clearBuffer();
    u8g2.drawFrame(0, 0, 128, 64);
    u8g2.setFont(u8g2_font_helvB10_tr);
    int w1 = u8g2.getStrWidth(line1);
    u8g2.drawStr((128 - w1) / 2, 26, line1);

    u8g2.setFont(u8g2_font_6x12_tr);
    int w2 = u8g2.getStrWidth(line2);
    u8g2.drawStr((128 - w2) / 2, 46, line2);
    u8g2.sendBuffer();
}

static const uint8_t* pickFont(const char* style, const char* text) {
    const uint8_t* f = u8g2_font_helvB10_tr;
    if (strcmp(style, "Large") == 0) {
        f = u8g2_font_helvB14_tr;
    } else if (strcmp(style, "Small") == 0) {
        f = u8g2_font_6x12_tr;
    }
    u8g2.setFont(f);
    if (u8g2.getStrWidth(text) > 240) {
        return u8g2_font_6x12_tr;
    }
    return f;
}

static void drawWrappedCentered(const char* text, int baseY, int xOff, int yOff, const uint8_t* font, int maxChars = -1) {
    u8g2.setFont(font);
    char buf[128];
    strncpy(buf, text, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';

    if (maxChars >= 0 && maxChars < (int)strlen(buf)) {
        buf[maxChars] = '\0';
    }

    // Split into up to 3 wrapped lines fitting within 120px
    char lines[3][64] = {{0}, {0}, {0}};
    int lineCount = 0;
    char* word = strtok(buf, " ");
    while (word != nullptr && lineCount < 3) {
        char candidate[64];
        if (strlen(lines[lineCount]) == 0) {
            snprintf(candidate, sizeof(candidate), "%s", word);
        } else {
            snprintf(candidate, sizeof(candidate), "%s %s", lines[lineCount], word);
        }

        if (u8g2.getStrWidth(candidate) <= 120 || strlen(lines[lineCount]) == 0) {
            strncpy(lines[lineCount], candidate, sizeof(lines[lineCount]) - 1);
        } else {
            lineCount++;
            if (lineCount < 3) {
                strncpy(lines[lineCount], word, sizeof(lines[lineCount]) - 1);
            }
        }
        word = strtok(nullptr, " ");
    }
    if (strlen(lines[0]) > 0) {
        lineCount++;
    }
    if (lineCount == 0) return;

    int lineH = u8g2.getAscent() - u8g2.getDescent() + 3;
    int startY = baseY - ((lineCount - 1) * lineH) / 2 + yOff;

    for (int i = 0; i < lineCount; i++) {
        int w = u8g2.getStrWidth(lines[i]);
        int x = (128 - w) / 2 + xOff;
        u8g2.drawStr(x, startY + i * lineH, lines[i]);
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
    const uint8_t* font = pickFont(currentPacket.font, currentPacket.lyric);

    u8g2.clearBuffer();

    // Top status bar: Toast feedback, track title, or connection indicator
    u8g2.setFont(u8g2_font_5x7_tr);
    if (millis() < toastUntilMs && strlen(toastMsg) > 0) {
        u8g2.drawStr(2, 8, toastMsg);
    } else if (strlen(currentPacket.title) > 0) {
        u8g2.drawStr(2, 8, currentPacket.title);
    } else {
        u8g2.drawStr(2, 8, wsConnected ? "Connected" : "Offline");
    }
    u8g2.drawHLine(0, 10, 128);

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
        if (elapsed < 450) {
            xOff = 128 - (int)((elapsed * 128) / 450);
        }
    } else if (strcmp(anim, "slide_up") == 0) {
        if (elapsed < 450) {
            yOff = 48 - (int)((elapsed * 48) / 450);
        }
    } else if (strcmp(anim, "typewriter") == 0) {
        int len = strlen(currentPacket.lyric);
        int dur = currentPacket.duration > 600 ? (currentPacket.duration * 2) / 3 : 800;
        if ((int)elapsed < dur && len > 0) {
            maxChars = 1 + (int)((elapsed * len) / dur);
        }
    } else if (strcmp(anim, "shake") == 0 || currentPacket.shake) {
        if (elapsed < 500) {
            xOff = random(-3, 4);
            yOff = random(-2, 3);
        }
    } else if (strcmp(anim, "wave") == 0) {
        yOff = (int)(sin(elapsed * 0.008f) * 3.0f);
    } else if (strcmp(anim, "glitch") == 0) {
        if ((elapsed % 400) < 80) {
            xOff = random(-5, 6);
        }
    }

    u8g2.setContrast(contrast);
    drawWrappedCentered(currentPacket.lyric, 38, xOff, yOff, font, maxChars);

    // Subtle karaoke progress bar at bottom when playing
    if (currentPacket.isPlaying && currentPacket.duration > 0) {
        int barW = (int)((elapsed * 128UL) / (unsigned long)currentPacket.duration);
        if (barW > 128) barW = 128;
        u8g2.drawBox(0, 62, barW, 2);
    }

    u8g2.sendBuffer();
}

#include "animations.h"
#include <math.h>
#include <string.h>

U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, /* reset=*/U8X8_PIN_NONE);

static AnimPacket currentPacket = {
    "CineLyric v2", "Waiting for Spotify...", "fade", "Medium", "Calm", "", "", 5000, false, false, true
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

// --- Cute Pixel-Art Music & Ambient Sprites ---

static void drawNoteSingle(int x, int y) {
    // ♪ (head at bottom-left, stem up, flag right)
    u8g2.drawDisc(x, y, 2);
    u8g2.drawVLine(x + 2, y - 7, 7);
    u8g2.drawLine(x + 2, y - 7, x + 5, y - 5);
    u8g2.drawPixel(x + 5, y - 4);
}

static void drawNoteDouble(int x, int y) {
    // ♫ (two heads, two stems, top beam)
    u8g2.drawDisc(x, y, 2);
    u8g2.drawDisc(x + 6, y - 1, 2);
    u8g2.drawVLine(x + 2, y - 7, 7);
    u8g2.drawVLine(x + 8, y - 8, 7);
    u8g2.drawLine(x + 2, y - 7, x + 8, y - 8);
    u8g2.drawLine(x + 2, y - 6, x + 8, y - 7);
}

static void drawNoteFlat(int x, int y) {
    // ♭ (vertical stem + soft belly)
    u8g2.drawVLine(x, y - 8, 9);
    u8g2.drawPixel(x + 1, y - 3);
    u8g2.drawPixel(x + 2, y - 2);
    u8g2.drawPixel(x + 2, y - 1);
    u8g2.drawPixel(x + 1, y);
}

static void drawNoteClef(int x, int y) {
    // Stylized 𝄞 mini treble clef
    u8g2.drawVLine(x + 2, y - 9, 11);
    u8g2.drawCircle(x + 2, y - 6, 2);
    u8g2.drawCircle(x + 2, y - 1, 2);
    u8g2.drawPixel(x + 1, y + 2);
}

static void drawTwinkleStar(int x, int y, int phase) {
    int p = phase % 4;
    if (p == 0) {
        u8g2.drawPixel(x, y);
    } else if (p == 1 || p == 3) {
        u8g2.drawHLine(x - 1, y, 3);
        u8g2.drawVLine(x, y - 1, 3);
    } else {
        u8g2.drawHLine(x - 2, y, 5);
        u8g2.drawVLine(x, y - 2, 5);
    }
}

static void drawFlower(int x, int y) {
    // Cute 5x5 blossom with open center
    u8g2.drawPixel(x, y - 2);
    u8g2.drawPixel(x, y + 2);
    u8g2.drawPixel(x - 2, y);
    u8g2.drawPixel(x + 2, y);
    u8g2.drawPixel(x - 1, y - 1);
    u8g2.drawPixel(x + 1, y - 1);
    u8g2.drawPixel(x - 1, y + 1);
    u8g2.drawPixel(x + 1, y + 1);
}

static void drawHeart(int x, int y) {
    // Cute 7x6 pixel heart
    u8g2.drawPixel(x + 1, y);
    u8g2.drawPixel(x + 2, y);
    u8g2.drawPixel(x + 4, y);
    u8g2.drawPixel(x + 5, y);
    u8g2.drawHLine(x, y + 1, 7);
    u8g2.drawHLine(x, y + 2, 7);
    u8g2.drawHLine(x + 1, y + 3, 5);
    u8g2.drawHLine(x + 2, y + 4, 3);
    u8g2.drawPixel(x + 3, y + 5);
}

static void drawAmbientParticles(unsigned long nowMs, const char* emotion, bool fullField) {
    // Choose cute ambient effect based on emotion (or cycle gently every 8s during instrumental)
    int theme = 0; // 0 = blinking stars, 1 = falling rain, 2 = floating flowers
    if (fullField) {
        theme = (nowMs / 8000) % 3;
    } else if (strcmp(emotion, "Sad") == 0 || strcmp(emotion, "Fear") == 0) {
        theme = 1;
    } else if (strcmp(emotion, "Love") == 0 || strcmp(emotion, "Happy") == 0) {
        theme = 2;
    }

    if (theme == 0) {
        // Blinking stars along margins
        const int sx[6] = {6, 121, 9, 118, 16, 110};
        const int sy[6] = {18, 20, 52, 50, 34, 36};
        for (int i = 0; i < 6; i++) {
            int phase = (int)((nowMs / 240 + i * 2) % 4);
            drawTwinkleStar(sx[i], sy[i], phase);
        }
    } else if (theme == 1) {
        // Gentle falling rain streaks
        const int rx[8] = {5, 13, 114, 122, 9, 118, 22, 104};
        for (int i = 0; i < 8; i++) {
            if (!fullField && i >= 6) continue; // Keep center clear for lyrics
            int y = 14 + (int)(((nowMs / 35) + i * 11) % 46);
            u8g2.drawLine(rx[i], y, rx[i] - 1, y + 3);
        }
    } else {
        // Floating flowers + cute heart accent
        const int fx[4] = {7, 120, 12, 115};
        for (int i = 0; i < 4; i++) {
            int y = 16 + (int)(((nowMs / 65) + i * 13) % 42);
            int x = fx[i] + (int)(sinf(nowMs * 0.004f + i) * 2.0f);
            drawFlower(x, y);
        }
        if (!fullField && strcmp(emotion, "Love") == 0) {
            int hy = 15 + ((nowMs / 400) % 2);
            drawHeart(117, hy);
        }
    }
}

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
                return 4;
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
    int startIdx = 1;
    if (strcmp(style, "Large") == 0) startIdx = 0;
    else if (strcmp(style, "Small") == 0) startIdx = 2;

    char lines[3][64];
    for (int i = startIdx; i < 3; i++) {
        u8g2.setFont(candidates[i]);
        int count = wrapText(text, 108, lines);
        if (count <= 3) {
            return candidates[i];
        }
    }
    return u8g2_font_profont12_tr;
}

static void drawWrappedCentered(const char* text, int xOff, int yOff, const uint8_t* font, int maxChars = -1) {
    u8g2.setFont(font);
    char lines[3][64];
    int lineCount = wrapText(text, 108, lines);
    if (lineCount > 3) lineCount = 3;
    if (lineCount == 0) return;

    int ascent = u8g2.getAscent();
    int descent = u8g2.getDescent();
    int lineStep = ascent - descent + 2;
    int blockH = (lineCount - 1) * lineStep + ascent;

    int startY = 13 + (47 - blockH) / 2 + ascent + yOff;

    int remaining = maxChars;
    for (int i = 0; i < lineCount; i++) {
        char renderLine[64];
        strncpy(renderLine, lines[i], sizeof(renderLine) - 1);
        renderLine[sizeof(renderLine) - 1] = '\0';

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

static void drawInstrumentalMusicScreen(unsigned long nowMs) {
    // Cute ambient particles (stars / rain / flowers cycle)
    drawAmbientParticles(nowMs, currentPacket.emotion, true);

    // Floating ♪, ♫, ♭, 𝄞 notes around the song card
    int b1 = (int)(sinf(nowMs * 0.005f) * 3.0f);
    int b2 = (int)(cosf(nowMs * 0.0045f) * 3.0f);
    drawNoteDouble(18, 28 + b1);
    drawNoteSingle(102, 26 - b2);
    drawNoteFlat(28, 52 - b1);
    drawNoteClef(94, 51 + b2);

    // Full song name wrapped & centered (no artist, no truncation)
    const char* title = strlen(currentPacket.title) > 0 ? currentPacket.title : currentPacket.lyric;
    const uint8_t* font = pickBestFont("Medium", title);
    drawWrappedCentered(title, 0, -2, font);

    // Mini dancing equalizer bars at the bottom
    for (int i = 0; i < 7; i++) {
        int h = 3 + (int)(fabsf(sinf(nowMs * 0.008f + i * 0.9f)) * 7.0f);
        u8g2.drawBox(46 + i * 5, 62 - h, 3, h);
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
    unsigned long nowMs = millis();
    unsigned long elapsed = nowMs - animStartMs;

    u8g2.clearBuffer();

    // Top status bar (y = 0..11)
    u8g2.setFont(u8g2_font_5x8_tr);
    if (nowMs < toastUntilMs && strlen(toastMsg) > 0) {
        drawTruncatedText(toastMsg, 2, 9, 96);
    } else if (strlen(currentPacket.title) > 0) {
        drawTruncatedText(currentPacket.title, 2, 9, 96);
    } else {
        u8g2.drawStr(2, 9, "CineLyric");
    }

    const char* statusTag = wsConnected ? "LIVE" : "OFF";
    int sw = u8g2.getStrWidth(statusTag);
    u8g2.drawStr(126 - sw, 9, statusTag);

    // Cute bouncing mini music note next to LIVE when playing
    if (currentPacket.isPlaying) {
        int noteY = 8 - (int)((nowMs / 250) % 2);
        int nx = 126 - sw - 8;
        u8g2.drawDisc(nx, noteY, 1);
        u8g2.drawVLine(nx + 1, noteY - 5, 5);
        u8g2.drawPixel(nx + 2, noteY - 4);
    }
    u8g2.drawHLine(0, 11, 128);

    // Instrumental / music-only break screen
    if (currentPacket.isPlaying && currentPacket.isInstrumental) {
        u8g2.setContrast(255);
        drawInstrumentalMusicScreen(nowMs);
        u8g2.sendBuffer();
        return;
    }

    // Cute ambient particles around lyric borders when playing
    if (currentPacket.isPlaying) {
        drawAmbientParticles(nowMs, currentPacket.emotion, false);
    }

    const uint8_t* font = pickBestFont(currentPacket.font, currentPacket.lyric);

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
        yOff = (int)(sinf(elapsed * 0.007f) * 2.5f);
    } else if (strcmp(anim, "glitch") == 0) {
        if ((elapsed % 450) < 70) {
            xOff = random(-4, 5);
        }
    }

    // Gentle cute settle bounce on new lyric
    if (elapsed < 180 && strcmp(anim, "slide_up") != 0) {
        yOff += (elapsed < 90) ? -2 : 1;
    }

    u8g2.setContrast(contrast);
    drawWrappedCentered(currentPacket.lyric, xOff, yOff, font, maxChars);

    // Subtle 2px progress bar with cute trailing sparkle dot
    if (currentPacket.isPlaying && currentPacket.duration > 0) {
        int barW = (int)((elapsed * 128UL) / (unsigned long)currentPacket.duration);
        if (barW > 128) barW = 128;
        u8g2.drawHLine(0, 63, 128);
        u8g2.drawBox(0, 62, barW, 2);
        if (barW > 2 && barW < 126) {
            u8g2.drawDisc(barW, 62, 1);
        }
    }

    u8g2.sendBuffer();
}

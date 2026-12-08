#include "display.h"
#include "config.h"

// Initialize U8G2 object for SH1106 (Full frame buffer)
U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, OLED_RST, OLED_SCL, OLED_SDA);

void displaySetup() {
    u8g2.begin();
    u8g2.setContrast(255);
}

void displayClear() {
    u8g2.clearBuffer();
}

void displayUpdate() {
    u8g2.sendBuffer();
}

const uint8_t* fonts[] = {
    u8g2_font_logisoso20_tf,
    u8g2_font_logisoso16_tf,
    u8g2_font_ncenB14_tr,
    u8g2_font_ncenB10_tr,
    u8g2_font_helvB08_tr,
    u8g2_font_6x12_tf
};
const int numFonts = 6;

const uint8_t* autoSelectFont(const char* text, int maxWidth) {
    for (int i = 0; i < numFonts; i++) {
        u8g2.setFont(fonts[i]);
        if (u8g2.getUTF8Width(text) <= maxWidth) {
            return fonts[i];
        }
    }
    return fonts[numFonts - 1]; // Smallest fallback
}

void drawScrollingText(const char* text, int y, const uint8_t* font) {
    u8g2.setFont(font);
    int width = u8g2.getUTF8Width(text);
    int maxW = 120;
    
    if (width <= maxW) {
        int x = (128 - width) / 2;
        u8g2.drawUTF8(x, y, text);
        return;
    }
    
    unsigned long t = millis() / 25; // scroll speed (unsigned to avoid overflow wrap)
    int scrollOffset = (int)(t % (unsigned long)(width + 64));
    int x = 64 - scrollOffset;
    u8g2.drawUTF8(x, y, text);
}

void drawWrappedText(const char* text, int y, int maxWidth, const uint8_t* font) {
    u8g2.setFont(font);
    int width = u8g2.getUTF8Width(text);
    
    if (width <= maxWidth) {
        int x = (128 - width) / 2;
        u8g2.drawUTF8(x, y, text);
        return;
    }
    
    int len = strlen(text);
    int splitPos = len / 2;
    int bestSplit = -1;
    
    for (int i = 0; i < len; i++) {
        if (text[i] == ' ') {
            if (bestSplit == -1 || abs(i - splitPos) < abs(bestSplit - splitPos)) {
                bestSplit = i;
            }
        }
    }
    
    if (bestSplit != -1 && bestSplit < 64 && (len - bestSplit) < 64) {
        char line1[64];
        char line2[64];
        strncpy(line1, text, bestSplit);
        line1[bestSplit] = '\0';
        strncpy(line2, text + bestSplit + 1, sizeof(line2) - 1);
        line2[sizeof(line2) - 1] = '\0';
        
        int w1 = u8g2.getUTF8Width(line1);
        int w2 = u8g2.getUTF8Width(line2);
        int h = u8g2.getMaxCharHeight();
        
        if (w1 > maxWidth || w2 > maxWidth) {
            drawScrollingText(text, y, font);
        } else {
            u8g2.drawUTF8((128 - w1) / 2, y - (h/2) - 1, line1);
            u8g2.drawUTF8((128 - w2) / 2, y + (h/2) + 1, line2);
        }
    } else {
        drawScrollingText(text, y, font);
    }
}

void drawLyrics(const char* text, int yOffset) {
    if (strlen(text) == 0) return;
    int maxW = 120;
    const uint8_t* bestFont = autoSelectFont(text, maxW);
    
    u8g2.setFont(bestFont);
    if (u8g2.getUTF8Width(text) > maxW) {
        // Even the smallest font is too big, attempt to wrap it with a legible font
        drawWrappedText(text, 36 + yOffset, maxW, u8g2_font_helvB08_tr);
    } else {
        int x = (128 - u8g2.getUTF8Width(text)) / 2;
        u8g2.drawUTF8(x, 36 + yOffset, text);
    }
}

void drawTitleArtist(const char* title, const char* artist) {
    int maxW = 120;
    
    if (strlen(title) > 0) {
        const uint8_t* titleFont = autoSelectFont(title, maxW);
        u8g2.setFont(titleFont);
        if (u8g2.getUTF8Width(title) > maxW) {
            drawScrollingText(title, 30, u8g2_font_ncenB10_tr);
        } else {
            int x = (128 - u8g2.getUTF8Width(title)) / 2;
            u8g2.drawUTF8(x, 30, title);
        }
    }
    
    if (strlen(artist) > 0) {
        u8g2.setFont(u8g2_font_6x12_tf);
        if (u8g2.getUTF8Width(artist) > maxW) {
            drawScrollingText(artist, 50, u8g2_font_6x12_tf);
        } else {
            int x = (128 - u8g2.getUTF8Width(artist)) / 2;
            u8g2.drawUTF8(x, 50, artist);
        }
    }
}

void drawCenteredText(const char* text, int y, const uint8_t* font) {
    u8g2.setFont(font);
    int width = u8g2.getUTF8Width(text);
    int x = (128 - width) / 2;
    if (x < 0) x = 0;
    u8g2.drawUTF8(x, y, text);
}

void drawText(const char* text, int x, int y, const uint8_t* font) {
    u8g2.setFont(font);
    u8g2.drawUTF8(x, y, text);
}

void drawNotificationPopup(const char* app, const char* title, const char* message) {
    // Outer rounded card frame
    u8g2.drawRFrame(0, 0, 128, 64, 4);

    // Title banner at the top
    u8g2.drawBox(0, 0, 128, 14);
    u8g2.setDrawColor(0); // Inverted text on top bar
    u8g2.setFont(u8g2_font_6x12_tf);
    
    char header[32];
    if (app && strlen(app) > 0) {
        snprintf(header, sizeof(header), "[%s]", app);
    } else {
        snprintf(header, sizeof(header), "[NOTIFICATION]");
    }
    u8g2.drawUTF8(6, 11, header);
    u8g2.setDrawColor(1); // Restore draw color

    // Title / Sender (bold)
    if (title && strlen(title) > 0) {
        u8g2.setFont(u8g2_font_helvB08_tr);
        int w = u8g2.getUTF8Width(title);
        if (w > 116) {
            drawScrollingText(title, 27, u8g2_font_helvB08_tr);
        } else {
            u8g2.drawUTF8(6, 27, title);
        }
    }

    // Message Body
    if (message && strlen(message) > 0) {
        drawWrappedText(message, 45, 116, u8g2_font_6x12_tf);
    }
}

void drawPhoneBadge(uint8_t battery, bool isCharging) {
    // Mini battery widget at top right (x=108, y=2)
    int bx = 108;
    int by = 2;
    int bw = 16;
    int bh = 8;
    
    // Battery outline + terminal
    u8g2.drawFrame(bx, by, bw, bh);
    u8g2.drawBox(bx + bw, by + 2, 2, 4);
    
    // Filled level based on percentage (clamp 0-100)
    int fillW = map(constrain(battery, 0, 100), 0, 100, 0, bw - 2);
    if (fillW > 0) {
        u8g2.drawBox(bx + 1, by + 1, fillW, bh - 2);
    }
    
    // If charging, draw small '+' or inverted mark
    if (isCharging) {
        u8g2.setFont(u8g2_font_4x6_tr);
        u8g2.drawGlyph(bx - 6, by + 7, '+');
    }
}

void drawWeatherScreen(int tempC, const char* condition, const char* city, int humidity) {
    // 1. Header bar: City name
    u8g2.setFont(u8g2_font_helvB08_tr);
    const char* cityName = (city && strlen(city) > 0) ? city : "DeskBuddy";
    u8g2.drawUTF8(4, 11, cityName);
    u8g2.drawHLine(0, 13, 128);

    // 2. Weather Icon (Left side, centered around x=26, y=36)
    String condStr = condition ? String(condition) : "Sunny";
    condStr.toLowerCase();

    if (condStr.indexOf("sun") >= 0 || condStr.indexOf("clear") >= 0) {
        // Sun icon
        u8g2.drawDisc(26, 36, 7);
        for (int i = 0; i < 8; i++) {
            float angle = i * (3.14159f / 4.0f);
            int x1 = 26 + (int)(cos(angle) * 9.0f);
            int y1 = 36 + (int)(sin(angle) * 9.0f);
            int x2 = 26 + (int)(cos(angle) * 13.0f);
            int y2 = 36 + (int)(sin(angle) * 13.0f);
            u8g2.drawLine(x1, y1, x2, y2);
        }
    } else if (condStr.indexOf("rain") >= 0 || condStr.indexOf("drizzle") >= 0 || condStr.indexOf("shower") >= 0) {
        // Cloud + rain slashes
        u8g2.drawDisc(22, 33, 6);
        u8g2.drawDisc(30, 30, 8);
        u8g2.drawDisc(38, 33, 5);
        u8g2.drawBox(18, 33, 22, 5);
        // Raindrops
        u8g2.drawLine(20, 42, 17, 47);
        u8g2.drawLine(28, 42, 25, 47);
        u8g2.drawLine(36, 42, 33, 47);
    } else if (condStr.indexOf("snow") >= 0) {
        // Cloud + snow dots
        u8g2.drawDisc(22, 33, 6);
        u8g2.drawDisc(30, 30, 8);
        u8g2.drawBox(18, 33, 20, 5);
        u8g2.drawDisc(21, 43, 1);
        u8g2.drawDisc(28, 45, 1);
        u8g2.drawDisc(35, 43, 1);
    } else {
        // Cloud (Default for Cloudy, Fog, Overcast, etc.)
        u8g2.drawDisc(20, 35, 7);
        u8g2.drawDisc(28, 31, 9);
        u8g2.drawDisc(37, 34, 6);
        u8g2.drawBox(16, 35, 24, 6);
    }

    // 3. Big Temperature (Right side)
    char tempBuf[16];
    snprintf(tempBuf, sizeof(tempBuf), "%d\xb0" "C", tempC);
    u8g2.setFont(u8g2_font_logisoso20_tf);
    int tw = u8g2.getUTF8Width(tempBuf);
    u8g2.drawUTF8(124 - tw, 38, tempBuf);

    // 4. Condition Text (Below temp)
    u8g2.setFont(u8g2_font_6x12_tf);
    const char* condDisp = (condition && strlen(condition) > 0) ? condition : "Sunny";
    int cw = u8g2.getUTF8Width(condDisp);
    u8g2.drawUTF8(124 - cw, 52, condDisp);

    // 5. Humidity badge at bottom left
    u8g2.setFont(u8g2_font_4x6_tr);
    char humBuf[20];
    snprintf(humBuf, sizeof(humBuf), "HUMIDITY: %d%%", humidity);
    u8g2.drawUTF8(4, 62, humBuf);
}


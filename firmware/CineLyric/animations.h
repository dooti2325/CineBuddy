#ifndef ANIMATIONS_H
#define ANIMATIONS_H

#include <Arduino.h>
#include <U8g2lib.h>

extern U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2;

struct AnimPacket {
    char lyric[128];
    char nextLyric[128];
    char animType[24];
    char font[16];
    char emotion[16];
    char title[64];
    char artist[64];
    int duration;
    bool shake;
    bool isPlaying;
    bool isInstrumental;
};

void displayInit();
void showStatusScreen(const char* line1, const char* line2);
void showToast(const char* msg, unsigned long durationMs = 1200);
void setAnimationState(const AnimPacket& pkt);
void updateAnimation(bool wsConnected);
void cycleAnimation();

#endif // ANIMATIONS_H

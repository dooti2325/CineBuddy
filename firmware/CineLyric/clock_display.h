#ifndef CLOCK_DISPLAY_H
#define CLOCK_DISPLAY_H

#include <Arduino.h>

enum ClockFace {
    CLOCK_MODERN = 0,
    CLOCK_ANALOG,
    CLOCK_WORLD,
    CLOCK_BINARY,
    CLOCK_FACE_COUNT
};

void clockInit();
void clockToggleFormat();
void clockCycleFace();
void clockSetFace(const char* name);
void clockSetWorldCity(int index, const char* label, long offsetSec);
const char* clockGetFaceName();
void updateClockDisplay(bool wsConnected);

#endif // CLOCK_DISPLAY_H

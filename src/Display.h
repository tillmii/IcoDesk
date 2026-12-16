#pragma once
#include <Adafruit_ST7735.h>

extern Adafruit_ST7735& tft;
extern unsigned int colors[4];
void line(const String& text, int y, int size = 1, int color = 1);

namespace Display {
// Callers serialize capture and release through the display mutex.
const uint8_t* snapshot(size_t& length, int* targetDirection);
uint32_t revision();
bool releaseSnapshot();
void begin();
void switchTo(int direction);
void present();
}

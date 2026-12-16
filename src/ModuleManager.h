#pragma once
#include <stdint.h>
namespace ModuleManager {
uint8_t activeIndex();
bool remoteInput(int action);
void requestPinScreen(bool show);
void previewColors(const unsigned int* palette);
void begin();
void update();
}

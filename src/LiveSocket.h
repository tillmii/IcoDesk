#pragma once
#include <Arduino.h>

namespace LiveSocket {
void begin(const char* sessionKey);
void update();
bool active();
}

namespace ConfigWeb {
// Shared by the HTTP and WebSocket tasks. Keep the snapshot locked through send.
bool applyDesign(const String& design);
const uint8_t* captureDisplay(size_t& size, int* targetDirection = nullptr);
void unlockDisplay();
}

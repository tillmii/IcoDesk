#pragma once
namespace WiFiService {
enum class Link { Connecting, Portal, Online, Offline, ResetFailed };
void begin();
Link status();
const char* name();
const char* passcode();
bool requestReset();
}

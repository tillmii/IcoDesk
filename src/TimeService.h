#pragma once
#include <time.h>

namespace TimeService {
void begin();
bool syncedSinceBoot();
inline bool ready(time_t now) { return now >= 1704067200L; } // 2024-01-01 UTC
}

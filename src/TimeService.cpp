#include <Arduino.h>
#include "TimeService.h"
#include "ConfigManager.h"
#include <atomic>
#include <esp_sntp.h>

namespace {
std::atomic<bool> synced{false};
}

bool TimeService::syncedSinceBoot()
{
  return synced.load();
}

void TimeService::begin()
{
  sntp_set_time_sync_notification_cb([](struct timeval*) { synced.store(true); });
  configTzTime(ConfigManager::current()["timezone"].as<const char*>(), "pool.ntp.org", "time.google.com");
}

#include "ModuleManager.h"
#include "Display.h"
#include "Encoder.h"
#include <atomic>
#include "IcoMod.h"
#ifdef ICODESK_USE_SERVER
#include "LegacyServer.h"
#else
#include "TimeService.h"
#include "MarketplaceScreen.h"
#include "Trial.h"
#include "WifiScreen.h"
#include "ConfigManager.h"
#include "ConfigSchema.h"
#include "RandomUtils.h"
#endif

namespace ModuleManager {
namespace {
IcoMod* modules[16] = {};
uint8_t current = 0;
std::atomic<int> pendingInput{0};
std::atomic<bool> pinRequested{false};
bool pinVisible = false;
unsigned long pinShownAt = 0;
bool wifiEnabled = false;
uint8_t wifiIndex = 0;
uint8_t count = 0;
unsigned long lastChange = 0;
portMUX_TYPE paletteLock = portMUX_INITIALIZER_UNLOCKED;
unsigned int temporary[4];
unsigned long renewed = 0;
bool preview = false;

void selectModule(uint8_t index, int direction = 0)
{
  Display::switchTo(index == current ? 0 : direction);
  current = index;
  lastChange = millis();
  modules[current]->initialize();
}

#ifndef ICODESK_USE_SERVER
static_assert(ModuleSettings::count + Community::limit + 1 <= 16, "Too many modules");
uint8_t startIndex = 0;
unsigned long rotationMs = 0;
bool waitingForClock = false;
WifiScreen* wifiScreen = nullptr;
unsigned int savedColors[4];

// Only the display loop owns the temporary slot and its JSON backing storage.
std::atomic<Trial::Request*> pendingTrial{nullptr};
Trial::Lease lease;
DynamicJsonDocument trialDoc(0);
Community::MarketplaceScreen trialScreen;
uint8_t returnIndex = 0;

void finishTrial(bool render = true)
{
  if (!lease.active()) return;
  lease.clear();
  modules[--count] = nullptr;
  trialDoc = DynamicJsonDocument(0);
  trialScreen.id[0] = 0;
  pendingInput.store(0);
  if (render) selectModule(returnIndex);
  else current = returnIndex;
}

int processTrial(const Trial::Request& request)
{
  using Trial::Action;
  if (!lease.accepts(request)) return 409;
  if (request.action == Action::Stop) {
    finishTrial();
    return 200;
  }
  if (pinVisible || pinRequested.load() || !count) return 409;
  if (request.action != Action::Renew) {
    // Transfer the parsed buffer from the HTTP task without a second layout allocation.
    trialDoc = std::move(*request.document);
    if (request.action == Action::Start) {
      returnIndex = current;
      modules[count++] = &trialScreen;
      strcpy(lease.owner,request.owner);
    }
    trialScreen.configure(trialDoc["entry"].as<JsonObjectConst>());
    selectModule(count-1);
  }
  lease.renewed = millis();
  return 200;
}

void updateColors()
{
  unsigned int next[4];
  portENTER_CRITICAL(&paletteLock);
  if (preview && millis() - renewed >= 5000) preview = false;
  memcpy(next, preview ? temporary : savedColors, sizeof(next));
  portEXIT_CRITICAL(&paletteLock);
  if (!memcmp(next, colors, sizeof(next))) return;
  memcpy(colors, next, sizeof(next));
  // Reset the indexed palette without changing the rotation or timer state.
  Display::switchTo(0);
  modules[current]->initialize();
}

void updateStartup()
{
  static bool portalShown = false;
  using WiFiService::Link;
  const Link state = WiFiService::status();
  if ((state == Link::Portal || state == Link::ResetFailed) && !portalShown)
  {
    portalShown = true;
    for (uint8_t i = 0; i < count; ++i)
      if (modules[i] == wifiScreen) selectModule(i);
  }
  if (state == Link::Portal || state == Link::ResetFailed) return;
  if (waitingForClock && state == Link::Online && TimeService::ready(time(nullptr)))
  {
    waitingForClock = false;
    selectModule(startIndex);
  }
  else if (portalShown && state == Link::Online && !waitingForClock)
    selectModule(startIndex);
  if (state == Link::Online) portalShown = false;
  if (count > 1 && rotationMs && millis() - lastChange >= rotationMs)
    selectModule((current + 1) % count, 1);
}
#endif
}

#ifndef ICODESK_USE_SERVER
int submitTrial(Trial::Request& request)
{
  // WebServer handles one request at a time, keeping the parsed document alive.
  pendingTrial.store(&request);
  while (pendingTrial.load()) delay(1);
  return request.status;
}
#endif

uint8_t activeIndex() { return pinVisible && wifiEnabled ? wifiIndex : current; }
void requestPinScreen(bool show) { pinRequested.store(show); }

void previewColors(const unsigned int* palette)
{
  portENTER_CRITICAL(&paletteLock);
  preview = palette != nullptr;
  if (preview) memcpy(temporary, palette, sizeof(temporary));
  renewed = millis();
  portEXIT_CRITICAL(&paletteLock);
}

bool remoteInput(int action)
{
  int idle = 0;
  return pendingInput.compare_exchange_strong(idle, action);
}

void begin()
{
#ifdef ICODESK_USE_SERVER
  count = LegacyServer::begin(modules);
  if (count) selectModule(0);
#else
  IcoMod* previous = count ? modules[current] : nullptr;
  IcoMod* old[16] = {};
  const auto oldCount = count;
  for (uint8_t i = 0; i < oldCount; ++i) old[i] = modules[i];
  int keep = -1;
  count = 0;
  waitingForClock = false;
  const auto config = ConfigManager::current();
  for (size_t i = 0; i < 4; ++i)
    savedColors[i] = colors[i] = RandomUtils::convertHexStringTo16BitColor(
        config["colors"][ConfigSchema::colorKeys[i]].as<const char*>());
  rotationMs = config["rotationSeconds"].as<unsigned long>() * 1000UL;
  static Community::MarketplaceScreen screens[Community::limit];
  // Retain running timers across reordering and unrelated configuration edits.
  for (auto& screen : screens) {
    bool found = false;
    for (JsonObjectConst entry : config["modules"].as<JsonArrayConst>())
      if (entry["enabled"] && entry["name"] == screen.id) found = true;
    if (!found) screen.id[0] = 0;
  }
  // The prompt and connection recovery must also work outside the rotation.
  wifiScreen = static_cast<WifiScreen*>(ModuleSettings::Network::create(JsonObjectConst()));
  wifiEnabled = false;
  int logoIndex = -1;
  for (JsonObjectConst entry : config["modules"].as<JsonArrayConst>())
  {
    if (!entry["enabled"].as<bool>()) continue;
    if (Community::dynamic(entry))
    {
      Community::MarketplaceScreen* slot = nullptr;
      for (auto& screen : screens) {
        if (entry["name"] == screen.id) { slot = &screen; break; }
        if (!screen.id[0]) slot = &screen;
      }
      if (!slot) continue;
      if (slot->id[0] && previous == slot) keep = count;
      slot->configure(entry);
      modules[count] = slot;
      if (entry["name"] == config["startModule"]) startIndex = count;
      ++count;
      continue;
    }
    const auto* def = ModuleSettings::find(entry["name"].as<const char*>());
    if (!def) continue;
    modules[count] = def->create(entry["config"].as<JsonObjectConst>());
    if (modules[count] == previous) keep = count;
    if (def->role == ModuleSettings::Role::Splash) logoIndex = count;
    if (def->role == ModuleSettings::Role::Network) {
      wifiIndex = count;
      wifiEnabled = true;
    }
    if (entry["name"] == config["startModule"])
    {
      startIndex = count;
      waitingForClock = def->role == ModuleSettings::Role::Clock;
    }
    ++count;
  }
  for (uint8_t i = 0; i < oldCount; ++i)
  {
    bool enabled = false;
    for (uint8_t j = 0; j < count; ++j) enabled |= old[i] == modules[j];
    if (!enabled) old[i]->deactivate();
  }
  if (previous)
  {
    waitingForClock = false;
    selectModule(keep >= 0 ? keep : startIndex);
  }
  else selectModule(waitingForClock && logoIndex >= 0 ? logoIndex : startIndex);
#endif
}

void update()
{
#ifndef ICODESK_USE_SERVER
  if (lease.expired(millis()) || pinRequested.load() ||
      WiFiService::status() != WiFiService::Link::Online) finishTrial();
  if (ConfigManager::consumeUpdate())
  {
    // The old JSON storage was just replaced. Restore the index without rendering it.
    finishTrial(false);
    Layout::collectCounters(ConfigManager::current());
    pinVisible = false;
    previewColors(nullptr);
    setenv("TZ", ConfigManager::current()["timezone"].as<const char*>(), 1);
    tzset();
    begin();
  }
  if (auto* request = pendingTrial.load()) {
    request->status = processTrial(*request);
    pendingTrial.store(nullptr);
  }
  if (count && !pinVisible) updateColors();
#endif
  if (!count) return;
  const int action = pendingInput.exchange(0);
  const int physical = Encoder::rotation();
#ifndef ICODESK_USE_SERVER
  // When WLAN is hidden, the provisioning QR still takes priority while offline.
  static bool recovery = false;
  const auto link = WiFiService::status();
  if (!wifiEnabled && (link == WiFiService::Link::Portal || link == WiFiService::Link::ResetFailed)) {
    if (!recovery) {
      pinVisible = false;
      pinRequested.store(false);
      Display::switchTo(0);
      wifiScreen->initialize();
      recovery = true;
    }
    if (!wifiScreen->handleButton(true, Encoder::down())) wifiScreen->refresh();
    Encoder::clicked();
    return;
  }
  if (recovery) {
    recovery = false;
    selectModule(current);
  }
  // Enforce the deadline even while the HTTP task is busy with an upload.
  if (pinVisible && millis() - pinShownAt >= 60000) pinRequested.store(false);
  if (pinRequested.load() && WiFiService::status() == WiFiService::Link::Online &&
      wifiScreen && (pinVisible || !Encoder::down())) {
    if (physical) pinRequested.store(false);
    else {
      if (!pinVisible) {
        pinVisible = true;
        pinShownAt = millis();
        Display::switchTo(0);
        wifiScreen->showPin();
        Serial.printf("PIN display: paused module %u\n", current);
      }
      // Showing a web prompt must never arm the physical WLAN reset.
      wifiScreen->handleButton(false, Encoder::down());
      Encoder::clicked();
      return;
    }
  }
  if (pinVisible) {
    pinVisible = false;
    selectModule(current);
    Serial.printf("PIN display: restored module %u after %lu ms\n", current, millis()-pinShownAt);
  }
#endif
  const int direction = physical ? physical : (action == 2 ? 0 : action);
  if (direction) selectModule((current + direction + count) % count, direction);

#ifndef ICODESK_USE_SERVER
  const bool network = modules[current] == wifiScreen;
  if (wifiScreen->handleButton(network, Encoder::down())) { lastChange = millis(); return; }
  // Remote taps never emulate a held button (WLAN reset).
  if (!network && (Encoder::clicked() || (action == 2 && !physical)))
  {
    lastChange = millis();
    modules[current]->onClick();
  }
  if (!lease.active()) updateStartup();
#else
  if (Encoder::clicked()) modules[current]->onClick();
#endif
  modules[current]->refresh();
}
}

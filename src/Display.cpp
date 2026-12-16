#include "Display.h"
#include "TextUtils.h"
#include <new>
#include <atomic>
#include "ModuleManager.h"
#include "Frame.h"

namespace {
constexpr int widthPx = Slide::width, heightPx = Slide::Frame::height;
Slide::Palette palette;
Slide::Frame* canvas = nullptr;
Slide::Frame* outgoing = nullptr;
bool dirty = false;
int slide = 0;
int lastDirection = 0;
std::atomic<uint32_t> version{0};
bool captureTarget = false;
int capturedDirection = 0;
int offset = 0;
unsigned long started = 0;
// Little-endian RGB565 palette, two indices per byte, enabled module index.
struct Snapshot {
  uint16_t colors[16];
  Slide::Frame frame;
  uint8_t module;
};
Snapshot* snapshotBuffer = nullptr;
enum class Capture { Idle, Requested, Ready };
std::atomic<Capture> capture{Capture::Idle};

// Keep the ST7735 interface used by external modules. Both the GFX drawing
// primitives and their in-transaction variants must target the same canvas.
class BufferedPanel : public Adafruit_ST7735 {
public:
  BufferedPanel() : Adafruit_ST7735(5, 2, 4) {} // CS, DC, RST
  void startWrite() override { if (!canvas) Adafruit_SPITFT::startWrite(); }
  void endWrite() override { if (!canvas) Adafruit_SPITFT::endWrite(); }
  void writePixel(int16_t x, int16_t y, uint16_t c) override {
    if (!canvas) return Adafruit_SPITFT::writePixel(x, y, c);
    canvas->fill(x, y, 1, 1, palette.index(c));
    dirty = true;
  }
  void writeFillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t c) override {
    if (!canvas) return Adafruit_SPITFT::writeFillRect(x, y, w, h, c);
    canvas->fill(x, y, w, h, palette.index(c));
    dirty = true;
  }
  void writeFastHLine(int16_t x, int16_t y, int16_t w, uint16_t c) override {
    writeFillRect(x, y, w, 1, c);
  }
  void writeFastVLine(int16_t x, int16_t y, int16_t h, uint16_t c) override {
    writeFillRect(x, y, 1, h, c);
  }
  void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t c) override {
    startWrite();
    writeFillRect(x, y, w, h, c);
    endWrite();
  }
  void drawPixel(int16_t x, int16_t y, uint16_t c) override { fillRect(x,y,1,1,c); }
  void drawFastHLine(int16_t x, int16_t y, int16_t w, uint16_t c) override { fillRect(x,y,w,1,c); }
  void drawFastVLine(int16_t x, int16_t y, int16_t h, uint16_t c) override { fillRect(x,y,1,h,c); }
};
BufferedPanel panel;

}

Adafruit_ST7735& tft = panel;
unsigned int colors[4] = {ST77XX_BLACK, ST77XX_WHITE, ST77XX_CYAN, ST77XX_RED};

void Display::begin()
{
  tft.initR(INITR_BLACKTAB);
  tft.setRotation(2);
#ifndef ICODESK_USE_SERVER
  canvas = new (std::nothrow) Slide::Frame{};
  if (canvas) outgoing = new (std::nothrow) Slide::Frame{};
  if (!outgoing) {
    delete canvas;
    canvas = nullptr;
    Serial.println("Display: insufficient RAM for slides");
  }
#endif
}

static void visibleRow(int y, uint8_t* row)
{
  uint8_t incoming[widthPx];
  if (!slide) return canvas->read(y, row);
  outgoing->read(y, row);
  canvas->read(y, incoming);
  Slide::compose(row, row, incoming, slide, offset);
}

void Display::switchTo(int direction)
{
  if (!canvas) return;
  if (!direction) palette.count = 0;
  else if (!slide) *outgoing = *canvas;
  else {
    uint8_t row[widthPx];
    for (int y = 0; y < heightPx; ++y) {
      visibleRow(y, row);
      for (int x = 0; x < widthPx; ++x) outgoing->set(x, y, row[x]);
    }
  }
  // Layouts may introduce their own colors. Retain only colors actually
  // used by the outgoing frame before allocating the next screen's palette.
  if (direction && palette.count > 8) {
    Slide::Palette compact;
    uint8_t remap[16];
    memset(remap,0xff,sizeof(remap));
    for (auto& row:outgoing->pixels) for (auto& pair:row) {
      auto a=pair&15, b=pair>>4;
      if (remap[a]==255) remap[a]=compact.index(palette.colors[a]);
      if (remap[b]==255) remap[b]=compact.index(palette.colors[b]);
      pair=remap[a] | (remap[b]<<4);
    }
    palette=compact;
  }
  slide = direction;
  lastDirection = direction;
  offset = 0;
  started = millis();
  canvas->fill(0, 0, widthPx, heightPx, palette.index(colors[0]));
  dirty = true;
}

bool Display::releaseSnapshot()
{
  if (capture.load() == Capture::Requested) return false;
  delete snapshotBuffer;
  snapshotBuffer = nullptr;
  capture.store(Capture::Idle);
  return true;
}

uint32_t Display::revision() { return version.load(); }

const uint8_t* Display::snapshot(size_t& length, int* targetDirection)
{
  if (!canvas) return nullptr;
  if (capture.load() == Capture::Requested) return nullptr;
  if (!snapshotBuffer) snapshotBuffer = new (std::nothrow) Snapshot{};
  if (!snapshotBuffer) return nullptr;
  captureTarget = targetDirection != nullptr;
  capture.store(Capture::Requested);
  const auto start = millis();
  while (capture.load() != Capture::Ready) {
    if (millis() - start > 500) return nullptr;
    delay(1);
  }
  capture.store(Capture::Idle);
  if (targetDirection) *targetDirection = capturedDirection;
  length = offsetof(Snapshot, module) + 1;
  return reinterpret_cast<const uint8_t*>(snapshotBuffer);
}

static void renderPanel()
{
  if (!canvas || (!dirty && !slide)) return;
  if (slide) {
    const int next = Slide::distance(millis() - started);
    if (next == widthPx) slide = 0;
    else {
      if (next == offset && !dirty) return;
      offset = next;
    }
  }
  if (dirty) ++version;
  dirty = false;
  uint8_t indices[widthPx];
  uint16_t row[widthPx];
  panel.Adafruit_SPITFT::startWrite();
  panel.setAddrWindow(0, 0, widthPx, heightPx);
  for (int y = 0; y < heightPx; ++y) {
    visibleRow(y, indices);
    for (int x = 0; x < widthPx; ++x) row[x] = palette.colors[indices[x]];
    panel.writePixels(row, widthPx);
  }
  panel.Adafruit_SPITFT::endWrite();
}

void Display::present()
{
  renderPanel();
  if (capture.load() != Capture::Requested) return;
  auto& image = *snapshotBuffer;
  memcpy(image.colors, palette.colors, sizeof(image.colors));
  image.module = ModuleManager::activeIndex();
  capturedDirection = lastDirection;
  if (captureTarget || !slide) image.frame = *canvas;
  else {
    uint8_t row[widthPx];
    for (int y = 0; y < heightPx; ++y) {
      visibleRow(y, row);
      for (int x = 0; x < widthPx; ++x) image.frame.set(x, y, row[x]);
    }
  }
  capture.store(Capture::Ready);
}

void line(const String& text, int y, int size, int color)
{
  TextUtils::printCentered(&tft, text, y, size, colors[color]);
}

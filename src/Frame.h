#pragma once
#include "Slide.h"

namespace Slide {
// Shared by both frames. A configuration reload starts a fresh palette.
struct Palette {
  uint16_t colors[16] = {};
  int count = 0;

  uint8_t index(uint16_t color) {
    for (int i = 0; i < count; ++i)
      if (colors[i] == color) return i;
    if (count == 16) return 0;
    colors[count] = color;
    return count++;
  }
};

struct Frame {
  static constexpr int height = 160;
  uint8_t pixels[height][width / 2];

  void set(int x, int y, uint8_t index) {
    auto& pair = pixels[y][x / 2];
    if (x & 1) pair = (pair & 0x0f) | (index << 4);
    else pair = (pair & 0xf0) | index;
  }

  void fill(int x, int y, int w, int h, uint8_t index) {
    if (w < 0) { x += w + 1; w = -w; }
    if (h < 0) { y += h + 1; h = -h; }
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > width) w = width - x;
    if (y + h > height) h = height - y;
    if (w <= 0 || h <= 0) return;
    for (int row = y; row < y + h; ++row) {
      int first = x;
      if (first & 1) set(first++, row, index);
      const int end = x + w;
      memset(pixels[row] + first / 2, index * 17, (end - first) / 2);
      if (end & 1) set(end - 1, row, index);
    }
  }

  void read(int y, uint8_t* row) const {
    for (int i = 0; i < width / 2; ++i) {
      row[2*i] = pixels[y][i] & 15;
      row[2*i+1] = pixels[y][i] >> 4;
    }
  }
};
}

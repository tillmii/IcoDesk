#pragma once
#include <stdint.h>
#include <string.h>

namespace Slide {
constexpr int width = 128;
constexpr unsigned long durationMs = 250;

// Quadratic ease-out. Only the last frame fully replaces the outgoing image.
inline int distance(unsigned long elapsed)
{
  if (elapsed >= durationMs) return width;
  const auto left = durationMs - elapsed;
  constexpr auto square = durationMs * durationMs;
  return width - (width * left * left + square - 1) / square;
}

// dest may equal oldRow when another turn interrupts the current slide.
template<typename Pixel>
inline void compose(Pixel* dest, const Pixel* oldRow, const Pixel* newRow,
                    int direction, int offset)
{
  const int remaining = width - offset;
  memmove(dest + (direction < 0 ? offset : 0), oldRow + (direction > 0 ? offset : 0),
          remaining * sizeof(Pixel));
  memcpy(dest + (direction > 0 ? remaining : 0), newRow + (direction < 0 ? remaining : 0),
         offset * sizeof(Pixel));
}
}

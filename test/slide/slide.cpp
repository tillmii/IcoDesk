#include "../../src/Frame.h"
#include <cassert>

int main()
{
  using namespace Slide;
  static_assert(sizeof(Frame) == 10240, "Packed frame size");
  Palette palette;
  Frame frame = {};
  uint8_t row[width];
  for (int i = 0; i < 16; ++i) {
    assert(palette.index(i * 1234) == i);
    assert(palette.index(i * 1234) == i);
  }
  for (int start = -2; start <= width; ++start) {
    for (int len = 0; len <= width + 2; ++len) {
      frame.fill(0, 159, width, 1, 13);
      frame.fill(start, 159, len, 3, 5);
      frame.read(159, row);
      for (int x = 0; x < width; ++x)
        assert(row[x] == (x >= start && x < start + len ? 5 : 13));
    }
  }
  assert(distance(0) == 0 && distance(durationMs) == width);
  for (unsigned long t = 1; t <= durationMs; ++t)
    assert(distance(t) >= distance(t - 1) && distance(t) <= width);

  uint8_t oldRow[width], newRow[width], result[width];
  for (int direction = -1; direction <= 1; direction += 2) {
    for (int n = 0; n <= width; ++n) {
      for (int x = 0; x < width; ++x) {
        oldRow[x] = x;
        newRow[x] = width + x;
      }
      compose(result, oldRow, newRow, direction, n);
      compose(oldRow, oldRow, newRow, direction, n);
      for (int x = 0; x < width; ++x) {
        assert(result[x] == (x + direction * n + 2 * width) % (2 * width));
        assert(oldRow[x] == result[x]);
      }
    }
  }
}

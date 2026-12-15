#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

namespace Deck {
constexpr int keys = 15;
constexpr size_t reportSize = 1024, chunk = reportSize - 8;
inline uint16_t presses(const uint8_t *p, size_t n, uint16_t &held) {
  if (n < 4 + keys || p[0] != 1 || p[1] || p[2] != keys || p[3]) return 0;
  uint16_t mask = 0;
  for (int i = 0; i < keys; ++i) {
    if (p[4 + i] > 1) return 0;
    mask |= p[4 + i] << i;
  }
  uint16_t down = mask & ~held;
  held = mask;
  return down;
}
inline size_t report(uint8_t *out, uint8_t key, uint16_t page, const uint8_t *image, size_t left) {
  size_t count = left > chunk ? chunk : left;
  uint8_t header[] = {2,
                      7,
                      key,
                      uint8_t(count == left),
                      uint8_t(count),
                      uint8_t(count >> 8),
                      uint8_t(page),
                      uint8_t(page >> 8)};
  memcpy(out, header, 8);
  memcpy(out + 8, image, count);
  memset(out + 8 + count, 0, chunk - count);
  return count;
}
}  // namespace Deck

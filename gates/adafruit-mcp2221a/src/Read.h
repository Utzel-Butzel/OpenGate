#pragma once
#include <stdint.h>
#include <stddef.h>
namespace I2c {
inline bool complete(const uint8_t *p, size_t n, int count) {
  return count > 0 && count <= 60 && n >= size_t(4 + count) && p[0] == 0x40 && !p[1] && p[2] == 0x55 &&
         p[3] == count;
}
inline float tmp102(const uint8_t *p) {
  return int16_t((p[0] << 8) | (p[1] & 0xf0)) / 256.f;
}
} // namespace I2c

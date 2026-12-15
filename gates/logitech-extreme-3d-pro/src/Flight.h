#pragma once
#include <stdint.h>
#include <stddef.h>
namespace Flight {
// X/Y and hat share 24 bits. The BLE report has four 8-bit axes.
inline bool pack(const uint8_t *p, size_t n, uint8_t *out) {
  if (n < 7)
    return false;
  out[0] = (p[0] >> 2) | (p[1] << 6);
  out[1] = (p[1] >> 4) | (p[2] << 4);
  out[2] = p[3];
  out[3] = p[5];
  out[4] = p[4];
  out[5] = p[6] & 15;
  out[6] = p[2] >> 4;
  return true;
}
} // namespace Flight

#pragma once
#include <stdint.h>
#include <stddef.h>
namespace Fnb {
inline uint8_t checksum(const uint8_t *p) {
  uint8_t crc = 0x42;
  for (int i = 1; i < 63; i++) {
    crc ^= p[i];
    for (int b = 0; b < 8; b++)
      crc = (crc << 1) ^ ((crc & 128) ? 0x39 : 0);
  }
  return crc;
}
inline uint32_t read32(const uint8_t *p) {
  return p[0] | p[1] << 8 | p[2] << 16 | uint32_t(p[3]) << 24;
}
inline bool sample(const uint8_t *p, size_t n, float &v, float &a) {
  if (n != 64 || p[0] != 0xaa || p[1] != 4 || checksum(p) != p[63])
    return false;
  v = a = 0;
  for (int i = 2; i < 62; i += 15) {
    v += read32(p + i) / 400000.f;
    a += read32(p + i + 4) / 400000.f;
  }
  return true;
}
} // namespace Fnb

#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

// Sliding window recovers from truncated messages and interleaved bus traffic.
template <size_t N> struct Window {
  uint8_t bytes[N]{};
  size_t used = 0;
  bool push(uint8_t b) {
    if (used == N) {
      memmove(bytes, bytes + 1, N - 1);
      --used;
    }
    bytes[used++] = b;
    return used == N;
  }
};
inline uint16_t modbusCrc(const uint8_t *p, size_t size) {
  uint16_t crc = 0xffff;
  while (size--) {
    crc ^= *p++;
    for (unsigned i = 0; i < 8; i++)
      crc = (crc >> 1) ^ ((crc & 1) ? 0xa001 : 0);
  }
  return crc;
}
inline bool deskPosition(const uint8_t *p, uint16_t &position) {
  if (p[0] != 0x55 || p[1] != 0x92)
    return false;
  unsigned sum = 0;
  for (int i = 1; i < 6; ++i) {
    sum += p[i];
    if (sum > 255)
      sum -= 255;
  }
  if (sum != 255)
    return false;
  position = p[2] | p[3] << 8;
  return position < 10000;
}
inline bool radarFrame(const uint8_t *p) {
  return !memcmp(p, "\xf4\xf3\xf2\xf1\x0d\x00\x02\xaa", 8) && p[8] <= 3 &&
         !memcmp(p + 17, "\x55\x00\xf8\xf7\xf6\xf5", 6);
}
inline uint8_t cnSum(const uint8_t *p, size_t n) {
  uint8_t sum = 0xfc;
  while (n--)
    sum -= *p++;
  return sum;
}

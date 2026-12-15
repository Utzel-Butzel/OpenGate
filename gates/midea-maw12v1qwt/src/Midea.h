#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>
inline uint8_t mideaCrc(const uint8_t *p, size_t n) {
  uint8_t c = 0;
  while (n--) {
    c ^= *p++;
    for (int j = 0; j < 8; j++)
      c = (c >> 1) ^ ((c & 1) ? 0x8c : 0);
  }
  return c;
}
inline uint8_t checksum(const uint8_t *p, size_t n) {
  uint8_t v = 0;
  while (n--)
    v -= *p++;
  return v;
}
inline size_t encodeAC(uint8_t *p, uint8_t protocol, uint8_t id, int mode = -1, int temp = 24) {
  const bool query = mode < 0;
  size_t n = query ? 34 : 36;
  memset(p, 0, n);
  p[0] = 0xaa;
  p[1] = n - 1;
  p[2] = 0xac;
  p[3] = p[1] ^ p[2];
  p[8] = protocol;
  p[9] = query ? 3 : 2;
  uint8_t *d = p + 10;
  if (query) {
    uint8_t request[] = {0x41, 0x81, 0, 0xff, 3, 0xff, 0, 2};
    memcpy(d, request, sizeof request);
    d[20] = 3;
    d[21] = id;
  } else {
    d[0] = 0x40;
    d[1] = mode ? 3 : 2;
    d[2] = ((mode ? mode : 2) << 5) | (temp - 16);
    d[3] = 102;
    d[4] = d[5] = 0x7f;
    d[18] = temp - 12;
    d[23] = id;
  }
  p[n - 2] = mideaCrc(d, n - 12);
  p[n - 1] = checksum(p + 1, n - 2);
  return n;
}
inline bool validAC(const uint8_t *p, size_t n) {
  return n >= 26 && p[0] == 0xaa && p[1] == n - 1 && p[2] == 0xac && p[10] == 0xc0 &&
         checksum(p + 1, n - 1) == 0 && mideaCrc(p + 10, n - 12) == p[n - 2];
}

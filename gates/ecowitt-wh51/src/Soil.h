#pragma once
#include <stdint.h>
inline bool validSoil(const uint8_t (&p)[14]) {
  if (p[0] != 0x51 || p[6] > 100)
    return false;
  uint8_t crc = 0, sum = 0;
  for (unsigned i = 0; i < 12; i++) {
    sum += p[i];
    crc ^= p[i];
    for (int j = 0; j < 8; j++)
      crc = (crc << 1) ^ ((crc & 128) ? 0x31 : 0);
  }
  return crc == p[12] && uint8_t(sum + crc) == p[13];
}

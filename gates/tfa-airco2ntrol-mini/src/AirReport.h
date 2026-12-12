#pragma once
#include <stddef.h>
#include <Measurement.h>

namespace AirReport {
// Legacy frame layout adapted from Michael Heinemann's CO2Meter (MIT, see LICENSE).
constexpr uint8_t feature[8] = {0xc4,0xc6,0xc0,0x92,0x40,0x23,0xdc,0x96};

inline bool valid(const uint8_t *p) {
  return p[4] == 0x0d && p[3] == uint8_t(p[0] + p[1] + p[2]);
}

inline bool update(const uint8_t *p, size_t n, int64_t now, Instrument::Measurement &m) {
  if (n < 5 || n > 8) return false;
  uint8_t legacy[8];
  if (!valid(p)) {
    if (n != 8) return false;
    constexpr uint8_t index[] = {2,4,0,7,1,6,5,3};
    constexpr uint8_t offset[] = {0x84,0x47,0x56,0xd6,0x07,0x93,0x93,0x56};
    uint8_t shifted[8];
    for (int i = 0; i < 8; ++i) shifted[index[i]] = p[i] ^ feature[index[i]];
    for (int i = 0; i < 8; ++i)
      legacy[i] = uint8_t(((shifted[i] >> 3) | (shifted[(i+7)%8] << 5)) - offset[i]);
    if (!valid(legacy)) return false;
    p = legacy;
  }
  const int raw = (p[1] << 8) | p[2];
  if (p[0] == 0x50 && raw > 0 && raw != 65535) m.co2 = {float(raw), now};
  else if (p[0] == 0x42 && raw >= 3200 && raw <= 6400)
    m.temperature = {raw / 16.0f - 273.15f, now};
  else return false;
  m.status = "Receiving measurements";
  return true;
}
}

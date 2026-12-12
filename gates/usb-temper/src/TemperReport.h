#pragma once
#include <stddef.h>
#include <Measurement.h>

namespace Temper {
inline bool update(bool humid, const uint8_t *p, size_t n, int64_t now, Instrument::Measurement &m) {
  if (n != 8 || p[0] != 0x80) return false;
  const int raw = (p[2] << 8) | p[3];
  if (!humid) {
    // FM75 reports signed 8.8 fixed point temperatures.
    const float t = (raw >= 32768 ? raw - 65536 : raw) / 256.0f;
    if (t < -55 || t > 125) return false;
    m.temperature = {t, now};
    m.humidity = {};
  } else {
    // SHT1x, 14-bit temperature and 12-bit relative humidity.
    const int h = (p[4] << 8) | p[5];
    if (raw > 16383 || h > 4095) return false;
    float t = raw * 0.01f - 39.7f;
    float rh = -2.0468f + 0.0367f*h - 1.5955e-6f*h*h + (t - 25)*(0.01f + 0.00008f*h);
    m.temperature = {t, now};
    m.humidity = {rh < 0 ? 0 : rh > 100 ? 100 : rh, now};
  }
  m.status = "Receiving measurements";
  return true;
}
}

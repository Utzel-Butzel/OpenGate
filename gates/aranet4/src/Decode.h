#pragma once
#include <BleSensor.h>
inline bool aranet(const uint8_t *p, size_t n, const char *, BleSensor::Reading &out) {
  // The first manufacturer byte is a flag field. Bit 5 enables extended readings.
  if (n != 24 || p[0] != 2 || p[1] != 7 || !(p[2] & 0x20))
    return false;
  auto word = [p](int i) { return p[i] | p[i + 1] << 8; };
  if (word(10) < 0x8000)
    out.add("co2_ppm", word(10));
  if (!(word(12) & 0x4000))
    out.add("temperature_C", int16_t(word(12)) * 0.05f, 2);
  if (word(14) < 0x8000)
    out.add("pressure_hPa", word(14) / 10.f, 1);
  if (p[16] <= 100)
    out.add("humidity_percent", p[16]);
  if (p[17] <= 100)
    out.add("battery_percent", p[17]);
  return out.count;
}

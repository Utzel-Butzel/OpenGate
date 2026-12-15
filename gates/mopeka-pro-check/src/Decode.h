#pragma once
#include <BleSensor.h>
inline bool mopeka(const uint8_t *p, size_t n, const char *, BleSensor::Reading &out) {
  if (n != 12 || p[0] != 0x59 || p[1] || p[2] != 3)
    return false;
  float t = p[4] & 127;
  int quality = p[6] >> 6;
  out.add("temperature_C", t - 40);
  out.add("quality", quality);
  if (quality >= 2) {
    // Mopeka's temperature compensation for LPG, not water.
    int ticks = p[5] | (p[6] & 63) << 8;
    out.add("liquid_mm", ticks * (0.573045f - t * (0.002822f + t * 0.00000535f)));
  }
  return true;
}

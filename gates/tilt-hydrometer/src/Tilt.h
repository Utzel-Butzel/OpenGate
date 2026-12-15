#pragma once
#include <BleSensor.h>

namespace Tilt {
inline bool decode(const uint8_t *data, size_t n, const char *, BleSensor::Reading &out) {
  using BleSensor::be16;
  static constexpr uint8_t prefix[] = {0x4c, 0, 2, 0x15, 0xa4, 0x95, 0xbb};
  static constexpr uint8_t suffix[] = {0xc5, 0xb1, 0x4b, 0x44, 0xb5, 0x12,
                                       0x13, 0x70, 0xf0, 0x2d, 0x74, 0xde};
  static constexpr const char *colors[] = {"Red",    "Green", "Black",  "Purple",
                                           "Orange", "Blue",  "Yellow", "Pink"};
  if (n != 25 || memcmp(data, prefix, sizeof(prefix)) || memcmp(data + 8, suffix, sizeof(suffix)))
    return false;
  if (data[7] % 16 || data[7] < 16 || data[7] > 128) return false;
  int16_t major = be16(data + 20);
  uint16_t minor = be16(data + 22);
  if (major == 999) return false;  // Firmware version beacon.
  bool pro = minor >= 5000;
  float fahrenheit = major / (pro ? 10.f : 1.f);
  float gravity = minor / (pro ? 10000.f : 1000.f);
  if (fahrenheit < -40 || fahrenheit > 212 || gravity < 0.5f || gravity > 2.f) return false;
  out.color = colors[data[7] / 16 - 1];
  out.add("specific_gravity", gravity, pro ? 4 : 3);
  out.add("temperature_C", (fahrenheit - 32) * 5 / 9, 2);
  out.add("temperature_F", fahrenheit, pro ? 1 : 0);
  return true;
}
}  // namespace Tilt

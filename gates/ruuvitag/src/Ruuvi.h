#pragma once
#include <BleSensor.h>

namespace Ruuvi {
inline bool decode(const uint8_t *data, size_t n, const char *, BleSensor::Reading &out) {
  using BleSensor::be16;
  if (n != 26 || data[0] != 0x99 || data[1] != 4 || data[2] != 5) return false;
  const auto *p = data + 2;
  int16_t temperature = be16(p + 1);
  if (temperature != INT16_MIN) out.add("temperature_C", temperature * 0.005f, 3);
  if (be16(p + 3) <= 40000) out.add("humidity_percent", be16(p + 3) / 400.f, 4);
  if (be16(p + 5) != 0xffff) out.add("pressure_Pa", 50000 + be16(p + 5));
  const char *axes[] = {"x_mg", "y_mg", "z_mg"};
  for (int i = 0; i < 3; i++) {
    int16_t acceleration = be16(p + 7 + 2 * i);
    if (acceleration != INT16_MIN) out.add(axes[i], acceleration);
  }
  auto power = be16(p + 13);
  if ((power >> 5) != 2047) out.add("battery_mV", 1600 + (power >> 5));
  if ((power & 31) != 31) out.add("tx_dBm", (power & 31) * 2 - 40);
  if (p[15] != 255) out.add("movement_count", p[15]);
  if (be16(p + 16) != 0xffff) out.add("sequence", be16(p + 16));
  return out.count > 0;
}
}  // namespace Ruuvi

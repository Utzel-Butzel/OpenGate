#pragma once
#include <BleSensor.h>

namespace Govee {
inline bool decode(const uint8_t *data, size_t n, const char *name, BleSensor::Reading &out) {
  using BleSensor::be16;
  // Several models share the EC88 layout. Use the scan response to identify H5075.
  if (n < 8 || data[0] != 0x88 || data[1] != 0xec || data[2] || !strstr(name, "H5075")) return false;
  if (n != 8 && (n < 12 || memcmp(data + 8, "\x4c\x00\x02\x15", 4))) return false;
  unsigned battery = data[6] & 127;
  if (battery > 100) return false;
  unsigned packed = ((data[3] & 127) << 16) | be16(data + 4);
  float temperature = (packed / 1000) / 10.f;
  if (data[3] & 128) temperature = -temperature;
  bool error = (data[6] & 128) || temperature < -40 || temperature > 80;
  if (!error) {
    out.add("temperature_C", temperature, 1);
    out.add("humidity_percent", (packed % 1000) / 10.f, 1);
  }
  out.add("battery_percent", battery);
  out.add("sensor_error", error);
  return true;
}
}  // namespace Govee

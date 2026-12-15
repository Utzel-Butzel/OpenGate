#pragma once
#include <stddef.h>
#include <stdint.h>
struct Bike {
  int battery = -1;
  uint32_t metres = 0;
  bool odometer = false;
};
inline bool integer(const uint8_t *&p, const uint8_t *end, uint64_t &v) {
  v = 0;
  for (int shift = 0; shift < 64 && p < end; shift += 7) {
    uint8_t b = *p++;
    if (shift == 63 && b > 1)
      return false;
    v |= uint64_t(b & 127) << shift;
    if (!(b & 128))
      return true;
  }
  return false;
}
// LDI sends protobuf deltas. Only commit fields from a complete packet.
inline bool decodeBike(const uint8_t *p, size_t n, Bike &b) {
  auto end = p + n;
  Bike copy = b;
  bool changed = false;
  while (p < end) {
    uint64_t key, v;
    if (!integer(p, end, key) || key < 8)
      return false;
    switch (key & 7) {
    case 0:
      if (!integer(p, end, v))
        return false;
      if (key == 80 && v <= 100) {
        copy.battery = v;
        changed = true;
      }
      if (key == 96 && v <= UINT32_MAX) {
        copy.metres = v;
        copy.odometer = true;
        changed = true;
      }
      continue;
    case 1:
      v = 8;
      break;
    case 2:
      if (!integer(p, end, v))
        return false;
      break;
    case 5:
      v = 4;
      break;
    default:
      return false;
    }
    if (v > size_t(end - p))
      return false;
    p += v;
  }
  b = copy;
  return changed;
}

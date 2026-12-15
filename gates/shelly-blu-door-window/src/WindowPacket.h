#pragma once
#include <stddef.h>
#include <stdint.h>
struct Reading {
  int id = -1, open = -1, rotation = -32768, battery = -1;
};
inline bool parseWindow(const uint8_t *p, size_t n, Reading &r) {
  if (!n || (p[0] & 0xe1) != 0x40)
    return false;
  for (size_t i = 1; i < n;) {
    uint8_t key = p[i++];
    int len = key == 5 ? 3 : key == 63 ? 2 : 1;
    if (i + len > n)
      return false;
    switch (key) {
    case 0:
      r.id = p[i];
      break;
    case 1:
      r.battery = p[i];
      break;
    case 5:
    case 58:
      break;
    case 45:
      if (p[i] > 1)
        return false;
      r.open = p[i];
      break;
    case 63:
      r.rotation = int16_t(p[i] | p[i + 1] << 8);
      break;
    default:
      return false;
    }
    i += len;
  }
  return r.id >= 0 && (r.open >= 0 || r.rotation != -32768);
}

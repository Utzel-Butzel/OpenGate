#pragma once
#include <stddef.h>
#include <stdint.h>
struct Click {
  uint8_t id, kind;
};
inline bool buttonPacket(const uint8_t *p, size_t n, Click &c) {
  if (n < 5 || (p[0] & 0xe1) != 0x40)
    return false;
  bool packet = false;
  for (size_t i = 1; i + 1 < n; i += 2) {
    switch (p[i]) {
    case 0:
      c.id = p[i + 1];
      packet = true;
      break;
    case 1:
      break;
    case 0x3a:
      c.kind = p[i + 1];
      return packet && (c.kind == 1 || c.kind == 2);
    default:
      return false;
    }
  }
  return false;
}

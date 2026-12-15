#pragma once
#include <stddef.h>
#include <stdint.h>
// MIoT subscribe response (03) or individual property change (04).
inline int kettleReading(const uint8_t *p, size_t n) {
  if (n < 6 || p[0] != n || p[1] != 0x20 || (p[4] != 3 && p[4] != 4))
    return -1;
  size_t header = p[4] == 3 ? 7 : 5, off = 6;
  for (unsigned i = 0; i < p[5]; i++) {
    if (off + header > n)
      return -1;
    unsigned len = p[off + header - 2];
    if (off + header + len > n)
      return -1;
    if (p[off] == 3 && p[off + 1] == 6 && len == 1 && p[off + header] <= 105)
      return p[off + header];
    off += header + len;
  }
  return -1;
}

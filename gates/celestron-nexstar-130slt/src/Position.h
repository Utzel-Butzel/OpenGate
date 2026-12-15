#pragma once
#include <stdint.h>
namespace NexStar {
inline bool decode(const char *s, double &ra, double &dec) {
  if (s[8] != ',' || s[17] != '#')
    return false;
  uint32_t a[2] = {};
  for (int j = 0; j < 2; j++)
    for (int i = 0; i < 8; i++) {
      char c = s[i + 9 * j];
      int v = c >= '0' && c <= '9'   ? c - '0'
              : c >= 'A' && c <= 'F' ? c - 'A' + 10
              : c >= 'a' && c <= 'f' ? c - 'a' + 10
                                     : -1;
      if (v < 0)
        return false;
      a[j] = (a[j] << 4) | v;
    }
  ra = a[0] * (24. / 4294967296.);
  dec = int32_t(a[1]) * (360. / 4294967296.);
  return dec >= -90 && dec <= 90;
}
} // namespace NexStar

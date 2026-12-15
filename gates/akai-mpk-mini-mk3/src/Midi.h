#pragma once
#include <stdint.h>
namespace Midi {
inline unsigned encode(const uint8_t *p, uint32_t time, uint8_t *out) {
  unsigned cin = p[0] & 15;
  if (cin < 8 || cin > 14 || cin != p[1] >> 4 || p[2] > 127)
    return 0;
  bool shortEvent = cin == 12 || cin == 13;
  if (!shortEvent && p[3] > 127)
    return 0;
  out[0] = 0x80 | ((time >> 7) & 63);
  out[1] = 0x80 | (time & 127);
  out[2] = p[1];
  out[3] = p[2];
  out[4] = p[3];
  return shortEvent ? 4 : 5;
}
} // namespace Midi

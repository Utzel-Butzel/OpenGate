#pragma once
#include <stdint.h>
struct Alarm {
  uint16_t id;
  const char *name;
  int battery;
};
inline bool parseLeak(uint64_t row, Alarm &a) {
  uint8_t bytes[6], check = 0;
  for (int i = 5; i >= 0; i--) {
    bytes[i] = row;
    row >>= 8;
    if (i < 5)
      check ^= bytes[i];
  }
  if ((bytes[5] & 0xe1) != 0xa1 || ((check ^ (check >> 4)) & 15) != ((bytes[5] >> 1) & 15))
    return false;
  a.id = uint16_t(bytes[0]) << 8 | bytes[1];
  if (a.id == 65535)
    return false;
  a.battery = -1;
  switch ((bytes[2] & 15) * 256 + bytes[3]) {
  case 0xafa:
    a.name = "button";
    break;
  case 0xbfb:
    a.name = "leak";
    break;
  case 0xdfd:
    a.name = "heartbeat";
    break;
  default:
    if ((bytes[2] & 15) != 12 || bytes[3] > 100)
      return false;
    a.name = "battery";
    a.battery = bytes[3];
    break;
  }
  return true;
}

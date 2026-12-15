#pragma once
#include <stdint.h>
#include <math.h>
#include <string.h>
namespace Uni {
struct Frame {
  uint8_t b[14]{};
  const char *unit = nullptr;
  double value = 0;
  int range = 0;
  bool overload = false;
  bool push(uint8_t byte) {
    memmove(b, b + 1, 13);
    b[13] = byte & 127;
    if (b[12] != 13 || b[13] != 10 || b[0] < '0' || b[0] > '7')
      return false;
    range = b[0] - '0';
    int raw = 0;
    for (int i = 1; i <= 5; i++) {
      if (b[i] < '0' || b[i] > '9')
        return false;
      raw = 10 * raw + (b[i] - '0');
    }
    int scale = 0;
    switch (b[6]) {
    case 0x3b:
      unit = "V";
      scale = range == 4 ? -5 : range - 4;
      if (range > 4)
        return false;
      break;
    case 0x3d:
      unit = "A";
      scale = range - 8;
      if (range > 1)
        return false;
      break;
    case 0x3f:
      unit = "A";
      scale = range - 6;
      if (range > 1)
        return false;
      break;
    case 0x30:
      unit = "A";
      scale = -3;
      break;
    case 0x39:
      unit = "A";
      scale = range - 4;
      if (range > 3)
        return false;
      break;
    case 0x33:
    case 0x35:
      unit = "ohm";
      scale = range - 2;
      if (range > 6)
        return false;
      break;
    case 0x31:
      unit = "V";
      scale = -4;
      break;
    case 0x32:
      unit = "Hz";
      scale = range - (range > 2 ? 3 : 2);
      break;
    case 0x36:
      unit = "F";
      scale = range - 12;
      break;
    default:
      return false;
    }
    overload = (b[7] & 1) || (b[9] & 8);
    value = raw * pow(10., scale) * ((b[7] & 4) ? -1 : 1);
    return true;
  }
};
} // namespace Uni

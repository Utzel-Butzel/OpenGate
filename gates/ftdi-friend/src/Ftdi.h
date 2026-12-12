#pragma once
#include <stdint.h>
#include <stddef.h>

namespace Ftdi {
constexpr uint32_t rates[] = {9600,19200,38400,57600,115200};
// FT232R SET_BAUD_RATE encodes the fractional eighths in a permuted
// three-bit field. Bit 16 is passed in the USB request's index.
inline uint32_t divisor(uint32_t baud) {
  constexpr uint32_t fraction[] = {0,3,2,4,1,5,6,7};
  for (auto rate : rates) {
    if (baud == rate) {
      uint32_t ticks = (24000000 + baud / 2) / baud;
      return (ticks >> 3) | (fraction[ticks & 7] << 14);
    }
  }
  return 0;
}
inline size_t payload(size_t size) { return size >= 2 && size <= 64 ? size - 2 : 0; }
}

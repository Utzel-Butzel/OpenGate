#pragma once
#include <stdint.h>
namespace Davis {
inline uint16_t crc(uint16_t c, uint8_t b) {
  c ^= b << 8;
  for (int i = 0; i < 8; i++)
    c = (c << 1) ^ ((c & 0x8000) ? 0x1021 : 0);
  return c;
}
struct Packet {
  uint8_t bytes[99];
  unsigned used = 0;
  bool push(uint8_t b) {
    if (used < 3 && b != "LOO"[used]) {
      used = b == 'L' ? 1 : 0;
      bytes[0] = 'L';
      return false;
    }
    bytes[used++] = b;
    if (used != 99)
      return false;
    used = 0;
    uint16_t check = 0;
    for (uint8_t v : bytes)
      check = crc(check, v);
    return !check && !bytes[4] && bytes[95] == 10 && bytes[96] == 13;
  }
};
} // namespace Davis

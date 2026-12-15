#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

namespace Shunt {
inline bool hex(const char *s, uint8_t *out, size_t count, bool colon = false) {
  for (size_t i = 0; i < count; ++i) {
    if (i && colon && *s++ != ':') return false;
    unsigned byte = 0;
    for (int j = 0; j < 2; ++j) {
      int c = *s++;
      if ('0' <= c && c <= '9')
        c -= '0';
      else if ('a' <= (c | 32) && (c | 32) <= 'f')
        c = (c | 32) - 'a' + 10;
      else
        return false;
      byte = byte * 16 + c;
    }
    out[i] = byte;
  }
  return !*s;
}

struct Packet {
  uint8_t mac[6], payload[18];
};

inline bool unpack(const uint8_t *p, size_t n, Packet &packet) {
  // Victron company ID, Instant Readout and battery monitor record.
  if (n != 25 || p[0] != 0xe1 || p[1] != 2 || p[2] != 0x10 || p[6] != 2) return false;
  memcpy(packet.payload, p + 7, sizeof(packet.payload));
  return true;
}

struct Reading {
  int voltage, current;
  unsigned consumed, soc, alarms;
};

// Little-endian packed battery monitor record. The two low bits of byte 8
// are the auxiliary input mode. The signed current spans the next 22 bits.
inline bool decode(const uint8_t *p, Reading &r) {
  r.voltage = int16_t(p[2] | p[3] << 8);
  r.alarms = p[4] | p[5] << 8;
  r.current = (p[8] >> 2) | p[9] << 6 | p[10] << 14;
  if (r.current & 0x200000) r.current -= 0x400000;
  r.consumed = p[11] | p[12] << 8 | (p[13] & 15) << 16;
  r.soc = (p[13] >> 4) | (p[14] & 0x3f) << 4;
  return (r.soc <= 1000 || r.soc == 1023) && r.voltage >= 0;
}
}  // namespace Shunt

#pragma once
#include <stddef.h>
#include <stdint.h>

namespace Cdc {
struct Port {
  uint8_t control = 0, data = 0, endpoint = 0, packet = 0;
  bool lineState = false;
};

inline bool descriptor(const uint8_t *p, const uint8_t *end) {
  return end - p >= 2 && p[0] >= 2 && p[0] <= end - p;
}

// A composite device's data interface can appear before its control interface.
inline bool findInput(const uint8_t *bytes, const uint8_t *end, Port &port) {
  bool match = false;
  for (const uint8_t *p = bytes; descriptor(p, end); p += p[0]) {
    if (p[1] == 4) {
      match = p[0] >= 9 && p[2] == port.data && p[3] == 0 && p[5] == 10;
    } else if (match && p[1] == 5 && p[0] >= 7 && (p[2] & 0x80) &&
               (p[2] & 15) && (p[3] & 3) == 2) {
      unsigned packet = p[4] | (p[5] << 8);
      if (packet == 8 || packet == 16 || packet == 32 || packet == 64) {
        port.endpoint = p[2];
        port.packet = packet;
        return true;
      }
    }
  }
  return false;
}
inline Port find(const uint8_t *bytes, size_t size) {
  const uint8_t *end = bytes + size;
  Port port;
  bool acm = false, linked = false;
  const uint8_t *p = bytes;
  for (; descriptor(p, end); p += p[0]) {
    if (p[1] == 4) {
      if (linked && findInput(bytes, end, port)) return port;
      port = {};
      linked = false;
      acm = p[0] >= 9 && p[3] == 0 && p[5] == 2 && p[6] == 2;
      if (acm) port.control = p[2];
    } else if (acm && p[1] == 0x24 && p[0] >= 4) {
      if (p[2] == 2) port.lineState = p[3] & 2;
      if (p[0] < 5 || p[4] == port.control) continue;
      const bool association = p[2] == 6 && p[3] == port.control; // CDC Union
      const bool callManagement = p[2] == 1 && !linked;
      if (association || callManagement) {
        port.data = p[4];
        linked = true;
      }
    }
  }
  if (p == end && linked && findInput(bytes, end, port)) return port;
  return {};
}
}

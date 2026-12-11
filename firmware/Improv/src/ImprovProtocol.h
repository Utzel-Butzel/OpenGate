#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace ImprovProtocol {
inline uint8_t checksum(const uint8_t *data, size_t length) {
  uint8_t sum = 0;
  while (length--) sum += *data++;
  return sum;
}

struct Credentials { char ssid[33]; char password[65]; };

inline bool decodeCredentials(const uint8_t *data, size_t length, Credentials &out) {
  if (length < 2) return false;
  size_t ssid = data[0];
  if (!ssid || ssid > 32 || ssid + 2 > length) return false;
  size_t pass = data[1 + ssid];
  if (pass > 64 || ssid + pass + 2 != length ||
      memchr(data + 1, 0, ssid) || memchr(data + 2 + ssid, 0, pass)) return false;
  out = {};
  memcpy(out.ssid, data + 1, ssid);
  memcpy(out.password, data + 2 + ssid, pass);
  return true;
}

enum class Frame { Partial, Complete, Invalid };

struct Receiver {
  uint8_t bytes[265]{};
  size_t used = 0;
  Frame push(uint8_t value, bool serial) {
    if (serial && used < 8) {
      static constexpr uint8_t prefix[] = {'I','M','P','R','O','V',1,3};
      if (value != prefix[used]) {
        used = value == 'I' ? 1 : 0;
        bytes[0] = 'I';
        return Frame::Partial;
      }
    }
    bytes[used++] = value;
    size_t header = serial ? 9 : 2;
    if (used < header || used < header + bytes[header - 1] + 1) return Frame::Partial;
    size_t length = used;
    used = 0;
    return checksum(bytes, length - 1) == value ? Frame::Complete : Frame::Invalid;
  }
};
}

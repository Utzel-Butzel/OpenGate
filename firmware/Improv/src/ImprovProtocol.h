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

// BLE returns all visible networks in one length-prefixed RPC notification.
// Reserve three bytes for ATT and three for the command, length and checksum.
struct WifiList {
  uint8_t bytes[258]{4, 0};
  bool append(const char *ssid, const char *rssi, const char *auth, size_t mtu) {
    size_t nameSize = strlen(ssid);
    if (!nameSize || nameSize > 32) return false;
    size_t size = bytes[1] + nameSize + strlen(rssi) + strlen(auth) + 3;
    if (size > 255 || size + 6 > mtu) return false;
    // The scan is strongest first. Keep only the first BSSID for each name.
    for (size_t i = 2; i < size_t(bytes[1]) + 2;) {
      if (bytes[i] == nameSize && !memcmp(bytes + i + 1, ssid, nameSize)) return false;
      for (int field = 0; field < 3; ++field) i += 1 + bytes[i];
    }
    const char *fields[] = {ssid, rssi, auth};
    for (auto field : fields) {
      size_t length = strlen(field);
      bytes[2 + bytes[1]] = length;
      memcpy(bytes + 3 + bytes[1], field, length);
      bytes[1] += 1 + length;
    }
    return true;
  }
  size_t finish() {
    bytes[2 + bytes[1]] = checksum(bytes, 2 + bytes[1]);
    return 3 + bytes[1];
  }
};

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

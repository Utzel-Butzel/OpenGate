#pragma once
#include <stdint.h>
#include <string.h>

namespace BleSensor {
inline uint16_t be16(const uint8_t *p) { return uint16_t(p[0]) << 8 | p[1]; }

struct Address {
  uint8_t bytes[6]{};
  bool operator==(const Address &other) const { return !memcmp(bytes, other.bytes, sizeof(bytes)); }
  bool parse(const char *text) {
    if (strlen(text) != 17) return false;
    for (unsigned i = 0; i < 17; i++) {
      char c = text[i];
      if (i % 3 == 2) {
        if (c != ':') return false;
        continue;
      }
      if (c >= 'a' && c <= 'f') c -= 'a' - 'A';
      if (c >= '0' && c <= '9')
        c -= '0';
      else if (c >= 'A' && c <= 'F')
        c -= 'A' - 10;
      else
        return false;
      if (i % 3)
        bytes[i / 3] |= c;
      else
        bytes[i / 3] = c << 4;
    }
    return true;
  }
};

struct Packet {
  Address mac;
  uint32_t received;
  int rssi;
  uint8_t length;
  uint8_t bytes[62];  // Legacy advertisement and optional scan response.
};

struct Field {
  const char *key;
  float value;
  unsigned precision;
};

struct Reading {
  const char *color = nullptr;
  Field fields[10];
  uint8_t count = 0;
  void add(const char *key, float value, unsigned precision = 0) {
    if (count < sizeof(fields) / sizeof(fields[0])) fields[count++] = {key, value, precision};
  }
};

using Decode = bool (*)(const uint8_t *, size_t, const char *, Reading &);
struct Profile {
  const char *name;
  const char *storage;
  Decode decode;
  bool activeScan;
  bool requireAddress;
};

inline bool decodePacket(const Packet &packet, Decode decode, Reading &reading) {
  if (packet.length > sizeof(packet.bytes)) return false;
  char name[63]{};
  // Walk the length-prefixed AD structures first. The name can follow the data.
  for (size_t i = 0; i < packet.length;) {
    size_t len = packet.bytes[i++];
    if (!len) continue;
    if (len > packet.length - i) return false;
    if (packet.bytes[i] == 9 || (packet.bytes[i] == 8 && !name[0])) {
      memcpy(name, packet.bytes + i + 1, len - 1);
      name[len - 1] = 0;
    }
    i += len;
  }
  for (size_t i = 0; i < packet.length;) {
    size_t len = packet.bytes[i++];
    if (!len) continue;
    if (packet.bytes[i] == 0xff && decode(packet.bytes + i + 1, len - 1, name, reading)) return true;
    i += len;
  }
  return false;
}

struct Sensor {
  Address mac;
  uint32_t received;
  int rssi;
  Reading reading;
  bool fresh = false;
};

struct Receiver {
  Sensor sensors[8]{};
  Address target{};
  bool filtered = false;
  void expire(uint32_t now) {
    for (auto &s : sensors)
      if (s.fresh && now - s.received >= 60000) s.fresh = false;
  }
  void receive(const Profile &profile, const Packet &packet) {
    if (filtered ? !(packet.mac == target) : profile.requireAddress) return;
    Reading reading{};
    if (!decodePacket(packet, profile.decode, reading)) return;
    Sensor *slot = nullptr;
    for (auto &s : sensors) {
      if (!s.fresh)
        slot = &s;
      else if (s.mac == packet.mac) {
        slot = &s;
        break;
      }
    }
    if (slot) *slot = {packet.mac, packet.received, packet.rssi, reading, true};
  }
};

void begin(const Profile &profile);
void poll();
}  // namespace BleSensor

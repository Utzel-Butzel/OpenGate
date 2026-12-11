#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace Reader {
enum class Mode { None, Keyboard, Ccid };
struct Interface {
  Mode mode = Mode::None;
  uint8_t number = 0, in = 0, out = 0, packet = 0;
};

inline uint32_t little32(const uint8_t *p) {
  return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}

// Match only endpoints belonging to the same interface and alternate setting.
inline Interface discover(const uint8_t *p, size_t remaining) {
  Interface candidate;
  bool apdu = false;
  while (remaining >= 2 && p[0] >= 2 && p[0] <= remaining) {
    if (p[1] == 4) {
      candidate = {};
      apdu = false;
      if (p[0] >= 9 && p[3] == 0) {
        candidate.number = p[2];
        if (p[5] == 3 && p[6] == 1 && p[7] == 1) candidate.mode = Mode::Keyboard;
        if (p[5] == 11 && p[6] == 0 && p[7] == 0) candidate.mode = Mode::Ccid;
      }
    } else if (p[1] == 0x21 && candidate.mode == Mode::Ccid && p[0] >= 54) {
      uint32_t level = little32(p + 40) & 0x70000;
      apdu = (level == 0x20000 || level == 0x40000) && little32(p + 44) >= 15;
    } else if (p[1] == 5 && p[0] >= 7 && (p[2] & 15)) {
      unsigned size = p[4] | p[5] << 8;
      bool input = p[2] & 0x80;
      unsigned type = p[3] & 3;
      if (candidate.mode == Mode::Keyboard && input && type == 3 && size >= 8 && size <= 64) {
        candidate.in = p[2];
        candidate.packet = size;
        return candidate;
      }
      if (candidate.mode == Mode::Ccid && type == 2 &&
          (size == 8 || size == 16 || size == 32 || size == 64)) {
        if (input) candidate.in = p[2];
        else candidate.out = p[2];
      }
    }
    if (apdu && candidate.in && candidate.out) return candidate;
    remaining -= p[0];
    p += p[0];
  }
  return {};
}

constexpr size_t maxId = 128;
inline bool validKeyboardId(const char *text) {
  size_t len = strlen(text);
  if (!len || len > maxId) return false;
  for (size_t i = 0; i < len; ++i) {
    char c = text[i];
    if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
          c == '-' || c == ':' || c == '_')) return false;
  }
  return true;
}

enum class Command : uint8_t { Status = 0x65, PowerOn = 0x62, Uid = 0x6f };
inline size_t encode(uint8_t *p, Command cmd, uint8_t seq) {
  memset(p, 0, 10);
  p[0] = static_cast<uint8_t>(cmd);
  p[6] = seq;
  if (cmd != Command::Uid) return 10;
  const uint8_t getUid[] = {0xff, 0xca, 0, 0, 0};
  p[1] = sizeof(getUid);
  memcpy(p + 10, getUid, sizeof(getUid));
  return 15;
}

enum class Reply { Absent, NeedsPower, Active, Uid, MoreTime, Failed, Malformed };
inline Reply decode(Command cmd, uint8_t seq, const uint8_t *p, size_t n, char *id) {
  if (n < 10 || little32(p + 1) != n - 10 || p[5] != 0 || p[6] != seq ||
      p[0] != (cmd == Command::Status ? 0x81 : 0x80)) return Reply::Malformed;
  unsigned result = p[7] >> 6, slot = p[7] & 3;
  if (result == 2 && n == 10) return Reply::MoreTime;
  if (slot == 2) return Reply::Absent;
  if (result != 0 || slot > 1) return Reply::Failed;
  if (cmd == Command::Status && n == 10) return slot == 1 ? Reply::NeedsPower : Reply::Active;
  if (cmd == Command::PowerOn && slot == 0 && n > 10) return Reply::Active;
  if (cmd != Command::Uid || slot != 0 || p[9] != 0 || n < 13 || n > 28 ||
      p[n - 2] != 0x90 || p[n - 1] != 0) return Reply::Failed;
  const char hex[] = "0123456789ABCDEF";
  const size_t uidBytes = n - 12;
  for (size_t i = 0; i < uidBytes; ++i) {
    id[2*i] = hex[p[10+i] >> 4];
    id[2*i+1] = hex[p[10+i] & 15];
  }
  id[2*uidBytes] = 0;
  return Reply::Uid;
}
class Presentation {
  char held[33]{};
public:
  void removed() { held[0] = 0; }
  bool changed(const char *id) {
    if (strcmp(held, id) == 0) return false;
    strcpy(held, id); // Input is the bounded output of decode().
    return true;
  }
};
}

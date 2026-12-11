#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// The D5100Y's US keyboard profile emits USB HID keyboard page usages.
namespace KeyboardScan {
constexpr size_t limit = 3072;
inline char character(uint8_t key, bool shift) {
  if (key >= 4 && key <= 29) return (shift ? 'A' : 'a') + key - 4;
  if (key >= 30 && key <= 39) return (shift ? "!@#$%^&*()" : "1234567890")[key - 30];
  switch (key) {
    case 44: return ' ';
    case 45: return shift ? '_' : '-';
    case 46: return shift ? '+' : '=';
    case 47: return shift ? '{' : '[';
    case 48: return shift ? '}' : ']';
    case 49: return shift ? '|' : '\\';
    case 51: return shift ? ':' : ';';
    case 52: return shift ? '"' : '\'';
    case 53: return shift ? '~' : '`';
    case 54: return shift ? '<' : ',';
    case 55: return shift ? '>' : '.';
    case 56: return shift ? '?' : '/';
    default: return 0;
  }
}
struct Stroke { uint8_t modifier, key; };
inline Stroke stroke(char c) {
  if (c == '\n') return {0, 40};
  for (uint8_t key = 4; key <= 56; ++key) {
    if (character(key, false) == c) return {0, key};
    if (character(key, true) == c) return {2, key};
  }
  return {0, 0};
}
class Decoder {
  uint8_t previous[6]{};
  char text[limit + 1]{};
  size_t used = 0;
  bool invalid = false;
public:
  void reset() { memset(previous, 0, sizeof(previous)); used = 0; invalid = false; }
  // An invalid or oversized scan is discarded as a unit at the next terminator.
  void report(const uint8_t *keys, void (*complete)(const char *), void (*reject)()) {
    for (int i = 2; i < 8; ++i) {
      uint8_t key = keys[i];
      if (!key || memchr(previous, key, sizeof(previous))) continue;
      if (keys[0] & ~0x22) { invalid = true; continue; } // Only left/right Shift are text modifiers.
      if (key == 40 || key == 88) {
        if (invalid) reject();
        else if (used) { text[used] = 0; complete(text); }
        used = 0;
        invalid = false;
      } else {
        const char c = character(key, keys[0] & 0x22);
        if (!c || used == limit) invalid = true;
        else if (!invalid) text[used++] = c;
      }
    }
    memcpy(previous, keys + 2, sizeof(previous));
  }
};
}

#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// D100H vendor protocol and codes from HamDial v1.0.0 (see licenses/hamdial.txt).
namespace Dial {
constexpr uint8_t reportId = 0xfb;
constexpr size_t size = 64;
constexpr uint8_t token[] = {0x38, 0x90, 0xc4, 0x99, 0xa3, 0x60, 0xaa, 0xad};
constexpr uint64_t heartbeat = 0x24569ef228e145a1, alive = 0x21f45eb71c3587ab;
constexpr uint64_t enable = 0x39b056afd36f9abf, enabled = 0xa1f76adb93f65a78;
constexpr uint64_t disable = 0x5f4e1d1371b29a76, disabled = 0x99bf42ca2354b0af;
constexpr const char *names[] = {"key1", "key2", "key3", "key4", "key5", "key6", "key7", "press", "cw", "ccw"};
constexpr int count = sizeof(names) / sizeof(*names);
constexpr int cw = 8, ccw = 9;

inline void command(uint64_t code, uint8_t (&frame)[size]) {
  memset(frame, 0, size);
  for (int i = 7; i >= 0; --i, code >>= 8) frame[i] = uint8_t(code);
  memcpy(frame + 8, token, sizeof(token));
}

inline uint64_t decode(const uint8_t *frame, size_t length) {
  // GATT identifies the report via its descriptor, outside the payload.
  if (length != size || memcmp(frame + 8, token, sizeof(token))) return 0;
  uint64_t code = 0;
  for (int i = 0; i < 8; ++i) code = (code << 8) | frame[i];
  return code;
}

struct Input {
  uint8_t held = 0;
  int action(uint64_t code) {
    constexpr uint64_t keys[][2] = {
      {0x8e8f5e16ec67281e, 0x028db3660224d0c7},
      {0x22d73cfa751ffbc7, 0x96f6b51a60f4ff67},
      {0x983ae16d833a42a4, 0xabc5377eda49be8b},
      {0x3d2e482ac73d9006, 0x446e3a0ed925a0a2},
      {0xe6ae57c883933971, 0xdc24a2910177965f},
      {0x2e426bb625bb36dd, 0x250846c7e37615f9},
      {0xff79b4421864a3f1, 0x73d198d9c446dfb2},
      {0x838cc9ca145c72ed, 0x85138e54a3497900},
    };
    if (code == 0x3edd5f9e876af42c) return cw;
    if (code == 0xb06be536dbe92e9d) return ccw;
    for (int i = 0; i < cw; ++i) {
      uint8_t mask = 1u << i;
      if (code == keys[i][1]) held &= ~mask;
      if (code == keys[i][0] && !(held & mask)) {
        held |= mask;
        return i;
      }
    }
    return -1;
  }
};

// Each connection starts untrusted. Only a reply to the heartbeat enables
// actions, and only the dial's acknowledgement confirms a feedback change.
struct Link {
  uint32_t ack, sent, feedback;
  bool ready = false;
  int confirmed = -1;
  Input keys;

  explicit Link(uint32_t now) : ack(now), sent(now - 1020), feedback(now - 1000) {}
  bool expired(uint32_t now) const { return now - ack > 4000; }
  uint64_t next(uint32_t now, bool haptic) {
    if (now - sent >= 1020) {
      sent = now;
      return heartbeat;
    }
    if (ready && confirmed != int(haptic) && now - feedback >= 1000) {
      feedback = now;
      return haptic ? enable : disable;
    }
    return 0;
  }
  int receive(uint64_t code, uint32_t now) {
    if (code == alive) {
      ready = true;
      ack = now;
    } else if (ready && (code == enabled || code == disabled)) {
      confirmed = code == enabled;
    } else if (ready) {
      return keys.action(code);
    }
    return -1;
  }
};
}

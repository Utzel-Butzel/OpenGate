#include "Dial.h"
#include <cassert>
#include <cstdio>

int main() {
  using namespace Dial;
  uint8_t expected[size] = {0x24,0x56,0x9e,0xf2,0x28,0xe1,0x45,0xa1,0x38,0x90,0xc4,0x99,0xa3,0x60,0xaa,0xad};
  uint8_t frame[size];
  memset(frame, 0xff, size);
  command(heartbeat, frame);
  assert(!memcmp(expected, frame, size));
  assert(decode(frame, size) == heartbeat);
  assert(!decode(frame, size-1) && !decode(frame, size+1));
  frame[9] ^= 1;
  assert(!decode(frame, size));

  Input input;
  auto event = [&](uint64_t code) {
    command(code, frame);
    frame[63] = 0xff; // Device padding varies.
    return input.action(decode(frame, size));
  };
  assert(event(alive) == -1 && event(enabled) == -1 && event(disabled) == -1);
  assert(event(0xdeadbeef) == -1);
  constexpr uint64_t down[] = {0x8e8f5e16ec67281e,0x22d73cfa751ffbc7,0x983ae16d833a42a4,0x3d2e482ac73d9006,
                                0xe6ae57c883933971,0x2e426bb625bb36dd,0xff79b4421864a3f1,0x838cc9ca145c72ed};
  constexpr uint64_t up[] = {0x028db3660224d0c7,0x96f6b51a60f4ff67,0xabc5377eda49be8b,0x446e3a0ed925a0a2,
                              0xdc24a2910177965f,0x250846c7e37615f9,0x73d198d9c446dfb2,0x85138e54a3497900};
  for (int i = 0; i < 8; ++i) {
    assert(event(down[i]) == i);
    assert(event(down[i]) == -1);
  }
  for (int i = 0; i < 100; ++i) assert(event(0x3edd5f9e876af42c) == cw);
  assert(event(0xb06be536dbe92e9d) == ccw);
  for (int i = 7; i >= 0; --i) {
    assert(event(up[i]) == -1);
    assert(event(down[i]) == i);
    assert(event(up[i]) == -1);
  }
  assert(!input.held);
  Link link(0);
  assert(link.next(0, true) == heartbeat);
  assert(link.receive(down[0], 10) == -1 && link.next(11, true) == 0);
  assert(link.receive(alive, 20) == -1 && link.ready);
  assert(link.next(21, true) == enable && link.confirmed == -1);
  assert(link.receive(enabled, 40) == -1 && link.confirmed == 1);
  assert(link.receive(down[0], 50) == 0);
  assert(link.next(1019, true) == 0 && link.next(1020, true) == heartbeat);
  assert(link.next(1021, false) == disable);
  assert(link.receive(disabled, 1050) == -1 && link.confirmed == 0);
  assert(!link.expired(4020) && link.expired(4021));
  Link reconnect(UINT32_MAX-100);
  assert(!reconnect.expired(20) && reconnect.next(20, false) == heartbeat);
  assert(reconnect.receive(alive, 40) == -1 && reconnect.receive(down[0], 50) == 0);
  puts("D100H handshake, feedback, frames, button transitions and rotation passed");
}

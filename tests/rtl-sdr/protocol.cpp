#include "protocol.h"
#include <cstring>
#include "rtl_sdr.h"
#include <array>
#include <cassert>

using namespace esphome::usbip;

int main() {
  using namespace esphome::rtl_radio;
  uint8_t bytes[12];
  hello(bytes, 6);
  const uint8_t expected[] = {'R','T','L','0',0,0,0,6,0,0,0,29};
  assert(!memcmp(bytes, expected, sizeof(bytes)));
  const uint8_t input[] = {
    1, 0x05, 0xf5, 0xe1, 0, // 100 MHz
    2, 0, 3, 0xa9, 0x80, // 240 kS/s
    3, 0, 0, 0, 1, 4, 0, 0, 0, 77, 8, 0, 0, 0, 1
  };
  for (size_t split = 0; split <= sizeof(input); ++split) {
    Settings s;
    Commands c;
    c.read(s, input, split);
    c.read(s, input + split, sizeof(input) - split);
    assert(s.hz == 100000000 && s.rate == 240000 && s.manual && s.gain == 77 && s.agc);
    const uint8_t other[] = {13,0,0,0,28, 13,0,0,0,29, 1,0,0,0,0, 2,0,30,0,0, 14,0,0,0,1};
    c.read(s, other, sizeof(other));
    assert(s.hz == 100000000 && s.rate == 240000 && s.gain == 496);
  }

  assert(rtl_sdr_device(0x0bda, 0x2838));
  assert(rtl_sdr_device(0x0bda, 0x2832));
  assert(!rtl_sdr_device(0x0bda, 0x8153));
  assert(!rtl_sdr_device(0x1234, 0x2838));

  // USB vendor OUT, bRequest 0, USB_EPA_MAXPKT, USBB write, 2-byte payload.
  const std::array<uint8_t, 10> high = {0x40, 0, 0x58, 0x21, 0x10, 1, 2, 0, 0, 2};
  auto full = high;
  rtl_sdr_full_speed(full.data(), full.size());
  assert(full[8] == 64 && full[9] == 0);
  for (size_t i = 0; i < 8; ++i) assert(full[i] == high[i]);

  for (size_t i = 0; i < high.size(); ++i) {
    auto packet = high;
    rtl_sdr_full_speed(packet.data(), i);
    assert(packet == high);
    packet[i] ^= 0x80;
    const auto original = packet;
    rtl_sdr_full_speed(packet.data(), packet.size());
    assert(packet == original);
  }
}

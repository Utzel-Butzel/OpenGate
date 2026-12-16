#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace esphome::usbip {
inline bool rtl_sdr_device(uint16_t vid, uint16_t pid) {
  return vid == 0x0bda && (pid == 0x2832 || pid == 0x2838);
}

// librtlsdr programs USB_EPA_MAXPKT for High Speed. The S3's Full-Speed
// bulk IN endpoint can only accept 64 bytes. See xtrsdr, rtlsdr_init_baseband.
inline void rtl_sdr_full_speed(uint8_t *setup, size_t size) {
  const uint8_t write_max_packet[] = {0x40, 0, 0x58, 0x21, 0x10, 0x01, 2, 0};
  if (size == 10 && std::memcmp(setup, write_max_packet, sizeof(write_max_packet)) == 0 &&
      setup[8] == 0 && setup[9] == 2) {
    setup[8] = 64;
    setup[9] = 0;
  }
}
}  // namespace esphome::usbip

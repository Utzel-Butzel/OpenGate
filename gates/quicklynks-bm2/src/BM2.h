#pragma once
#include <BleSensor.h>
#include "bm2_aes.h"

namespace BM2 {
inline bool decode(const uint8_t *data, size_t n, const char *, BleSensor::Reading &out) {
  using BleSensor::be16;
  if (n != 16) return false;
  // The protocol encrypts the full manufacturer record, including the two company bytes.
  static constexpr uint8_t key[] = {108, 101, 97, 103, 101, 110, 100, 255, 254, 49, 56, 56, 50, 52, 54, 54};
  static constexpr uint8_t iv[16]{};
  uint8_t plain[16];
  if (!bm2_aes_cbc_decrypt_16(key, iv, data, plain)) return false;
  uint16_t centivolts = be16(plain + 6);
  if (centivolts > 4095 || plain[8] > 100) return false;
  out.add("voltage_V", centivolts / 100.f, 2);
  out.add("charge_percent", plain[8]);
  return true;
}
}  // namespace BM2

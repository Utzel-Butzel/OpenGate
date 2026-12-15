#pragma once
#include <Arduino.h>
#include <SPI.h>
// Receive only, 26 MHz crystal, fixed-size 2-FSK packets with a 2D D4 sync word.
namespace Radio {
constexpr int CS = 10;
inline bool selectChip() {
  digitalWrite(CS, LOW);
  uint32_t t = micros();
  while (digitalRead(13))
    if (micros() - t > 2000) {
      digitalWrite(CS, HIGH);
      return false;
    }
  return true;
}
inline void strobe(uint8_t cmd) {
  if (selectChip()) {
    SPI.transfer(cmd);
    digitalWrite(CS, HIGH);
  }
}
inline uint8_t reg(uint8_t addr, uint8_t v = 0) {
  if (!selectChip())
    return 255;
  SPI.transfer(addr);
  uint8_t b = SPI.transfer(v);
  digitalWrite(CS, HIGH);
  return b;
}
inline bool tune(unsigned mhz) {
  pinMode(CS, OUTPUT);
  digitalWrite(CS, HIGH);
  SPI.begin(12, 13, 11, CS);
  SPI.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE0));
  delay(1);
  digitalWrite(CS, LOW);
  delayMicroseconds(10);
  digitalWrite(CS, HIGH);
  delayMicroseconds(50);
  strobe(0x30);
  delay(5);
  uint8_t version = reg(0xf1);
  if (version == 0xff || !version)
    return false;
  const uint32_t hz = mhz == 433 ? 433920000 : mhz == 915 ? 915000000 : 868300000;
  uint32_t word = (uint64_t(hz) << 16) / 26000000;
  reg(0x0d, word >> 16);
  reg(0x0e, word >> 8);
  reg(0x0f, word);
  reg(0x04, 0x2d);
  reg(0x05, 0xd4);
  reg(0x06, 14);
  reg(7, 0);
  reg(8, 0);
  reg(0x0b, 0x06); // frequency synthesizer
  reg(0x10, 0x99);
  reg(0x11, 0x5c); // 162.5 kHz bandwidth, 17.26 kbit/s
  reg(0x12, 2);
  reg(0x13, 0x22);
  reg(0x14, 0xf8);
  reg(0x15, 0x41);
  reg(0x17, 0x0c);
  reg(0x18, 0x18);
  reg(0x19, 0x16);
  reg(0x1b, 0x43);
  reg(0x1c, 0x40);
  reg(0x1d, 0x91);
  reg(0x23, 0xe9);
  reg(0x24, 0x2a);
  reg(0x25, 0);
  reg(0x26, 0x1f);
  strobe(0x34);
  return true;
}
inline bool receive(uint8_t *p) {
  uint8_t n = reg(0xfb);
  if (n & 128) {
    strobe(0x36);
    strobe(0x3a);
    strobe(0x34);
    return false;
  }
  if (n < 14 || !selectChip())
    return false;
  SPI.transfer(0xff);
  for (unsigned i = 0; i < 14; i++)
    p[i] = SPI.transfer(0);
  digitalWrite(CS, HIGH);
  return true;
}
} // namespace Radio

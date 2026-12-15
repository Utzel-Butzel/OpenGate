#pragma once
#include <Arduino.h>
#include <SPI.h>

// nRF24L01+ product specification, sections 8–9. Fixed five-byte addresses,
// dynamic payloads and Enhanced ShockBurst acknowledgements on pipes 0 and 1.
class Radio {
  static constexpr int ce = 9, cs = 10;
  uint8_t exchange(uint8_t op, const uint8_t *tx = nullptr, uint8_t *rx = nullptr, size_t n = 0) {
    SPI.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE0));
    digitalWrite(cs, LOW);
    uint8_t status = SPI.transfer(op);
    for (size_t i = 0; i < n; i++) {
      uint8_t value = SPI.transfer(tx ? tx[i] : 0xff);
      if (rx)
        rx[i] = value;
    }
    digitalWrite(cs, HIGH);
    SPI.endTransaction();
    return status;
  }
  uint8_t readByte(uint8_t op) {
    uint8_t value;
    exchange(op, nullptr, &value, 1);
    return value;
  }
  void set(uint8_t reg, uint8_t value) { exchange(0x20 | reg, &value, nullptr, 1); }

public:
  bool begin(const uint8_t *station, const uint8_t *inverter) {
    pinMode(cs, OUTPUT);
    digitalWrite(cs, HIGH);
    pinMode(ce, OUTPUT);
    digitalWrite(ce, LOW);
    SPI.begin(12, 13, 11, cs);
    delay(100);
    set(0, 0x0c); // Power down, 2-byte CRC
    set(1, 3);
    set(2, 3);
    set(3, 3);
    set(4, 0x35); // 1 ms retry interval, five retries
    set(6, 0x23); // 250 kbps, -12 dBm
    set(0x1d, 4);
    if (readByte(0x1d) != 4) {
      const uint8_t key = 0x73;
      exchange(0x50, &key, nullptr, 1);
      set(0x1d, 4);
    }
    set(0x1c, 3);
    if (readByte(0x1d) != 4 || readByte(6) != 0x23)
      return false;
    exchange(0x2a, inverter, nullptr, 5);
    exchange(0x2b, station, nullptr, 5);
    exchange(0x30, inverter, nullptr, 5);
    exchange(0xe1);
    exchange(0xe2);
    set(7, 0x70);
    set(0, 0x0e);
    delay(5);
    return true;
  }
  void listen(uint8_t channel) {
    digitalWrite(ce, LOW);
    set(5, channel);
    digitalWrite(ce, HIGH);
  }
  void query(uint8_t channel, const uint8_t *p, size_t n) {
    digitalWrite(ce, LOW);
    set(0, 0x0e);
    set(5, channel);
    set(7, 0x70);
    exchange(0xe1);
    exchange(0xa0, p, nullptr, n);
    digitalWrite(ce, HIGH);
    delayMicroseconds(20);
    digitalWrite(ce, LOW);
    uint32_t started = micros();
    while (!(exchange(0xff) & 0x30) && micros() - started < 25000)
      delayMicroseconds(60);
    set(7, 0x30);
    set(0, 0x0f);
    digitalWrite(ce, HIGH);
  }
  size_t read(uint8_t (&p)[32]) {
    if (readByte(0x17) & 1)
      return 0;
    uint8_t n = readByte(0x60);
    if (!n || n > 32) {
      exchange(0xe2);
      return 0;
    }
    exchange(0x61, nullptr, p, n);
    set(7, 0x40);
    return n;
  }
};

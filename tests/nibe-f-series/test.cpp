#include "RegisterRead.h"
#include <cassert>
#include <cstdio>

int main() {
  uart::UARTDevice bus;
  GPIOPin direction;
  NibeGw gw(&bus, &direction);
  gw.setCallback([](const uint8_t *, int) {}, [](uint16_t, uint8_t, uint8_t *) { return 0; });
  gw.setAckModbus40Address(true);
  gw.connect();
  auto feed = [&](uint8_t checksum) {
    bus.out.clear();
    bus.in = {0x5c, 0x00, 0x20, 0x68, 0x04, 0x44, 0x9c, 0x70, 0x00, checksum};
    while (bus.available()) gw.loop();
    assert(!direction.tx);
  };
  feed(0x20 ^ 0x68 ^ 4 ^ 0x44 ^ 0x9c ^ 0x70);
  assert(bus.out == std::vector<uint8_t>{0x06});
  feed(0);
  assert(bus.out == std::vector<uint8_t>{0x15});
  uint8_t read[] = {0xc0, 0x69, 2, 0x44, 0x9c, 0xc0 ^ 0x69 ^ 2 ^ 0x44 ^ 0x9c};
  assert(isRegisterRead(gw, MODBUS40, READ_TOKEN, read, sizeof read));
  for (size_t n = 0; n < sizeof read; ++n)
    assert(!isRegisterRead(gw, MODBUS40, READ_TOKEN, read, n));
  assert(!isRegisterRead(gw, MODBUS40, WRITE_TOKEN, read, sizeof read));
  read[5] ^= 1;
  assert(!isRegisterRead(gw, MODBUS40, READ_TOKEN, read, sizeof read));
  uint8_t write[] = {0xc0, 0x6b, 6, 0x44, 0x9c, 0, 0, 0, 0, 0xc0 ^ 0x6b ^ 6 ^ 0x44 ^ 0x9c};
  assert(gw.checkSlaveData(write, sizeof write) == PACKET_OK);
  assert(!isRegisterRead(gw, MODBUS40, READ_TOKEN, write, sizeof write));
  puts("NibeGW acknowledgments and read-only filter verified");
}

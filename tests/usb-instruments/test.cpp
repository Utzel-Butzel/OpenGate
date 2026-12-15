#include <UsbInstrument.h>
#include "../../gates/tfa-airco2ntrol-mini/src/AirReport.h"
#include "../../gates/usb-temper/src/TemperReport.h"
#include "../../firmware/FtdiBridge/src/Ftdi.h"
#include <cassert>
#include <cmath>
#include <cstdio>

int main() {
  using namespace Instrument;
  Measurement m;
  uint8_t co2[] = {0x50, 1, 0xf4, 0x45, 0x0d, 0, 0, 0};
  assert(AirReport::update(co2, 5, 0, m) && m.co2.number == 500);
  assert(!m.temperature.current(0));
  const uint8_t old[] = {0x90,0xe4,0x66,0x20,0x84,0x46,0xbf,0x4a};
  assert(AirReport::update(old, 8, 100, m) && m.co2.number == 500);
  co2[3] ^= 1;
  assert(!AirReport::update(co2, 8, 200, m) && m.co2.time == 100);
  const uint8_t temp[] = {0x42, 0x12, 0x90, 0xe4, 0x0d};
  assert(AirReport::update(temp, 5, 400, m));
  assert(fabs(m.temperature.number - 23.85f) < 0.001f);
  assert(m.temperature.current(15000100) && !m.co2.current(15000100));
  assert(!m.temperature.current(15000400));

  m = {};
  uint8_t gold[] = {0x80,2,0xf5,0x80,0,0,0,0};
  assert(Temper::update(false, gold, 8, 0, m) && m.temperature.number == -10.5f);
  assert(!m.humidity.current(0));
  uint8_t hum[] = {0x80,4,0x19,0x46,0x05,0xdc,0,0};
  assert(Temper::update(true, hum, 8, 5, m));
  assert(fabs(m.temperature.number - 25.0f) < 0.001f);
  assert(fabs(m.humidity.number - 49.413f) < 0.01f);
  hum[4] = 0xff;
  assert(!Temper::update(true, hum, 8, 6, m) && m.humidity.time == 5);
  for (int n = 0; n < 8; ++n) {
    assert(!Temper::update(false, gold, n, 0, m));
    assert(!AirReport::update(old, n, 0, m));
  }

  // Composite devices can expose a keyboard first. Select only interface 1.
  uint8_t hid[] = {9,4,0,0,1,3,1,1,0,7,5,0x81,3,8,0,1,
                   9,4,1,0,1,3,0,0,0,7,5,0x82,3,8,0,1};
  assert(findPort(hid, sizeof hid, 1, false).input == 0x82);
  for (size_t n = 0; n < sizeof hid; ++n) assert(!findPort(hid,n,1,false).input);
  hid[9] = 0;
  assert(!findPort(hid,sizeof hid,1,false).input);
  const uint8_t serial[] = {9,4,0,0,2,255,255,255,0,7,5,0x81,2,64,0,0,7,5,2,2,64,0,0};
  auto port = findPort(serial, sizeof serial, 0, true);
  assert(port.input == 0x81 && port.output == 2 && port.size == 64);
  assert(!findPort(serial, sizeof serial, 0, false).input);
  assert(Ftdi::payload(2) == 0 && Ftdi::payload(64) == 62 && Ftdi::payload(65) == 0);
  uint32_t expected[] = {0x4138,0x809c,0xc04e,0xc034,0x1a};
  for (size_t i = 0; i < 5; ++i) assert(Ftdi::divisor(Ftdi::rates[i]) == expected[i]);
  assert(Ftdi::divisor(0) == 0 && Ftdi::divisor(12345) == 0);
  puts("USB descriptors, sensor reports, expiry and FT232R rates passed");
}

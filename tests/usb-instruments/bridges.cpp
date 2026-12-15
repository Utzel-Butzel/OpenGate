#include <UsbInstrument.h>
#include "../../gates/adafruit-mcp2221a/src/Read.h"
#include "../../gates/akai-mpk-mini-mk3/src/Midi.h"
#include "../../gates/axidraw-v3/src/Plot.h"
#include "../../gates/celestron-nexstar-130slt/src/Position.h"
#include "../../gates/cyberpower-cp1500pfclcd/src/Power.h"
#include "../../gates/davis-vantage-vue/src/LoopPacket.h"
#include "../../gates/enttec-dmx-usb-pro/src/Dmx.h"
#include "../../gates/fnirsi-fnb58/src/Meter.h"
#include "../../gates/logitech-extreme-3d-pro/src/Flight.h"
#include "../../gates/nikon-d5100/src/Ptp.h"
#include "../../gates/uni-t-ut61e/src/Meter.h"
#include <cassert>
#include <initializer_list>
#include <cstdio>

void interfaces() {
  using namespace Instrument;
  const uint8_t device[] = {
      9, 4, 0, 0, 1, 3,  0, 0,    0, 9, 0x21, 0x11, 1,  0,  1,    0x22, 3,  1, 7, 5,  0x81, 3, 8, 0,  1, 9,
      4, 1, 0, 2, 1, 3,  0, 0,    7, 5, 0x82, 2,    64, 0,  0,    7,    5,  3, 2, 64, 0,    0, 9, 4,  2, 0,
      3, 6, 1, 1, 0, 7,  5, 0x84, 3, 8, 0,    0,    7,  5,  0x85, 2,    64, 0, 0, 7,  5,    6, 2, 64, 0, 0,
      9, 4, 3, 0, 2, 10, 0, 0,    0, 7, 5,    0x87, 2,  64, 0,    0,    7,  5, 8, 2,  64,   0, 0,
  };
  auto hid = selectPort(device, sizeof device, Kind::Hid);
  assert(hid.input == 0x81 && hid.reportBytes == 259 && !hid.output);
  auto midi = selectPort(device, sizeof device, Kind::Midi);
  assert(midi.number == 1 && midi.input == 0x82 && midi.output == 3);
  auto ptp = selectPort(device, sizeof device, Kind::Ptp);
  assert(ptp.number == 2 && ptp.input == 0x85 && ptp.output == 6);
  assert(selectPort(device, sizeof device, Kind::Cdc).input == 0x87);
  assert(!selectPort(device, sizeof device, Kind::Serial).input);
  for (size_t n = 0; n < sizeof device; n++)
    assert(!selectPort(device, n, Kind::Cdc).output);
  const uint8_t broken[] = {9, 4, 0, 0, 1, 3, 0, 0, 0, 0, 5};
  assert(!selectPort(broken, sizeof broken, Kind::Hid).input);
}
void controllers() {
  uint8_t out[7] = {};
  const uint8_t note[] = {9, 0x92, 64, 127}, program[] = {12, 0xc0, 40, 0}, invalid[] = {9, 0xb0, 0, 0};
  assert(Midi::encode(note, 129, out) == 5 && out[0] == 0x81 && out[1] == 0x81 && out[2] == 0x92 &&
         out[4] == 127);
  assert(Midi::encode(program, 8192, out) == 4 && out[0] == 128 && out[1] == 128 && out[3] == 40);
  assert(Midi::encode(invalid, 0, out) == 0);
  uint8_t stick[] = {0, 2, 0x88, 127, 0x81, 55, 0xfa};
  assert(!Flight::pack(stick, 6, out));
  assert(Flight::pack(stick, 7, out));
  uint8_t expected[] = {128, 128, 127, 55, 129, 10, 8};
  assert(!memcmp(out, expected, 7));
}
void meters() {
  uint8_t packet[64] = {0xaa, 0x81};
  assert(Fnb::checksum(packet) == 0x8e);
  packet[1] = 0x82;
  assert(Fnb::checksum(packet) == 0x96);
  packet[1] = 0x83;
  assert(Fnb::checksum(packet) == 0x9e);
  packet[1] = 4;
  for (int i = 2; i < 62; i += 15) {
    packet[i] = 0x20;
    packet[i + 1] = 0xa1;
    packet[i + 2] = 7; // 500000
    packet[i + 4] = 0xa0;
    packet[i + 5] = 0x86;
    packet[i + 6] = 1;
  }
  packet[63] = Fnb::checksum(packet);
  float v, a;
  assert(Fnb::sample(packet, 64, v, a) && v == 5 && a == 1);
  packet[3] ^= 1;
  assert(!Fnb::sample(packet, 64, v, a));
  assert(!Fnb::sample(packet, 63, v, a));
  Uni::Frame f;
  uint8_t volts[] = {'0', '1', '2', '3', '4', '5', 0x3b, 4, 0, 0, 8, 0, 13, 10};
  f.push(0x7f);
  for (int i = 0; i < 14; i++)
    assert(f.push(volts[i] | 128) == (i == 13));
  assert(!strcmp(f.unit, "V") && fabs(f.value + 1.2345) < 0.00001);
  volts[4] = 'X';
  for (auto b : volts)
    assert(!f.push(b));
  uint8_t temp[] = {0x40, 0, 0x55, 2, 0xfe, 0x80};
  assert(I2c::complete(temp, sizeof temp, 2) && I2c::tmp102(temp + 4) == -1.5);
  assert(!I2c::complete(temp, 5, 2));
  temp[2] = 0x25;
  assert(!I2c::complete(temp, sizeof temp, 2));
}
void weather() {
  Davis::Packet p{};
  uint8_t b[99] = {'L', 'O', 'O'};
  b[95] = 10;
  b[96] = 13;
  uint16_t crc = 0;
  for (int i = 0; i < 97; i++)
    crc = Davis::crc(crc, b[i]);
  b[97] = crc >> 8;
  b[98] = crc;
  for (uint8_t v : {6, 10, 13, 76})
    assert(!p.push(v));
  for (int i = 0; i < 99; i++)
    assert(p.push(b[i]) == (i == 98));
  b[12] ^= 1;
  for (uint8_t v : b)
    assert(!p.push(v));
}
void ups() {
  Power::Layout layout;
  const uint8_t desc[] = {5,    0x85, 0x85, 0x20, 0x75, 8, 0x95, 1,    9,    0x66, 0xb1, 2,
                          0x85, 0x80, 0x75, 1,    0x95, 2, 9,    0xd0, 9,    0x45, 0x81, 2,
                          5,    0x84, 0x95, 1,    0x75, 8, 9,    0x35, 0x81, 2};
  assert(layout.parse(desc, sizeof desc));
  uint8_t charge[] = {0x20, 85}, ac[] = {0x80, 1 | (25 << 2), 0};
  assert(!layout.decode(charge, 1, 1) && !layout.decode(charge, 2, 0));
  assert(layout.decode(charge, 2, 1) && layout.data[Power::Charge] == 85);
  assert(layout.decode(ac, 3, 0) && layout.data[Power::AC] == 1 && layout.data[Power::Load] == 25);
  assert(layout.data[Power::Discharging] == 0 && layout.data[Power::Runtime] == -1);
  Power::Layout invalid;
  const uint8_t bad[] = {0x75, 32, 0x96, 255, 255, 0x81, 2};
  assert(!invalid.parse(bad, sizeof bad));
}
void outputs() {
  Lighting::Frame d;
  uint8_t p[530] = {'A', 'r', 't', '-', 'N', 'e', 't', 0, 0, 0x50, 0, 14, 0, 0, 0, 0, 2, 0, 10};
  p[529] = 123;
  assert(d.load(p, 530) && d.out[5] == 10 && d.out[516] == 123 && d.out[517] == 0xe7);
  p[16] = 0;
  p[17] = 2;
  assert(d.load(p, 20) && !d.out[516]);
  p[14] = 1;
  assert(!d.load(p, 20));
  Plot::Point pts[2];
  unsigned n;
  assert(Plot::parse("M0,0;L800,12;", pts, n, 2) && n == 2 && pts[1].draw && pts[1].x == 800);
  for (auto s : {"L0,0;L1,1;", "M0,0;L801,0;", "M0,0;L1,-1;", "M0,0;L0,0;M1,1;", "M0,0;L0,0;SM,1;"})
    assert(!Plot::parse(s, pts, n, 2));
  uint8_t cmd[20] = {};
  assert(Nikon::command(cmd, 0) == 16 && cmd[6] == 2 && cmd[7] == 16 && cmd[12] == 1);
  assert(Nikon::command(cmd, 42) == 20 && cmd[6] == 7 && cmd[7] == 0x92 && cmd[12] == 255 && !cmd[16]);
  uint8_t response[12] = {12, 0, 0, 0, 3, 0, 1, 0x20, 42};
  assert(!Nikon::response(response, 11, 42) && !Nikon::response(response, 12, 41));
  assert(Nikon::response(response, 12, 42) == 0x2001);
  double ra, dec;
  assert(NexStar::decode("80000000,E0000000#", ra, dec) && ra == 12 && dec == -45);
  assert(!NexStar::decode("80000000,80000000#", ra, dec));
  assert(!NexStar::decode("80000000,E000000Z#", ra, dec));
}
int main() {
  interfaces();
  controllers();
  meters();
  weather();
  ups();
  outputs();
  puts("USB profile packet and boundary tests passed");
}

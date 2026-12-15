#include "../../gates/ecowitt-wh51/src/Soil.h"
#include "../../gates/game-boy-camera/src/Printer.h"
#include "../../gates/ikea-obegransad/src/Panel.h"
#include "../../gates/shelly-blu-button1/src/Button.h"
#include "../../gates/xiaomi-kettle-pro/src/Temperature.h"
#include <cassert>
#include <vector>

static uint8_t exchange(Printer &printer, uint8_t command, const std::vector<uint8_t> &data,
                        uint8_t compression = 0, bool corrupt = false) {
  const auto lo = uint8_t(data.size()), hi = uint8_t(data.size() >> 8);
  uint16_t checksum = command + compression + lo + hi;
  printer.exchange(0x88);
  printer.exchange(0x33);
  for (auto b : {command, compression, lo, hi})
    printer.exchange(b);
  for (auto b : data) {
    checksum += b;
    printer.exchange(b);
  }
  if (corrupt)
    checksum ^= 1;
  printer.exchange(checksum);
  assert(printer.exchange(checksum >> 8) == 0x81);
  auto status = printer.exchange(0);
  printer.exchange(0);
  return status;
}
static void printTest() {
  Printer p;
  std::vector<uint8_t> row(320);
  row[0] = 0x80;
  row[1] = 0x40;
  row[318] = row[319] = 1;
  assert(exchange(p, 1, {}) == 0);
  assert(exchange(p, 4, row, 0, true) == 1);
  assert(!p.used);
  assert(exchange(p, 4, row) == 8);
  assert(exchange(p, 4, {}) == 8);
  assert(exchange(p, 2, {1, 0, 0xe4, 0x40}) == 6);
  assert(p.available == 320);
  assert(p.pixel(0, 0) == 1 && p.pixel(1, 0) == 2 && p.pixel(159, 7) == 3 && p.pixel(2, 0) == 0);
  p.available = 0;
  for (unsigned i = 0; i < 3; i++)
    exchange(p, 15, {});
  assert(p.status == 0);
  assert(exchange(p, 1, {}) == 0);
  assert(exchange(p, 4, {0xff, 0xff, 0xff, 0xff, 0xbc, 0xff}, 1) == 8);
  assert(p.used == 320);
  assert(exchange(p, 2, {1, 0, 0xe4, 0x40}) == 6 && p.pixel(159, 7) == 3);
  p.available = 0;
  exchange(p, 1, {});
  assert(exchange(p, 4, {0xfe}, 1) == 16);
  assert(!p.available && !p.used);
  exchange(p, 1, {});
  for (unsigned i = 0; i < 24; i++)
    assert(exchange(p, 4, row) == 8);
  assert(exchange(p, 4, row) == 16 && !p.available);
}
int main() {
  uint8_t packet[] = {0x44, 0, 0xff, 1, 98, 0x3a, 2};
  Click click{};
  assert(buttonPacket(packet, sizeof packet, click) && click.id == 255 && click.kind == 2);
  assert(!buttonPacket(packet, sizeof packet - 1, click));
  packet[6] = 0;
  assert(!buttonPacket(packet, sizeof packet, click));
  packet[0] |= 1;
  packet[6] = 1;
  assert(!buttonPacket(packet, sizeof packet, click));
  // Recorded WH51 packet from the Fine Offset protocol documentation.
  uint8_t soil[] = {0x51, 0, 0x6b, 0x58, 0x6e, 0x7f, 0x24, 0xf8, 0xd2, 0xff, 0xff, 0xff, 0x3c, 0x28};
  assert(validSoil(soil));
  soil[6]++;
  soil[13]++;
  assert(!validSoil(soil)); // correct sum but broken CRC
  soil[6]--;
  assert(!validSoil(soil)); // correct CRC but broken sum
  uint8_t sample[] = {14, 0x20, 0xb2, 0, 3, 1, 3, 6, 0, 0, 0, 1, 0x10, 85};
  assert(kettleReading(sample, sizeof sample) == 85);
  assert(kettleReading(sample, sizeof sample - 1) == -1);
  sample[7] = 3;
  assert(kettleReading(sample, sizeof sample) == -1);
  uint8_t single[] = {12, 0x20, 0xb2, 0, 4, 1, 3, 6, 0, 1, 0x10, 74};
  assert(kettleReading(single, sizeof single) == 74);
  single[9] = 255;
  assert(kettleReading(single, sizeof single) == -1);
  bool used[256] = {};
  for (int x = 0; x < 16; x++)
    for (int y = 0; y < 16; y++) {
      int k = wireIndex(x, y);
      assert(k >= 0 && k < 256 && !used[k]);
      used[k] = true;
    }
  assert(wireIndex(0, 7) == 254 && wireIndex(1, 7) == 14 && wireIndex(14, 15) == 240 &&
         wireIndex(15, 15) == 0);
  printTest();
}

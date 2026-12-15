#include "../../gates/bosch-ebike-smart-system/src/LiveData.h"
#include "../../gates/govee-h5054/src/Leak.h"
#include "../../gates/jk-b2a24s20p/src/Cells.h"
#include "../../gates/midea-maw12v1qwt/src/Midea.h"
#include "../../gates/shelly-blu-door-window/src/WindowPacket.h"
#include <cassert>
#include <cstring>

static void bikeReports() {
  Bike b;
  const uint8_t soc[] = {80, 83};
  const uint8_t distance[] = {0x08, 0x22, 0x60, 0xe8, 0x07};
  assert(decodeBike(soc, sizeof soc, b) && b.battery == 83 && !b.odometer);
  assert(decodeBike(distance, sizeof distance, b) && b.metres == 1000 && b.battery == 83 && b.odometer);
  const uint8_t partial[] = {80, 55, 96, 0x80};
  assert(!decodeBike(partial, sizeof partial, b) && b.battery == 83 && b.metres == 1000);
  const uint8_t overflow[] = {80, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 2};
  assert(!decodeBike(overflow, sizeof overflow, b));
  const uint8_t unknown[] = {0x9a, 0x02, 0x02, 0xff, 0xcc, 0x50, 0x00};
  assert(decodeBike(unknown, sizeof unknown, b) && b.battery == 0 && b.metres == 1000);
}
static void windowEvents() {
  Reading r;
  uint8_t packet[] = {0x40, 0, 31, 1, 80, 5, 0, 1, 2, 45, 1, 63, 0x9c, 0xff};
  assert(parseWindow(packet, sizeof packet, r) && r.open == 1 && r.rotation == -100 && r.id == 31 &&
         r.battery == 80);
  assert(!parseWindow(packet, sizeof packet - 1, r));
  packet[0] = 0x41;
  assert(!parseWindow(packet, sizeof packet, r));
  uint8_t angle[] = {0x44, 0, 32, 63, 100, 0};
  Reading second;
  assert(parseWindow(angle, sizeof angle, second) && second.open == -1 && second.rotation == 100);
}
static void waterReports() {
  Alarm a;
  assert(parseLeak(0x6f3afafaf8afULL, a) && a.id == 0x6f3a && !strcmp(a.name, "button"));
  assert(!parseLeak(0x6f3afafaf8adULL, a));
  assert(parseLeak(0x2303fc4dfcb7ULL, a) && a.battery == 77);
  assert(parseLeak(0x6f3afbfbf8afULL, a) && !strcmp(a.name, "leak"));
  assert(!parseLeak(0, a));
}
static void bms() {
  uint8_t p[300] = {0x55, 0xaa, 0xeb, 0x90, 2, 1, 0xff, 0x0c, 1, 0x0d, 0, 0x0d};
  for (unsigned i = 0; i < 299; i++)
    p[299] += p[i];
  Cells c;
  for (size_t n = 0; n < 300; n++)
    assert(!decodeCells(p, n, c));
  assert(decodeCells(p, sizeof p, c) && c.count == 3 && c.minIndex == 1 && c.maxIndex == 2 &&
         c.max - c.min == 2);
  p[96] ^= 1;
  assert(!decodeCells(p, sizeof p, c));
}
static void airConditioner() {
  const auto *check = reinterpret_cast<const uint8_t *>("123456789");
  assert(mideaCrc(check, 9) == 0xa1); // CRC-8/MAXIM check value
  uint8_t p[36];
  size_t n = encodeAC(p, 0, 55);
  assert(n == 34 && p[9] == 3 && p[10] == 0x41 && p[31] == 55 && !checksum(p + 1, n - 1));
  n = encodeAC(p, 1, 13, 2, 24);
  assert(n == 36 && p[9] == 2 && p[10] == 0x40 && p[12] == 0x48 && p[28] == 12 && !checksum(p + 1, n - 1));
  assert(!validAC(p, n));
  p[10] = 0xc0;
  p[n - 2] = mideaCrc(p + 10, n - 12);
  p[n - 1] = checksum(p + 1, n - 2);
  assert(validAC(p, n));
  for (size_t i = 0; i < n; ++i)
    assert(!validAC(p, i));
  p[11] ^= 1;
  p[n - 1] = checksum(p + 1, n - 2);
  assert(!validAC(p, n)); // Outer sum is correct, inner CRC is stale.
}
int main() {
  bikeReports();
  windowEvents();
  waterReports();
  bms();
  airConditioner();
}

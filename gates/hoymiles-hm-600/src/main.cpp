#include <Bridge.h>
#include <Frames.h>
#include <SPI.h>
#include "Radio.h"
using namespace Bridge;

Radio radio;
constexpr uint8_t channels[] = {3, 23, 40, 61, 75};
uint8_t inverter[5] = {1}, station[5] = {1, 0x80, 0x12, 0x23, 0x04};
uint8_t part[6][21], lengths[6], last;
unsigned tx, rx;
bool available;
uint32_t nextQuery, nextChannel;

uint8_t parity(const uint8_t *p, size_t n) {
  uint8_t v = 0;
  while (n--)
    v ^= *p++;
  return v;
}
void request() {
  memset(lengths, 0, sizeof lengths);
  last = 0;
  uint8_t p[27] = {0x15};
  memcpy(p + 1, inverter + 1, 4);
  memcpy(p + 5, station + 1, 4);
  p[9] = 0x80;
  p[10] = 0x0b;
  uint32_t now = time(nullptr);
  for (unsigned i = 0; i < 4; i++)
    p[12 + i] = now >> (24 - i * 8);
  uint16_t crc = modbusCrc(p + 10, 14);
  p[24] = crc >> 8;
  p[25] = crc;
  p[26] = parity(p, 26);
  radio.query(channels[tx++ % 5], p, sizeof p);
  nextQuery = millis() + 10000;
}
void received(const uint8_t *p, size_t n) {
  if (n < 12 || n > 32 || p[0] != 0x95 || parity(p, n) || memcmp(p + 1, inverter + 1, 4) ||
      memcmp(p + 5, station + 1, 4))
    return;
  unsigned index = p[9] & 127;
  if (!index || index > 6)
    return;
  if (p[9] & 128)
    last = index;
  memcpy(part[index - 1], p + 10, n - 11);
  lengths[index - 1] = n - 11;
  if (!last)
    return;
  uint8_t data[126];
  size_t used = 0;
  for (unsigned i = 0; i < last; i++) {
    if (!lengths[i])
      return;
    memcpy(data + used, part[i], lengths[i]);
    used += lengths[i];
  }
  if (used < 34 || modbusCrc(data, used - 2) != be(data + used - 2))
    return;
  report(R"({"pv1_W":%.1f,"pv2_W":%.1f,"ac_W":%.1f,"today_Wh":%u})", be(data + 6) * .1, be(data + 12) * .1,
         be(data + 30) * .1, be(data + 22) + be(data + 24));
  last = 0;
}
void setup() {
  begin("", "1141XXXXXXXX");
  if (!target.startsWith("1141")) {
    state = "set HM-600 serial";
    return;
  }
  for (int i = 0; i < 4; i++)
    inverter[i + 1] = strtoul(target.substring(4 + i * 2, 6 + i * 2).c_str(), nullptr, 16);
  if (!radio.begin(station, inverter)) {
    state = "radio unavailable";
    return;
  }
  configTime(0, 0, "pool.ntp.org");
  available = true;
}
void loop() {
  poll();
  if (!available)
    return;
  if (time(nullptr) < 1700000000) {
    state = "waiting for NTP";
    return;
  }
  if (due(nextQuery))
    request();
  uint8_t p[32];
  size_t n = radio.read(p);
  if (n)
    received(p, n);
  if (due(nextChannel)) {
    radio.listen(channels[rx++ % 5]);
    nextChannel = millis() + 5;
  }
  state = sequence && millis() - updated < 60000 ? "receiving" : "waiting";
}

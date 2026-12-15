#include "Cells.h"
#include <Peripheral.h>
#include <Trend.h>
using namespace Peripheral;
Characteristic *linkBms;
uint8_t frame[300];
unsigned used;
uint32_t nextQuery;
bool joinBms() {
  linkBms = find("0000ffe0-0000-1000-8000-00805f9b34fb", "0000ffe1-0000-1000-8000-00805f9b34fb");
  used = 0;
  nextQuery = millis();
  if (!linkBms || !linkBms->canNotify())
    return false;
  // Split a negotiated ATT notification into queue-sized fragments.
  linkBms->registerForNotify([](Characteristic *source, uint8_t *p, size_t n, bool) {
    while (n) {
      Event e{};
      e.source = source;
      e.size = std::min(n, sizeof e.bytes);
      memcpy(e.bytes, p, e.size);
      if (!xQueueSend(received, &e, 0))
        return;
      p += e.size;
      n -= e.size;
    }
  });
  uint8_t p[20] = {0xaa, 0x55, 0x90, 0xeb, 0x97};
  for (int i = 0; i < 19; i++)
    p[19] += p[i];
  nextQuery = millis() + 1500;
  return send(linkBms, p, sizeof p);
}
void part(Characteristic *, const uint8_t *p, size_t n) {
  const uint8_t prefix[] = {0x55, 0xaa, 0xeb, 0x90};
  if (n >= 4 && !memcmp(p, prefix, 4))
    used = 0;
  for (unsigned i = 0; i < n; i++) {
    if (used < 4 && p[i] != prefix[used]) {
      used = p[i] == prefix[0] ? 1 : 0;
      continue;
    }
    frame[used++] = p[i];
    if (used < 300)
      continue;
    used = 0;
    Cells c;
    if (!decodeCells(frame, sizeof frame, c))
      continue;
    report(R"({"cells":%d,"min_mV":%d,"max_mV":%d,"spread_mV":%d,"lowest":%d,"highest":%d})", c.count, c.min,
           c.max, c.max - c.min, c.minIndex, c.maxIndex);
    Trend::record(c.max - c.min, 30000);
    nextQuery = millis() + 10000;
  }
}
void setup() {
  String html = String("<h2>Cell voltage spread · mV</h2>") + Trend::plot;
  start(html.c_str());
  Trend::route();
}
void loop() {
  if (service(joinBms, part) && due(nextQuery)) {
    uint8_t frameRequest[20] = {0xaa, 0x55, 0x90, 0xeb, 0x96};
    for (int i = 0; i < 19; i++)
      frameRequest[19] += frameRequest[i];
    send(linkBms, frameRequest, sizeof frameRequest);
    nextQuery = millis() + 10000;
  }
}

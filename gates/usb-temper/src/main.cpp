#include <SensorPage.h>
#include "TemperReport.h"

namespace {
bool humid;
int64_t nextRequest;
bool acceptDevice(uint16_t vid, uint16_t pid) {
  humid = pid == 0x7402;
  return vid == 0x0c45 && (pid == 0x7401 || humid);
}
void connected() {
  nextRequest = 0;
  SensorPage::reset("Waiting for measurements", humid ? "PCsensor TEMPerHUM" : "PCsensor TEMPer");
}
void input(const uint8_t *data, size_t size) {
  if (Temper::update(humid, data, size, esp_timer_get_time(), SensorPage::pending)) SensorPage::publish();
}
void tick() {
  const int64_t now = esp_timer_get_time();
  if (Instrument::writing()) return;
  if (now >= nextRequest) {
    // Use the measurement interface, leaving the keyboard interface unclaimed.
    static constexpr uint8_t query[] = {1, 0x80, 0x33, 1, 0, 0, 0, 0};
    Instrument::control(0x21, 9, 0x0200, 1, query, sizeof(query));
    nextRequest = now + 3000000;
  } else if (!Instrument::reading()) Instrument::read();
}
}
void setup() { SensorPage::begin({1, false, acceptDevice, connected, input, tick, SensorPage::offline}); }
void loop() { SensorPage::poll(); }

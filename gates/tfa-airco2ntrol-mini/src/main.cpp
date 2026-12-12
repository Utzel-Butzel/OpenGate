#include <SensorPage.h>
#include "AirReport.h"

namespace {
bool acceptDevice(uint16_t vid, uint16_t pid) { return vid == 0x04d9 && pid == 0xa052; }
void connected() {
  SensorPage::reset("Waiting for measurements", "AIRCO2NTROL MINI");
  Instrument::control(0x21, 9, 0x0300, 0, AirReport::feature, sizeof(AirReport::feature));
}
void input(const uint8_t *p, size_t n) {
  if (AirReport::update(p, n, esp_timer_get_time(), SensorPage::pending)) SensorPage::publish();
}
void tick() {
  if (!Instrument::writing() && !Instrument::reading()) Instrument::read();
}
}
void setup() { SensorPage::begin({0, false, acceptDevice, connected, input, tick, SensorPage::offline}); }
void loop() { SensorPage::poll(); }

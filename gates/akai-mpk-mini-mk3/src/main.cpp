#include <RadioOutput.h>
#include "Midi.h"
using namespace UsbGate;
namespace Radio = RadioOutput;
void send(const uint8_t *p) {
  uint8_t packet[5];
  unsigned n = Midi::encode(p, millis(), packet);
  if (!n)
    return;
  Radio::transmit(packet, n);
  Serial1.write(packet + 2, n - 2);
}
void input(const uint8_t *p, size_t n) {
  for (; n >= 4; n -= 4, p += 4) {
    if ((p[0] & 15) < 8 || (p[0] & 15) > 14)
      continue;
    send(p);
    report(R"({"status":%d,"data1":%d,"data2":%d,"clients":%d})", p[1], p[2], p[3],
           Radio::server->getConnectedCount());
  }
}
void panic() {
  for (uint8_t channel = 0; channel < 16; channel++) {
    uint8_t stop[] = {11, uint8_t(0xb0 | channel), 123, 0};
    send(stop);
  }
}
void setup() {
  begin(R"HTML(<p>Connect to OpenGate MIDI in your BLE MIDI app.</p>
<button onclick="post('/panic')">All notes off</button>)HTML");
  web.on("/panic", HTTP_POST, [] {
    if (allowed()) {
      panic();
      reply(200, "Sent");
    }
  });
  Serial1.begin(31250, SERIAL_8N1, 4, 5);
  Radio::init("OpenGate MIDI");
  BLEUUID uuid("03b80e5a-ede8-4b33-a751-6ce34ec4c700");
  auto *service = Radio::server->createService(uuid);
  Radio::output =
      service->createCharacteristic("7772e5db-3868-4112-a1a9-f2669d106bf3",
                                    BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY |
                                        BLECharacteristic::PROPERTY_WRITE_NR);
  Radio::output->addDescriptor(new BLE2902());
  service->start();
  Radio::advertise(uuid, 0);
  start(0x09e8, 0x0049, Kind::Midi, input, nullptr, nullptr, panic);
}
void loop() {
  Radio::pump();
}

#include <RadioOutput.h>
#include <BLEHIDDevice.h>
#include "Flight.h"
using namespace UsbGate;
namespace Radio = RadioOutput;
uint8_t descriptor[] = {0x05, 1,    0x09, 5,    0xa1, 1,    0x85, 1,    0x09, 0x30, 0x09, 0x31, 0x09,
                        0x35, 0x09, 0x36, 0x15, 0,    0x26, 255,  0,    0x75, 8,    0x95, 4,    0x81,
                        2,    0x05, 9,    0x19, 1,    0x29, 12,   0x25, 1,    0x75, 1,    0x95, 12,
                        0x81, 2,    0x75, 4,    0x95, 1,    0x81, 3,    0x05, 1,    0x09, 0x39, 0x25,
                        7,    0x35, 0,    0x46, 59,   1,    0x65, 20,   0x75, 8,    0x81, 0x42, 0xc0};
void neutral() {
  uint8_t out[] = {128, 128, 128, 128, 0, 0, 8};
  Radio::transmit(out, 7);
}
void input(const uint8_t *p, size_t n) {
  uint8_t out[7];
  if (!Flight::pack(p, n, out))
    return;
  Radio::transmit(out, 7);
  report(R"({"x":%d,"y":%d,"twist":%d,"slider":%d,"buttons":%d,"hat":%d})", out[0], out[1], out[2], out[3],
         le(out + 4), out[6]);
}
void setup() {
  begin("<p>Pair OpenGate Stick as a Bluetooth gamepad.</p>");
  Radio::init("OpenGate Stick");
  static BLEHIDDevice device(Radio::server);
  Radio::output = device.inputReport(1);
  device.manufacturer("OpenGate");
  device.hidInfo(0, 1);
  device.reportMap(descriptor, sizeof descriptor);
  device.startServices();
  device.setBatteryLevel(100);
  Radio::advertise(device.hidService()->getUUID(), HID_GAMEPAD);
  start(0x046d, 0xc215, Kind::Hid, input, nullptr, neutral, neutral);
}
void loop() {
  Radio::pump();
}

#include "WindowPacket.h"
#include <BLEDevice.h>
#include <DeviceOptions.h>
using namespace Bridge;
QueueHandle_t incoming;
int threshold;
class Scanner : public BLEAdvertisedDeviceCallbacks {
  int prior = -1;
  void onResult(BLEAdvertisedDevice d) override {
    if (!target.equalsIgnoreCase(d.getAddress().toString().c_str()))
      return;
    for (int i = 0; i < d.getServiceDataCount() && i < d.getServiceDataUUIDCount(); i++) {
      if (!d.getServiceDataUUID(i).equals(BLEUUID(uint16_t(0xfcd2))))
        continue;
      auto raw = d.getServiceData(i);
      Reading r;
      if (parseWindow((const uint8_t *)raw.data(), raw.size(), r) && prior != r.id &&
          xQueueSend(incoming, &r, 0))
        prior = r.id;
    }
  }
} scanner;
void setup() {
  begin(
      R"HTML(<h1 id=windowState></h1><label>Tilt threshold ° <input id=degrees type=number min=1 max=90 value=5></label>
 <button onclick="post('/angle',new URLSearchParams({degrees:$('degrees').value}))">Set</button>
 <script>window.render=s=>$('windowState').textContent=s.last.position||s.state</script>)HTML",
      "AA:BB:CC:DD:EE:FF");
  threshold = prefs.getInt("sbdw_angle", 5);
  web.on("/angle", HTTP_POST, [] {
    if (!allowed())
      return;
    int v;
    if (!Options::number("degrees", 1, 90, v))
      return reply(400, "Expected 1 to 90");
    threshold = v;
    prefs.putInt("sbdw_angle", v);
    reply(200, "Saved for next event");
  });
  if (!target.length()) {
    state = "set address";
    return;
  }
  incoming = xQueueCreate(12, sizeof(Reading));
  if (!incoming)
    return;
  BLEDevice::init("Window");
  auto scan = BLEDevice::getScan();
  scan->setAdvertisedDeviceCallbacks(&scanner, true, true);
  scan->setActiveScan(false);
  scan->setInterval(160);
  scan->setWindow(145);
  state = scan->start(0, nullptr, false) ? "listening" : "scan failed";
}
void loop() {
  poll();
  static Reading sample;
  Reading r;
  if (!incoming || !xQueueReceive(incoming, &r, 0))
    return;
  if (r.open >= 0) {
    sample.open = r.open;
    sample.rotation = 0;
  }
  if (r.rotation != -32768 && sample.open == 1)
    sample.rotation = r.rotation;
  if (r.battery >= 0)
    sample.battery = r.battery;
  if (sample.open < 0)
    return;
  const char *position = !sample.open ? "closed" : abs(sample.rotation) >= threshold * 10 ? "tilted" : "open";
  report(R"({"position":"%s","angle":%.1f,"threshold":%d,"battery":%d,"packet":%d})", position,
         sample.rotation / 10., threshold, sample.battery, r.id);
}

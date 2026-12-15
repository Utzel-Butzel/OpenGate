#include <BLESecurity.h>
#include <Peripheral.h>
using namespace Peripheral;
Characteristic *button;
uint32_t changed, again;
bool level = true, stable = true;
bool camera() {
  const char *svc = "8000ff00-ff00-ffff-ffff-ffffffffffff";
  button = find(svc, "0000ff01-0000-1000-8000-00805f9b34fb");
  return button && subscribe(find(svc, "0000ff02-0000-1000-8000-00805f9b34fb"));
}
bool snap() {
  if (!online() || !due(again))
    return false;
  again = millis() + 800;
  if (!send(button, {1, 7}))
    return false;
  delay(160);
  bool ok = send(button, {1, 9});
  delay(120);
  bool released = send(button, {1, 8});
  bool up = send(button, {1, 6});
  if (!ok || !released || !up)
    return false;
  report(R"({"triggers":%u})", sequence + 1);
  return true;
}
void setup() {
  pinMode(4, INPUT_PULLUP);
  start(R"HTML(<button onclick="post('/shutter')">Take a photo</button>)HTML");
  static BLESecurity security;
  security.setAuthenticationMode(ESP_LE_AUTH_BOND);
  security.setCapability(ESP_IO_CAP_NONE);
  BLEDevice::setEncryptionLevel(ESP_BLE_SEC_ENCRYPT);
  web.on("/shutter", HTTP_POST, [] {
    if (!allowed())
      return;
    if (!snap())
      return reply(503, "Busy or offline");
    reply(202, "Shutter sent");
  });
}
void loop() {
  service(camera);
  bool current = digitalRead(4);
  if (level != current) {
    level = current;
    changed = millis();
  }
  if (stable != level && millis() - changed > 35) {
    stable = level;
    if (!level)
      snap();
  }
}

#include "Button.h"
#include <BLEDevice.h>
#include <Bridge.h>
#include <HTTPClient.h>
using namespace Bridge;
QueueHandle_t clicks;
String hooks[2];
int lastId = -1;
bool localHook(const String &url) {
  if (!url.length())
    return true;
  if (!url.startsWith("http://") || url.length() > 190)
    return false;
  for (unsigned i = 7; i < url.length(); i++) {
    char c = url[i];
    if (!isalnum((unsigned char)c) && !strchr(".-_:~/?=&%", c))
      return false;
  }
  int slash = url.indexOf('/', 7), colon = url.indexOf(':', 7);
  if (slash < 8)
    return false;
  if (colon < 0 || colon > slash)
    colon = slash;
  if (colon != slash) {
    String port = url.substring(colon + 1, slash);
    long number = port.toInt();
    if (number < 1 || number > 65535 || String(number) != port)
      return false;
  }
  IPAddress ip;
  String host = url.substring(7, colon);
  if (!ip.fromString(host) || ip.toString() != host)
    return false;
  return ip[0] == 10 || (ip[0] == 192 && ip[1] == 168) || (ip[0] == 172 && ip[1] >= 16 && ip[1] < 32);
}
class Receiver : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice d) override {
    if (!target.equalsIgnoreCase(d.getAddress().toString().c_str()))
      return;
    for (int i = 0; i < d.getServiceDataCount() && i < d.getServiceDataUUIDCount(); i++) {
      if (!d.getServiceDataUUID(i).equals(BLEUUID(uint16_t(0xfcd2))))
        continue;
      auto raw = d.getServiceData(i);
      Click c{};
      if (buttonPacket((const uint8_t *)raw.data(), raw.size(), c) && lastId != c.id &&
          xQueueSend(clicks, &c, 0))
        lastId = c.id;
    }
  }
} receiver;
void setup() {
  begin(R"HTML(<form onsubmit="event.preventDefault();post('/hooks',new URLSearchParams(new FormData(this)))">
 <p>Private HTTP receivers · hold BOOT to save</p>
 <label>Single <input id=one name=single placeholder="http://192.168.1.40/single"></label>
 <label>Double <input id=two name=double></label>
 <button>Save webhooks</button></form>
 <script>fetch('/hooks').then(r=>r.json()).then(h=>{$('one').value=h.single;$('two').value=h.double})</script>)HTML",
        "AA:BB:CC:DD:EE:FF");
  hooks[0] = prefs.getString("bluOne");
  hooks[1] = prefs.getString("bluTwo");
  web.on("/hooks", HTTP_GET, [] {
    web.send(200, "application/json",
             String("{\"single\":\"") + hooks[0] + "\",\"double\":\"" + hooks[1] + "\"}");
  });
  web.on("/hooks", HTTP_POST, [] {
    if (!allowed())
      return;
    if (digitalRead(0))
      return reply(403, "Hold BOOT");
    String one = web.arg("single"), two = web.arg("double");
    if (!localHook(one) || !localHook(two))
      return reply(400, "Expected local HTTP address and path");
    prefs.putString("bluOne", one);
    prefs.putString("bluTwo", two);
    hooks[0] = one;
    hooks[1] = two;
    reply(200, "Saved");
  });
  if (!target.length()) {
    state = "set address";
    return;
  }
  clicks = xQueueCreate(12, sizeof(Click));
  if (!clicks) {
    state = "queue unavailable";
    return;
  }
  BLEDevice::init(GATE_NAME);
  auto scan = BLEDevice::getScan();
  scan->setAdvertisedDeviceCallbacks(&receiver, true, true);
  scan->setInterval(160);
  scan->setWindow(145);
  scan->setActiveScan(false);
  state = scan->start(0, nullptr, false) ? "listening" : "scan failed";
}
void loop() {
  poll();
  Click c;
  if (!clicks || !xQueueReceive(clicks, &c, 0))
    return;
  String dest = hooks[c.kind - 1];
  int statusCode = 0;
  if (dest.length() && localHook(dest)) {
    HTTPClient http;
    WiFiClient tcp;
    http.setConnectTimeout(1200);
    http.setTimeout(1500);
    if (http.begin(tcp, dest)) {
      http.addHeader("Content-Type", "application/json");
      statusCode = http.POST(c.kind == 1 ? "{\"press\":\"single\"}" : "{\"press\":\"double\"}");
      http.end();
    } else
      statusCode = -1;
  }
  report(R"({"press":"%s","packet":%u,"delivery":%d})", c.kind == 1 ? "single" : "double", c.id, statusCode);
}

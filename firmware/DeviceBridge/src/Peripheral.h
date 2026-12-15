#pragma once
#include "Bridge.h"
#include <BLEDevice.h>
#include <atomic>

namespace Peripheral {
using namespace Bridge;
using Characteristic = BLERemoteCharacteristic;
struct Event {
  Characteristic *source;
  uint8_t bytes[128];
  size_t size;
};
inline QueueHandle_t received;
inline BLEClient *client;
inline bool ready;
inline uint32_t retry;
inline std::atomic<int> found{-1};
inline BLEAddress selected("");
struct Nearby {
  char mac[18];
  char name[32];
};
inline QueueHandle_t sightings;
inline Nearby devices[20];
inline unsigned deviceCount;
inline String controlsHtml;
inline void listDevices() {
  String json = "[";
  for (unsigned i = 0; i < deviceCount; i++) {
    if (i)
      json += ',';
    json += String("[\"") + devices[i].mac + "\",\"" + devices[i].name + "\"]";
  }
  web.sendHeader("Cache-Control", "no-store");
  web.send(200, "application/json", json + "]");
}

class Discovery : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice d) override {
    if (!sightings) {
      if (d.getAddress().equals(selected))
        found.store(d.getAddressType());
      return;
    }
    Nearby item{};
    strlcpy(item.mac, d.getAddress().toString().c_str(), sizeof item.mac);
    if (d.haveName())
      strlcpy(item.name, d.getName().c_str(), sizeof item.name);
    for (char &c : item.name)
      if (c && (c < 32 || c > 126 || c == '"' || c == '\\'))
        c = '?';
    xQueueSend(sightings, &item, 0);
  }
};
inline Discovery discovery;
inline bool online() { return ready && client->isConnected(); }
inline Characteristic *find(const char *service, const char *characteristic) {
  auto s = client->getService(BLEUUID(std::string(service)));
  return s ? s->getCharacteristic(BLEUUID(std::string(characteristic))) : nullptr;
}
inline bool subscribe(Characteristic *c) {
  if (!c || !(c->canNotify() || c->canIndicate()))
    return false;
  c->registerForNotify(
      [](Characteristic *source, uint8_t *p, size_t n, bool) {
        if (!n || n > sizeof(Event::bytes))
          return;
        Event e{};
        e.source = source;
        e.size = n;
        memcpy(e.bytes, p, n);
        xQueueSend(received, &e, 0);
      },
      c->canNotify());
  return true;
}
inline bool send(Characteristic *c, const uint8_t *p, size_t n) {
  if (!c || !client->isConnected() || (!c->canWrite() && !c->canWriteNoResponse()))
    return false;
  c->writeValue(const_cast<uint8_t *>(p), n, !c->canWriteNoResponse());
  return client->isConnected();
}
inline bool send(Characteristic *c, std::initializer_list<uint8_t> v) { return send(c, v.begin(), v.size()); }
inline void start(const char *controls = "") {
  controlsHtml = R"HTML(
<div id=pair></div>
<script>
async function choose(){
  let box=$("pair");
  try{
    let r=await fetch("/nearby");
    if(!r.ok){
      box.innerHTML='<button onclick="post(\'/target\', new URLSearchParams({id:\'clear\'}))">Clear and rescan</button>';
      return
    }
    let list=await r.json(), sel=document.createElement("select");
    sel.add(new Option("Nearby Bluetooth devices",""));
    for(let [mac,name] of list)sel.add(new Option(name+" "+mac,mac));
    sel.onchange=()=>$("addr").value=sel.value;
    if(!box.contains(document.activeElement))box.replaceChildren(sel)
  }finally{if(!box.querySelector("button"))setTimeout(choose,4000)}
}choose()
</script><hr>)HTML";
  controlsHtml += controls;
  begin(controlsHtml.c_str(), "AA:BB:CC:DD:EE:FF");
  if (!target.length()) {
    state = "set address";
    sightings = xQueueCreate(24, sizeof(Nearby));
    if (!sightings)
      return;
    web.on("/nearby", HTTP_GET, listDevices);
  }
  selected = BLEAddress(std::string(target.c_str()));
  received = xQueueCreate(12, sizeof(Event));
  if (!received) {
    state = "queue unavailable";
    return;
  }
  BLEDevice::init(GATE_NAME);
  client = BLEDevice::createClient();
  auto scan = BLEDevice::getScan();
  scan->setAdvertisedDeviceCallbacks(&discovery, true, sightings != nullptr);
  scan->setActiveScan(sightings != nullptr);
  scan->setInterval(160);
  scan->setWindow(80);
}
inline void scanDone(BLEScanResults) {}
inline bool scanning;
inline uint32_t until;
inline bool service(bool (*open)(), void (*notify)(Characteristic *, const uint8_t *, size_t) = nullptr) {
  poll();
  if (!client)
    return false;
  if (sightings) {
    if (!scanning)
      scanning = BLEDevice::getScan()->start(0, nullptr, false);
    Nearby item;
    for (int k = 0; k < 24 && xQueueReceive(sightings, &item, 0); k++) {
      unsigned i = 0;
      while (i < deviceCount && strcmp(devices[i].mac, item.mac))
        ++i;
      if (i >= 20)
        continue;
      if (i == deviceCount)
        ++deviceCount;
      if (item.name[0] || !devices[i].name[0])
        devices[i] = item;
    }
    return false;
  }
  if (online()) {
    Event e;
    for (int i = 0; i < 12 && xQueueReceive(received, &e, 0); ++i)
      if (notify)
        notify(e.source, e.bytes, e.size);
    return online();
  }
  if (ready) {
    ready = false;
    state = "disconnected";
    retry = millis() + 2500;
  }
  if (!due(retry) || GateImprov::busy())
    return false;
  auto scan = BLEDevice::getScan();
  if (!scanning) {
    found = -1;
    state = "scanning";
    scanning = scan->start(5, scanDone, false);
    until = millis() + 5200;
    if (!scanning)
      retry = millis() + 2000;
    return false;
  }
  int type = found.load();
  if (type < 0 && !due(until))
    return false;
  if (!due(until))
    scan->stop();
  scanning = false;
  scan->clearResults();
  if (type < 0)
    return false;
  xQueueReset(received);
  if (client->connect(selected, esp_ble_addr_type_t(type))) {
    client->setMTU(185);
    client->getServices(); // Refresh handles after a peripheral reconnects.
    if (open() && client->isConnected()) {
      state = "connected";
      ready = true;
      return true;
    }
    client->disconnect();
    state = "unsupported or unavailable";
  } else
    state = "connection failed";
  retry = millis() + 6000;
  return false;
}
} // namespace Peripheral

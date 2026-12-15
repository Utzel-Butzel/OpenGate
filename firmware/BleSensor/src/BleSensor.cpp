#include <Arduino.h>
#include <BLEDevice.h>
#include <GateImprov.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include "BleSensor.h"
#include "Page.h"

namespace BleSensor {
namespace {
Profile profile{};
Receiver receiver;
Preferences prefs;
WebServer web(80);
QueueHandle_t incoming;
bool scanning;

class Broadcasts : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice device) override {
    Packet packet{};
    size_t size = device.getPayloadLength();
    if (!size || size > sizeof(packet.bytes)) return;
    memcpy(packet.mac.bytes, device.getAddress().getNative(), 6);
    packet.received = millis();
    packet.rssi = device.getRSSI();
    packet.length = size;
    memcpy(packet.bytes, device.getPayload(), size);
    xQueueSend(incoming, &packet, 0);
  }
} broadcasts;

String address(const Address &mac) {
  const auto *b = mac.bytes;
  char text[18];
  snprintf(text, sizeof(text), "%02X:%02X:%02X:%02X:%02X:%02X", b[0], b[1], b[2], b[3], b[4], b[5]);
  return text;
}

void status() {
  const uint32_t now = millis();
  receiver.expire(now);
  String body;
  body.reserve(3200);
  body = "{\"name\":\"";
  body += profile.name;
  body += "\",\"scanning\":";
  body += scanning ? "true" : "false";
  body += ",\"requiresAddress\":";
  body += profile.requireAddress ? "true" : "false";
  body += ",\"filter\":\"";
  if (receiver.filtered) body += address(receiver.target);
  body += "\",\"sensors\":[";
  bool first = true;
  for (const auto &s : receiver.sensors) {
    if (!s.fresh) continue;
    if (!first) body += ',';
    first = false;
    body += "{\"mac\":\"" + address(s.mac) + "\",\"age_s\":";
    body += (now - s.received) / 1000;
    body += ",\"rssi_dBm\":";
    body += s.rssi;
    if (s.reading.color) {
      body += ",\"color\":\"";
      body += s.reading.color;
      body += '"';
    }
    for (unsigned i = 0; i < s.reading.count; i++) {
      const auto &field = s.reading.fields[i];
      body += ",\"";
      body += field.key;
      body += "\":";
      body += String(field.value, field.precision);
    }
    body += '}';
  }
  body += "]}";
  web.sendHeader("Cache-Control", "no-store");
  web.send(200, "application/json", body);
}

void configure() {
  if (web.header("X-OpenGate") != "1" || digitalRead(0) != LOW)
    return web.send(403, "text/plain", "Hold BOOT while saving or clearing.");
  Address next{};
  bool clear = web.arg("forget") == "1";
  if (clear) {
    if (receiver.filtered && !prefs.remove("mac")) return web.send(500, "text/plain", "Erase failed.");
  } else {
    if (!next.parse(web.arg("mac").c_str())) return web.send(400, "text/plain", "Use AA:BB:CC:DD:EE:FF.");
    if (prefs.putBytes("mac", &next, sizeof(next)) != sizeof(next))
      return web.send(500, "text/plain", "Storage error.");
  }
  receiver = Receiver{};
  receiver.target = next;
  receiver.filtered = !clear;
  if (incoming) xQueueReset(incoming);
  web.send(200, "text/plain", clear ? "Address cleared." : "Address saved.");
}
}  // namespace

void begin(const Profile &settings) {
  profile = settings;
  Serial.begin(115200);
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  GateImprov::begin(nullptr, true, false, true);
  prefs.begin(profile.storage, false);
  auto &mac = receiver.target;
  receiver.filtered =
      prefs.getBytesLength("mac") == sizeof(mac) && prefs.getBytes("mac", &mac, sizeof(mac)) == sizeof(mac);
  incoming = xQueueCreate(16, sizeof(Packet));
  BLEDevice::init(profile.name);
  auto *scan = BLEDevice::getScan();
  scan->setAdvertisedDeviceCallbacks(&broadcasts, true, false);
  scan->setActiveScan(profile.activeScan);
  scan->setInterval(160);
  scan->setWindow(80);
  scanning = incoming && scan->start(0, nullptr, false);
  const char *headers[] = {"X-OpenGate"};
  web.collectHeaders(headers, 1);
  web.on("/", HTTP_GET, [] { web.send_P(200, "text/html; charset=utf-8", page); });
  web.on("/status", HTTP_GET, status);
  web.on("/sensor", HTTP_POST, configure);
  web.begin();
}

void poll() {
  GateImprov::poll();
  receiver.expire(millis());
  Packet packet;
  for (int i = 0; i < 16 && incoming && xQueueReceive(incoming, &packet, 0); i++)
    receiver.receive(profile, packet);
  web.handleClient();
  delay(2);
}
}  // namespace BleSensor

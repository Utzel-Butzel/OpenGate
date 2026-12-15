#include <Arduino.h>
#include <WiFi.h>
#include <GateImprov.h>
#include "Actions.h"
#include "Page.h"

namespace {
WebServer web(80);
uint32_t counts[Dial::count]{}, sequence;
const char *last = "";

void status() {
  String json;
  json.reserve(800);
  json = String("{\"bluetooth\":\"") + Bluetooth::status.load() + "\",\"paired\":" +
         (Bluetooth::paired ? "true" : "false") + ",\"connected\":" + (Bluetooth::session ? "true" : "false") +
         ",\"haptic\":" + (Bluetooth::haptic ? "true" : "false") + ",\"confirmed\":" +
         (Bluetooth::confirmed == int(Bluetooth::haptic.load()) ? "true" : "false") +
         ",\"last\":\"" + last + "\",\"sequence\":" + sequence +
         ",\"dropped\":" + Bluetooth::dropped.load() + ",\"missed\":" + Actions::missed.load() +
         ",\"result\":\"" + Actions::result.load() + "\",\"controls\":{";
  for (int i = 0; i < Dial::count; ++i) {
    const auto &r = Actions::rules[i];
    if (i) json += ',';
    json += String("\"") + Dial::names[i] + "\":{\"count\":" + counts[i] + ",\"action\":\"" +
            (!r.target[0] ? "off" : r.broker.ip[0] ? "mqtt" : "http") + "\"}";
  }
  web.sendHeader("Cache-Control", "no-store");
  web.send(200, "application/json", json + "}}");
}

bool authorized() {
  if (web.header("X-OpenGate") == "1" && digitalRead(0) == LOW) return true;
  web.send(403, "text/plain", "Hold BOOT on the board while making changes.");
  return false;
}
void pair() {
  if (!authorized()) return;
  if (web.arg("forget") == "1") {
    if (!Bluetooth::paired) return web.send(409, "text/plain", "No saved dial.");
    if (!Bluetooth::prefs.remove("peer")) return web.send(500, "text/plain", "Storage error.");
    esp_ble_remove_bond_device(Bluetooth::peer.address);
    web.send(200, "application/json", "{\"restarting\":true}");
    delay(500);
    ESP.restart();
    return;
  }
  if (Bluetooth::paired) return web.send(409, "text/plain", "Forget the saved dial first.");
  if (Bluetooth::pairing.exchange(true)) return web.send(409, "text/plain", "Pairing already in progress.");
  web.send(202, "application/json", "{\"pairing\":true}");
}
void feedback() {
  if (!authorized()) return;
  auto value = web.arg("enabled");
  if (value != "0" && value != "1") return web.send(400, "text/plain", "Use enabled=0 or 1.");
  if (!Bluetooth::prefs.putBool("haptic", value == "1")) return web.send(500, "text/plain", "Storage error.");
  Bluetooth::haptic = value == "1";
  web.send(200, "application/json", "{\"saved\":true}");
}
}

void setup() {
  Serial.begin(115200);
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  GateImprov::begin(nullptr, true, false, true);
  Actions::begin();
  Bluetooth::begin();
  const char *headers[] = {"X-OpenGate"};
  web.collectHeaders(headers, 1);
  web.on("/", HTTP_GET, [] {
    web.sendHeader("X-Frame-Options", "DENY");
    web.send_P(200, "text/html; charset=utf-8", page);
  });
  web.on("/status", HTTP_GET, status);
  web.on("/pair", HTTP_POST, pair);
  web.on("/haptic", HTTP_POST, feedback);
  web.on("/rule", HTTP_POST, [] { if (authorized()) Actions::save(web); });
  web.begin();
}

void loop() {
  GateImprov::poll();
  web.handleClient();
  Bluetooth::Press press;
  while (xQueueReceive(Bluetooth::presses, &press, 0)) {
    if (press.session != Bluetooth::session) { ++Bluetooth::dropped; continue; }
    last = Dial::names[press.index];
    ++counts[press.index];
    ++sequence;
    Actions::trigger(press);
  }
  delay(1);
}

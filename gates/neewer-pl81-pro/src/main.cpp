#include <Arduino.h>
#include <GateImprov.h>
#include <UsbInstrument.h>
#include <WebServer.h>
#include <WiFi.h>
#include <mutex>
#include "Panel.h"
#include "Page.h"

namespace {
using namespace PL81;
WebServer web(80);
const char *headers[] = {"X-OpenGate"};
std::mutex guard;
Panel panel;
const char *state = "Waiting for USB";
uint8_t configStep;

bool acceptDevice(uint16_t vid, uint16_t pid) {
  return vid == 0x1a86 && pid == 0x7523;
}

void offline(const char *reason) {
  std::lock_guard<std::mutex> lock(guard);
  panel = {};
  state = reason;
}

void connected() {
  configStep = 0;
  offline("Configuring USB");
}

void input(const uint8_t *bytes, size_t count) {
  std::lock_guard<std::mutex> lock(guard);
  for (size_t i = 0; i < count; ++i) panel.receive(bytes[i]);
}

void tick() {
  if (Instrument::writing()) return;
  // CH340, 115200 baud (48 MHz / 8 / 52), eight data bits, no parity, one stop bit.
  switch (configStep) {
    case 0: ++configStep; return Instrument::control(0x40, 0xa1, 0, 0);
    case 1: ++configStep; return Instrument::control(0x40, 0x9a, 0x1312, 0xcc83);
    case 2: ++configStep; return Instrument::control(0x40, 0x9a, 0x2518, 0x00c3);
    case 3: ++configStep; return Instrument::control(0x40, 0xa4, 0xff9f, 0);
    case 4:
      ++configStep;
      offline("Turn the PL81 PRO dial one step");
      break;
  }
  if (!Instrument::reading()) Instrument::read();
  Frame frame;
  {
    std::lock_guard<std::mutex> lock(guard);
    if (!panel.take(frame)) return;
  }
  // The USB transport may call offline synchronously on submission failure.
  Instrument::write(frame.data(), frame.size());
}

void sendStatus(const char *reason, Settings settings) {
  char json[192];
  if (reason)
    snprintf(json, sizeof(json), R"({"state":"%s","ready":false,"brightness":null,"kelvin":null})", reason);
  else
    snprintf(json, sizeof(json), R"({"state":"Ready","ready":true,"brightness":%d,"kelvin":%d})",
             settings.brightness, settings.kelvin());
  web.sendHeader("Cache-Control", "no-store");
  web.send(200, "application/json", json);
}

void status() {
  const char *reason;
  Settings settings;
  {
    std::lock_guard<std::mutex> lock(guard);
    reason = panel.phase == Panel::Waiting ? state : nullptr;
    settings = panel.reported;
  }
  sendStatus(reason, settings);
}

void apply() {
  if (web.header("X-OpenGate") != "1")
    return web.send(403, "application/json", R"({"error":"Expected X-OpenGate: 1"})");
  Settings next;
  if (web.args() != 2 || !parse(web.arg("brightness").c_str(), web.arg("kelvin").c_str(), next))
    return web.send(400, "application/json", R"({"error":"Expected brightness 0-100 and kelvin 2900-7000"})");

  bool queued;
  {
    std::lock_guard<std::mutex> lock(guard);
    queued = panel.request(next);
  }
  // WebServer handles one request at a time. Only a report received after
  // dispatch can acknowledge this request, even if the old values match.
  Panel::Phase phase = Panel::Waiting;
  if (queued) {
    uint32_t start = millis();
    do {
      delay(5);
      std::lock_guard<std::mutex> lock(guard);
      phase = panel.phase;
      if (phase != Panel::Queued && phase != Panel::Sent) break;
    } while (millis() - start < 1000);
    std::lock_guard<std::mutex> lock(guard);
    phase = panel.phase;
    panel.finish();
  }
  if (phase == Panel::Confirmed) return sendStatus(nullptr, next);
  if (phase == Panel::Waiting || phase == Panel::Ready)
    return web.send(503, "application/json", R"({"error":"Light unavailable. Check USB and turn the dial."})");
  web.send(504, "application/json", R"({"error":"No matching USB reply. Check the light."})");
}
}

void setup() {
  Serial.begin(115200);
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  GateImprov::begin(nullptr, true, false, true);
  Instrument::begin({0, true, acceptDevice, connected, input, tick, offline});
  web.collectHeaders(headers, 1);
  web.on("/", HTTP_GET, []() {
    web.sendHeader("X-Frame-Options", "DENY");
    web.send_P(200, "text/html; charset=utf-8", page);
  });
  web.on("/status", HTTP_GET, status);
  web.on("/api/light", HTTP_POST, apply);
  web.begin();
}

void loop() {
  GateImprov::poll();
  web.handleClient();
  delay(2);
}

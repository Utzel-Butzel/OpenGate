#include <Arduino.h>
#include <GateImprov.h>
#include <WebServer.h>
#include <WiFi.h>
#include "Page.h"

namespace {
constexpr uint8_t enablePin = 4;
constexpr uint8_t faultPin = 5;
WebServer web(80);
const char *headers[] = {"X-OpenGate"};
bool enabled = false;
volatile bool fault = false;

// Remember even a brief active-low OC pulse while the web server is busy.
// The TPS2051B itself provides current limiting and thermal shutdown.
void IRAM_ATTR trip() { fault = true; }

void drive(bool on) {
  digitalWrite(enablePin, on ? HIGH : LOW);
  enabled = on;
}

void checkSwitch() {
  if (digitalRead(faultPin) == LOW) fault = true;
  if (enabled && (fault || WiFi.status() != WL_CONNECTED)) drive(false);
}

void status(bool requestedOn = false) {
  checkSwitch();
  web.sendHeader("Cache-Control", "no-store");
  web.send(requestedOn && !enabled ? 409 : 200, "application/json",
           fault ? R"({"enabled":false,"fault":true})" :
           enabled ? R"({"enabled":true,"fault":false})" :
                     R"({"enabled":false,"fault":false})");
}

void command(bool on) {
  if (web.header("X-OpenGate") != "1") {
    web.send(403, "application/json", R"({"error":"Expected X-OpenGate: 1"})");
    return;
  }
  checkSwitch();
  if (!on) {
    drive(false);
    fault = false;  // Acknowledge only while disabled. Recheck OC in status().
  } else if (!fault && WiFi.status() == WL_CONNECTED) {
    drive(true);
  }
  status(on);
}
}

void setup() {
  pinMode(enablePin, OUTPUT);
  drive(false);
  pinMode(faultPin, INPUT_PULLUP);
  attachInterrupt(faultPin, trip, FALLING);
  Serial.begin(115200);
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  GateImprov::begin(nullptr, true, false, true);
  web.collectHeaders(headers, 1);
  web.on("/", HTTP_GET, []() {
    web.sendHeader("X-Frame-Options", "DENY");
    web.send_P(200, "text/html; charset=utf-8", page);
  });
  web.on("/status", HTTP_GET, []() { status(); });
  web.on("/api/power/on", HTTP_POST, []() { command(true); });
  web.on("/api/power/off", HTTP_POST, []() { command(false); });
  web.begin();
}

void loop() {
  checkSwitch();
  GateImprov::poll();
  web.handleClient();
  delay(2);
}

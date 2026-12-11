// Connect a normally open, voltage-free foot switch between GPIO4 and GND.
#include <Arduino.h>
#include <GateImprov.h>
#include <WiFi.h>
#include <WebServer.h>

constexpr int switchPin = 4;
constexpr unsigned long debounceMs = 35;
WebServer web(80);
uint32_t count = 0;
int observed = HIGH, stable = HIGH;
unsigned long changed = 0;

void setup() {
  Serial.begin(115200);
  pinMode(switchPin, INPUT_PULLUP);
  WiFi.softAP("OpenGate-Counter", "count-local");
  web.on("/", [] {
    web.send(200, "text/html", "<!doctype html><meta name='viewport' content='width=device-width'><title>Bench Counter</title><h1>Bench Counter</h1><p>Pedal presses since boot: <b id='n'>…</b></p><script>async function update(){n.textContent=(await (await fetch('/count')).json()).count}update();setInterval(update,500)</script>");
  });
  web.on("/count", [] { web.send(200, "application/json", String("{\"count\":") + count + "}"); });
  web.begin();
  GateImprov::begin();
}

void loop() {
  GateImprov::poll();
  web.handleClient();
  int level = digitalRead(switchPin);
  if (level != observed) {
    observed = level;
    changed = millis();
  }
  if (level != stable && millis() - changed >= debounceMs) {
    stable = level;
    if (level == LOW) ++count;
  }
  delay(1);
}

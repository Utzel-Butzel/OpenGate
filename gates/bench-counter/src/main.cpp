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
  web.on("/", HTTP_GET, [] {
    web.send_P(200, "text/html; charset=utf-8", R"HTML(<!doctype html>
<meta name="viewport" content="width=device-width"><title>Bench Counter</title>
<h1>Bench Counter</h1><p>Pedal presses since boot: <b id="n">…</b></p>
<a href="/count">REST API · GET /count (JSON)</a>
<script>
async function update() {
  const display = document.getElementById('n');
  try {
    const response = await fetch('/count', {signal: AbortSignal.timeout(3500)});
    display.textContent = (await response.json()).count;
  } catch { display.textContent = 'Reconnecting…'; }
  finally { setTimeout(update, 500); }
}
update();
</script>)HTML");
  });
  web.on("/count", HTTP_GET, [] {
    web.sendHeader("Cache-Control", "no-store");
    web.send(200, "application/json", String("{\"count\":") + count + "}");
  });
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

#include <Arduino.h>
#include <WebServer.h>
#include <OpenGateBase.h>
#include <esp_timer.h>
#include "ScaleHost.h"

namespace {
void weightJson() {
  auto s = Scale::sample();
  char age[24] = "null", value[40] = "null";
  if (s.reportedUs)
    snprintf(age, sizeof(age), "%lld", (long long)((esp_timer_get_time() - s.reportedUs) / 1000));
  char unit[24] = "null";
  if (s.hasWeight) {
    snprintf(value, sizeof(value), "%llde%d", (long long)s.reading.mantissa, s.reading.exponent);
    snprintf(unit, sizeof(unit), "\"%s\"", Scale::unitName(s.reading.unit));
  }
  char json[220];
  snprintf(json, sizeof(json),
           "{\"state\":\"%s\",\"stable\":%s,\"value\":%s,\"unit\":%s,\"age_ms\":%s}",
           s.state, s.hasWeight ? "true" : "false", value, unit, age);
  auto &http = OpenGateBase::server();
  http.sendHeader("Cache-Control", "no-store");
  http.send(200, "application/json", json);
}

const char controls[] = R"HTML(
<section><h2>Parcel weight</h2><p><strong id="weight">—</strong> <span id="state"></span></p>
<a href="/weight">Weight as JSON</a></section>
<script>
const weight = document.querySelector('#weight'), state = document.querySelector('#state');
async function refresh() {
  const abort = new AbortController();
  const timeout = setTimeout(() => abort.abort(), 2000);
  try {
    const s = await (await fetch('/weight', {cache:'no-store', signal:abort.signal})).json();
    weight.textContent = s.stable ? s.value + ' ' + s.unit : '—';
    state.textContent = s.state.replaceAll('_', ' ');
  } catch { weight.textContent = '—'; state.textContent = 'Gate unreachable'; }
  clearTimeout(timeout);
  setTimeout(refresh, 400);
}
refresh();
</script>)HTML";
}

void setup() {
  OpenGateBase::server().on("/weight", HTTP_GET, weightJson);
  OpenGateBase::begin("USB Parcel Scale to Wi-Fi", "OpenGate-Scale", "opengate-local",
                      [] { return "USB host ready"; }, controls);
  Scale::begin();
}
void loop() {
  OpenGateBase::poll();
  delay(1);
}

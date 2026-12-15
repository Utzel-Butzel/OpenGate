#include <UsbGate.h>
#include "Read.h"
using namespace UsbGate;
int address, count, retries;
bool scanning;
String found;
uint8_t expected;
uint32_t deadline;
enum Phase { Idle, Read, Fetch, Cancel };
void finish(bool ok, const uint8_t *bytes = nullptr) {
  if (!scanning) {
    state = ok ? "sampled" : "no sample";
    if (ok)
      report(R"({"address":%d,"temperature_C":%.4f})", address, I2c::tmp102(bytes));
    else
      report(R"({"address":%d,"temperature_C":null})", address);
    step = Idle;
  } else {
    if (ok) {
      if (found.length())
        found += ",";
      found += String(address);
    }
    if (++address <= 119) {
      step = Read;
      retries = 0;
      return;
    }
    state = "scan complete";
    values = String("{\"addresses\":[") + found + "]}";
    updated = millis();
    sequence++;
    step = Idle;
  }
}
void input(const uint8_t *p, size_t n) {
  if (n < 4 || !expected || p[0] != expected)
    return;
  expected = 0;
  next = millis() + 4;
  if (step == Cancel)
    finish(false);
  else if (step == Read)
    step = p[1] ? Cancel : Fetch;
  else if (step == Fetch) {
    if (I2c::complete(p, n, count))
      finish(true, p + 4);
    else if (++retries >= 4 || p[2] == 0x25)
      step = Cancel;
  }
}
void work() {
  if (!step)
    return;
  if (expected) {
    if (due(deadline)) {
      step = Idle;
      expected = 0;
      state = "timeout - reconnect adapter";
    }
    return;
  }
  if (!due(next))
    return;
  uint8_t cmd[64]{};
  if (step == Read) {
    cmd[0] = 0x91;
    cmd[1] = count;
    cmd[3] = address << 1;
  } else if (step == Fetch)
    cmd[0] = 0x40;
  else {
    cmd[0] = 0x10;
    cmd[2] = 0x10;
  }
  expected = cmd[0];
  deadline = millis() + 500;
  hid(cmd, 64);
}
void launch(bool scan) {
  if (!ready())
    return;
  if (step)
    return reply(409, "Bus busy");
  scanning = scan;
  if (!scan && !Options::number("address", 72, 75, address))
    return reply(400, "Address 72 to 75 required");
  if (scan)
    address = 8;
  count = scan ? 1 : 2;
  expected = retries = 0;
  found = "";
  step = Read;
  next = millis();
  state = scan ? "scanning" : "sampling";
  reply(202, "Started");
}
void setup() {
  begin(R"HTML(<p>Use a dedicated sensor bus. Scan reads one byte at each address.</p>
<button onclick="post('/scan')">Scan I²C</button>
<p>TMP102 · decimal address <input type=number id=addr value=72 min=72 max=75></p>
<button onclick="post('/temperature',new URLSearchParams({address:$('addr').value}))">Read temperature</button>)HTML");
  web.on("/scan", HTTP_POST, [] { launch(true); });
  web.on("/temperature", HTTP_POST, [] { launch(false); });
  start(0x04d8, 0x00dd, Kind::Hid, input, work, [] { expected = 0; });
}
void loop() {
  update();
}

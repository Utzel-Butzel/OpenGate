#include <UsbGate.h>
#include "Ptp.h"
using namespace UsbGate;
uint32_t tx, deadline;
unsigned requested, accepted, interval;
bool pending, session, stopped;
void show(unsigned code) {
  report(R"({"requested":%u,"accepted":%u,"interval_s":%u,"ptp":%u,"pending":%s})", requested, accepted,
         interval, code, pending ? "true" : "false");
}
void input(const uint8_t *p, size_t n) {
  if (!pending)
    return;
  unsigned code = Nikon::response(p, n, tx);
  if (!code)
    return;
  pending = false;
  if (code != 0x2001) {
    stopped = true;
    state = "camera rejected command";
  } else if (!tx) {
    session = true;
    state = "ready";
  } else {
    accepted++;
    if (accepted == requested || stopped) {
      state = stopped ? "stopped" : "complete";
      stopped = true;
    } else {
      state = "waiting for next shot";
      next = millis() + 1000 * interval;
    }
  }
  show(code);
}
void work() {
  if (pending) {
    if (due(deadline)) {
      pending = false;
      session = false;
      stopped = true;
      state = "timeout - reconnect camera";
      show(0);
    }
    return;
  }
  if (step && (!session || stopped || !due(next)))
    return;
  if (step)
    tx++;
  step = 1;
  uint8_t p[20];
  unsigned n = Nikon::command(p, tx);
  state = tx ? "capture pending" : "opening";
  pending = true;
  deadline = millis() + 40000;
  show(0);
  Instrument::write(p, n);
}
void setup() {
  begin(R"HTML(<form onsubmit="event.preventDefault();post('/shoot',new URLSearchParams(new FormData(this)))">
<label>Frames <input type=number min=1 max=500 name=count value=1></label>
<label>Pause (s) <input type=number min=2 max=3600 name=seconds value=5></label>
<button>Start</button></form><button onclick="post('/stop')">Stop after current request</button>
<p>Manual focus · short exposures · check the SD card after shooting.</p>)HTML");
  web.on("/shoot", HTTP_POST, [] {
    if (!ready())
      return;
    if (!session || pending || !stopped)
      return reply(409, "Camera not ready");
    int count, seconds;
    if (!Options::number("count", 1, 500, count) || !Options::number("seconds", 2, 3600, seconds))
      return reply(400, "Invalid schedule");
    requested = count;
    interval = seconds;
    accepted = 0;
    stopped = false;
    next = millis();
    reply(202, "Scheduled");
  });
  web.on("/stop", HTTP_POST, [] {
    if (!ready())
      return;
    stopped = true;
    if (session)
      state = "stopped";
    reply(200, "Remaining shots cancelled");
  });
  start(0x04b0, 0x0429, Kind::Ptp, input, work, [] {
    requested = accepted = interval = tx = 0;
    session = pending = false;
    stopped = true;
  });
}
void loop() {
  update();
}

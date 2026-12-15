#include <LocalHook.h>
#include <Trend.h>
using namespace Bridge;
uint32_t nextRead, day;
float rain, previous;
bool known, fired;
int delivery;
void setup() {
  Serial1.begin(9600, SERIAL_8N1, 4, 5);
  static String page = String("<h2>Rainfall · mm per 24 h since startup</h2>") + Trend::plot +
                       "<p>Pause watering at 5 mm</p>" + LocalHook::form;
  begin(page.c_str());
  prefs.begin("og-rain", false);
  LocalHook::configure("hook");
  Trend::route();
  day = millis();
  nextRead = day + 1600;
}
void loop() {
  poll();
  if (due(nextRead)) {
    if (!sequence || millis() - updated > 60000)
      Serial1.print("P\nH\nM\n");
    Serial1.print("R\n");
    nextRead = millis() + 15000;
  }
  if (sequence && millis() - updated > 45000)
    state = "no data";
  static char line[180];
  static unsigned used;
  while (Serial1.available()) {
    char c = Serial1.read();
    if (c == '\r')
      continue;
    if (c != '\n') {
      if (used < sizeof line - 1)
        line[used++] = c;
      continue;
    }
    line[used] = 0;
    used = 0;
    float delta, event, total, rate;
    if (sscanf(line, "Acc %f mm, EventAcc %f mm, TotalAcc %f mm, RInt %f", &delta, &event, &total, &rate) !=
            4 ||
        !isfinite(delta + event + total + rate) || delta < 0 || event < 0 || total < 0 || rate < 0)
      continue;
    if (millis() - day >= 86400000UL) {
      day = millis();
      rain = 0;
      fired = false;
      delivery = 0;
    }
    if (known)
      rain += total >= previous ? total - previous : delta;
    previous = total;
    known = true;
    if (!fired && rain >= 5) {
      delivery = LocalHook::deliver(R"({"event":"pause_irrigation"})");
      fired = true;
    }
    Trend::record(rain, 300000);
    state = "receiving";
    report(R"({"mm_24h":%.3f,"event_mm":%.3f,"total_mm":%.3f,"mm_per_hour":%.3f,"delivery":%d})", rain, event,
           total, rate, delivery);
  }
}

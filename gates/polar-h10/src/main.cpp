#include <Peripheral.h>
using namespace Peripheral;
bool connectBand() {
  return subscribe(find("0000180d-0000-1000-8000-00805f9b34fb", "00002a37-0000-1000-8000-00805f9b34fb"));
}
void heart(Characteristic *, const uint8_t *p, size_t n) {
  if (n < 2 || ((p[0] & 1) && n < 3))
    return;
  unsigned bpm = p[0] & 1 ? le(p + 1) : p[1];
  if (bpm > 300)
    return;
  report(R"({"bpm":%u,"contact":%s})", bpm, (p[0] & 4) ? ((p[0] & 2) ? "true" : "false") : "null");
}
void setup() {
  start(R"HTML(<h1 id=pulse></h1><a href="/overlay">Open transparent overlay</a>
 <script>window.render=s=>$("pulse").textContent=s.state=="connected"&&s.age_s<4&&s.last.bpm&&s.last.contact!==false?s.last.bpm+" bpm":"—"</script>)HTML");
  web.on("/overlay", HTTP_GET, [] {
    web.send(
        200, "text/html",
        R"HTML(<!doctype html><meta charset=utf-8><strong style="font:700 72px system-ui;color:#ed4668"></strong>
 <script>const el=document.querySelector("strong");let expiry;
 async function tick(){try{const s=await(await fetch("/status",{cache:"no-store"})).json();
 el.textContent=s.state==="connected"&&s.age_s<4&&s.last.contact!==false&&s.last.bpm?s.last.bpm+" bpm":"";
 clearTimeout(expiry);expiry=setTimeout(()=>el.textContent="",2800)}catch{el.textContent=""}setTimeout(tick,600)}tick()</script>)HTML");
  });
}
void loop() { service(connectBand, heart); }

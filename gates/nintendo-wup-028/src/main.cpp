#include <UsbGate.h>
using namespace UsbGate;
void input(const uint8_t *p, size_t n) {
  if (n != 37 || p[0] != 0x21)
    return;
  String ports = "[";
  for (int i = 0; i < 4; i++) {
    auto q = p + 1 + 9 * i;
    if (i)
      ports += ",";
    if (!(q[0] & 0x30)) {
      ports += "null";
      continue;
    }
    char row[64];
    snprintf(row, sizeof row, "[%d,%d,%d,%d,%u,%u,%u]", q[3] - 128, q[4] - 128, q[5] - 128, q[6] - 128, q[7],
             q[8], be(q + 1));
    ports += row;
  }
  report(R"({"ports":%s]})", ports.c_str());
}
void setup() {
  begin(R"HTML(<p>Stick offsets from center · C-stick · L/R · buttons</p><div id=pads></div>
<script>window.render=s=>{$('pads').replaceChildren(...(s.last.ports||[]).map((a,i)=>{
let b=document.createElement('p');b.textContent='Port '+(i+1)+' · '+(a?a.join(' / ')+' · radius '+Math.hypot(a[0],a[1]).toFixed(1):'empty');return b}))}</script>)HTML");
  start(0x057e, 0x0337, Kind::GameCube, input, [] {
    if (step)
      return;
    uint8_t enable = 0x13;
    step = 1;
    Instrument::write(&enable, 1);
  });
}
void loop() {
  update();
}

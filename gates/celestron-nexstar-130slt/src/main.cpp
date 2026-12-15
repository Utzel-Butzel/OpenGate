#include <UsbGate.h>
#include "Position.h"
using namespace UsbGate;
char line[18];
unsigned used;
void input(const uint8_t *p, size_t n) {
  for (size_t i = 0; i < n; i++) {
    line[used++] = p[i];
    if (used == 18 || p[i] == '#') {
      double ra, dec;
      if (used == 18 && NexStar::decode(line, ra, dec))
        report(R"({"ra_hours":%.6f,"dec_deg":%.6f})", ra, dec);
      used = 0;
    }
  }
}
void work() {
  if (!due(next))
    return;
  // PL2303 HX startup. The status reads are one-byte control transfers.
  static const uint16_t ops[][2] = {{0x8484, 0}, {0x404, 0}, {0x8484, 0}, {0x8383, 0},
                                    {0x8484, 0}, {0x404, 1}, {0x8484, 0}, {0x8383, 0},
                                    {0, 1},      {1, 0},     {2, 0x44}};
  if (step < 11) {
    auto op = ops[step++];
    bool read = op[0] & 0x8000;
    Instrument::control(read ? 0xc0 : 0x40, 1, op[0], op[1], nullptr, read ? 1 : 0);
  } else if (step == 11) {
    const uint8_t coding[] = {0x80, 0x25, 0, 0, 0, 0, 8};
    Instrument::control(0x21, 0x20, 0, 0, coding, 7);
    step++;
  } else if (step == 12) {
    Instrument::control(0x21, 0x22, 3, 0);
    step++;
  } else {
    used = 0;
    Instrument::write((const uint8_t *)"e", 1);
    next = millis() + 2000;
  }
}
void setup() {
  begin(R"HTML(<p>Equatorial chart · right ascension decreases to the right</p>
<canvas id=sky width=560 height=290></canvas><script>
window.render=({last:l})=>{
let c=$('sky').getContext('2d');c.fillStyle='#132738';c.fillRect(0,0,560,290);
c.strokeStyle='#395569';c.fillStyle='#fff';
for(let x=0;x<=24;x+=3){let i=10+22.5*(24-x);c.strokeRect(i,10,0.5,270);c.fillText(x+'h',i-8,287)}
for(let y=-60;y<=60;y+=30){c.strokeRect(10,145-y*1.5,540,.5);c.fillText(y+'°',12,142-y*1.5)}
for(let [n,a,d] of [['Polaris',2.53,89.26],['Sirius',6.75,-16.72],['Vega',18.62,38.78],['Betelgeuse',5.92,7.4],['Arcturus',14.26,19.18],['Altair',19.85,8.87],['Antares',16.49,-26.43],['Canopus',6.4,-52.7]]){
 let x=550-a*22.5,y=145-d*1.5;c.fillRect(x-1,y-1,3,3);c.fillText(n,x+4,y+5)}
if(l.ra_hours!=null){c.strokeStyle='#fca241';c.lineWidth=2;c.beginPath();c.arc(550-l.ra_hours*22.5,145-l.dec_deg*1.5,7,0,7);c.stroke()}
}</script>)HTML");
  start(0x067b, 0x2303, Kind::Serial, input, work, [] { used = 0; });
}
void loop() {
  update();
}

#include "Panel.h"
#include <Bridge.h>
using namespace Bridge;
void draw(const String &hex) {
  uint8_t bits[32] = {};
  for (int i = 0; i < 256; i++) {
    char c = hex[i / 4];
    int v = c <= '9' ? c - '0' : c - 'a' + 10;
    int k = wireIndex(i % 16, i / 16);
    if (v & (8 >> (i % 4)))
      bits[k / 8] |= 1 << (k % 8);
  }
  for (int i = 0; i < 256; i++) {
    digitalWrite(4, (bits[i / 8] >> (i % 8)) & 1);
    digitalWrite(5, HIGH);
    delayMicroseconds(1);
    digitalWrite(5, LOW);
  }
  digitalWrite(6, HIGH);
  delayMicroseconds(1);
  digitalWrite(6, LOW);
  report(R"({"pixels":"%s"})", hex.c_str());
}
void setup() {
  for (int pin : {4, 5, 6}) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, LOW);
  }
  begin(R"HTML(<canvas id=grid width=320 height=320 style="touch-action:none"></canvas>
 <p><button onclick="sendPanel()">Display drawing</button><button onclick="pix.fill(0);paint()">Clear drawing</button></p>
 <label>Progress <input type=range onchange="post('/panel',new URLSearchParams({progress:this.value}))"></label>
 <script>const grid=$('grid'),ctx=grid.getContext('2d'),pix=new Uint8Array(256);let ink;
 function paint(){pix.forEach((v,i)=>{ctx.fillStyle=v?'#ffe185':'#253042';ctx.fillRect(i%16*20,Math.floor(i/16)*20,19,19)})}
 function edit(e){let a=grid.getBoundingClientRect(),x=Math.floor(16*(e.clientX-a.left)/a.width),y=Math.floor(16*(e.clientY-a.top)/a.height);
 if(x<0||x>=16||y<0||y>=16)return;let i=x+y*16;if(e.type=="pointerdown")ink=1-pix[i];pix[i]=ink;paint()}
 grid.onpointerdown=edit;grid.onpointermove=e=>{if(e.buttons)edit(e)};paint();
 function sendPanel(){let pixels='';for(let i=0;i<256;i+=4)pixels+=parseInt(pix.slice(i,i+4).join(''),2).toString(16);
 post('/panel',new URLSearchParams({pixels}))}</script>)HTML");
  state = "ready";
  String blank;
  for (int i = 0; i < 64; i++)
    blank += '0';
  draw(blank);
  web.on("/panel", HTTP_POST, [] {
    if (!allowed())
      return;
    String s = web.arg("pixels");
    s.toLowerCase();
    if (web.hasArg("progress")) {
      int v = web.arg("progress").toInt();
      if (String(v) != web.arg("progress") || v < 0 || v > 100)
        return reply(400, "Expected 0 to 100");
      s = "";
      int n = (v * 256 + 50) / 100;
      for (int y = 15; y >= 0; y--)
        for (int x = 0; x < 16; x += 4)
          s += "08cef"[constrain(n - y * 16 - x, 0, 4)];
    }
    if (s.length() != 64)
      return reply(400, "Expected 64 hex digits");
    for (unsigned i = 0; i < 64; i++)
      if (!isxdigit(s[i]))
        return reply(400, "Invalid bitmap");
    draw(s);
    reply(200, "Displayed");
  });
}
void loop() { poll(); }

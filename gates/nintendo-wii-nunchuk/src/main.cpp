#include <Bridge.h>
#include <Wire.h>
using namespace Bridge;
bool wiiReady;
uint32_t at;
unsigned nextCount, previousCount;
int prior;
bool sendWii(uint8_t reg, int v = -1) {
  Wire.beginTransmission(0x52);
  Wire.write(reg);
  if (v >= 0)
    Wire.write(uint8_t(v));
  return Wire.endTransmission() == 0;
}
void setup() {
  begin(R"HTML(<label>Open local photos <input id=files type=file multiple accept="image/*"></label>
 <p id=counter></p><img id=photo alt="Select photos to begin"><script>
 let pictures=[],index=0,previous;
 function show(){if(!pictures.length)return;index=(index%pictures.length+pictures.length)%pictures.length;$('photo').src=pictures[index];$('counter').textContent=(index+1)+' / '+pictures.length}
 $('files').onchange=e=>{pictures.forEach(p=>URL.revokeObjectURL(p));pictures=Array.from(e.target.files,f=>URL.createObjectURL(f));index=0;show()};
 async function read(){try{const s=await(await fetch('/status')).json(),v=s.last;
 if(s.state!='connected'||s.age_s>1){previous=null;return}
 if(previous&&v.next>=previous.next&&v.back>=previous.back){index+=v.next-previous.next-v.back+previous.back;show()}previous=v
 }finally{setTimeout(read,150)}}read()</script>)HTML");
  Wire.begin(8, 9, 100000);
}
void loop() {
  poll();
  if (!due(at))
    return;
  if (!wiiReady) {
    state = "connecting";
    at = millis() + 1000;
    if (!sendWii(0xf0, 0x55))
      return;
    delay(2);
    if (!sendWii(0xfb, 0))
      return;
    delay(2);
    wiiReady = sendWii(0);
    prior = 0;
    return;
  }
  at = millis() + 24;
  if (Wire.requestFrom(uint8_t(0x52), size_t(6)) != 6) {
    wiiReady = false;
    state = "disconnected";
    return;
  }
  uint8_t p[6];
  Wire.readBytes(p, 6);
  wiiReady = sendWii(0);
  if (!wiiReady || !memcmp(p, "\xff\xff\xff\xff\xff\xff", 6) || !memcmp(p, "\0\0\0\0\0\0", 6)) {
    state = "no data";
    wiiReady = false;
    return;
  }
  state = "connected";
  bool z = !(p[5] & 1), c = !(p[5] & 2);
  int action = z || p[0] < 70 ? -1 : c || p[0] > 185 ? 1 : 0;
  if (action && action != prior) {
    if (action > 0)
      nextCount++;
    else
      previousCount++;
  }
  prior = action;
  report(R"({"x":%u,"y":%u,"c":%u,"z":%u,"next":%u,"back":%u})", p[0], p[1], c, z, nextCount, previousCount);
}

// USB host transport from the Roland Gate. See LICENSE and licenses/.
#include "transports/usb/UsbMidiHost.h"
#include <Bridge.h>
using namespace Bridge;
UsbMidiHost piano;
struct Key {
  uint8_t note, velocity;
};
QueueHandle_t notes;
uint8_t keys[128];
bool connected;
void input(const uint8_t *p, size_t n) {
  if (n < 3 || p[1] >= 128 || p[2] >= 128)
    return;
  uint8_t kind = p[0] & 0xf0;
  if (kind != 0x80 && kind != 0x90 && !(kind == 0xb0 && (p[1] == 123 || p[1] == 120)))
    return;
  Key k{uint8_t(kind == 0xb0 ? 255 : p[1]), uint8_t(kind == 0x90 ? p[2] : 0)};
  xQueueSend(notes, &k, 0);
}
void setup() {
  notes = xQueueCreate(128, sizeof(Key));
  begin(R"HTML(<canvas id=keys width=1040 height=180></canvas><script>
 const ctx=$('keys').getContext('2d');
 function draw(v){ctx.clearRect(0,0,1040,180);
 for(let layer=0;layer<=1;layer++){let pos=0;
 for(let k=21;k<=108;k++){let black=[1,3,6,8,10].includes(k%12);
 if(black==layer){ctx.fillStyle=v[k]?'hsl('+(185-v[k])+',80%,45%)':black?'#182735':'#e3eaed';
 ctx.fillRect(pos*20-(black?6:0),0,black?12:19,black?110:180)}
 if(!black)pos++}}}
 async function play(){try{draw(await(await fetch('/keys')).json())}catch{draw([])}setTimeout(play,75)}play()
 </script>)HTML");
  web.on("/keys", HTTP_GET, [] {
    String response = "[";
    response.reserve(520);
    for (int i = 0; i < 128; i++) {
      if (i)
        response += ',';
      response += String(keys[i]);
    }
    web.sendHeader("Cache-Control", "no-store");
    web.send(200, "application/json", response + "]");
  });
  if (!notes) {
    state = "queue failed";
    return;
  }
  piano.setReceiveCallback(input);
  if (!piano.begin())
    state = "USB unavailable";
}
void loop() {
  poll();
  if (!notes)
    return;
  piano.task();
  if (piano.isConnected() != connected) {
    connected = !connected;
    state = connected ? "connected" : "disconnected";
    memset(keys, 0, sizeof keys);
    if (!connected)
      xQueueReset(notes);
  }
  Key k;
  while (xQueueReceive(notes, &k, 0)) {
    if (k.note == 255)
      memset(keys, 0, sizeof keys);
    else
      keys[k.note] = k.velocity;
    unsigned active = 0;
    for (auto v : keys)
      active += v > 0;
    report(R"({"note":%u,"velocity":%u,"active":%u})", k.note, k.velocity, active);
  }
}

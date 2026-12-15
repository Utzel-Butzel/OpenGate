#include <Peripheral.h>
using namespace Peripheral;
Characteristic *command;
uint32_t heartbeat;
bool legacy;
bool openLunar() {
  const char *serviceId = "49535343-fe7d-4ae5-8fa9-9fafd205e455";
  auto stream = find(serviceId, "49535343-1e4d-4bd9-ba61-23c647249616");
  legacy = !stream;
  if (legacy)
    stream = command = find("1820", "2a80");
  else
    command = find(serviceId, "49535343-8841-43f4-a8d4-ecbe34729bb3");
  if (!command || !subscribe(stream))
    return false;
  heartbeat = millis() + 2000;
  if (!send(command,
            {0xef, 0xdd, 11, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 48, 49, 50, 51, 52, 0x9a, 0x6d}))
    return false;
  delay(100);
  return send(command, {0xef, 0xdd, 12, 9, 0, 1, 1, 2, 2, 5, 3, 4, 0x15, 6});
}
void weigh(Characteristic *, const uint8_t *p, size_t n) {
  if (legacy ? (n != 10 && n != 14) : (n != 13 && n != 17))
    return;
  if (!legacy && (le(p) != 0xddef || p[2] != 12 || p[3] + 5 != n || p[4] != 5))
    return;
  if (n != 10) {
    uint8_t check[2] = {};
    for (size_t i = 3; i < n - 2; i++)
      check[(i - 3) % 2] += p[i];
    if (memcmp(check, p + n - 2, 2))
      return;
  }
  p += legacy ? 2 : 5;
  if (p[4] < 1 || p[4] > 4)
    return;
  double grams = le(p) / pow(10., p[4]);
  report(R"({"weight_g":%.2f})", p[5] & 2 ? -grams : grams);
}
void setup() {
  start(R"HTML(<canvas id=plot width=580 height=170></canvas><script>
  let samples=[],seq=0;window.render=s=>{
    if(s.sequence===seq || s.last.weight_g==null)return;
    seq=s.sequence;samples.push(s.last.weight_g);if(samples.length>120)samples.shift();
    let g=$("plot").getContext("2d"),min=Math.min(0,...samples),max=Math.max(1,...samples);
    g.clearRect(0,0,580,170);g.beginPath();g.strokeStyle="#087562";g.lineWidth=3;
    samples.forEach((v,i)=>g.lineTo(i*4.8,165-160*(v-min)/(max-min)));g.stroke()
  }</script>)HTML");
}
void loop() {
  if (service(openLunar, weigh) && due(heartbeat)) {
    send(command, {0xef, 0xdd, 0, 2, 0, 2, 0});
    heartbeat = millis() + 2000;
  }
}

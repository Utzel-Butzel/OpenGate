#include <PrintSession.h>
using namespace PrintSession;
Event answer;
bool openPrinter() {
  token = "";
  output = find("e7810a71-73ae-499d-8c15-faa9aef0c3f2", "bef8d6c9-9c21-4c9e-b632-bd58c1009f9f");
  return subscribe(output);
}
bool ack(uint8_t expected) {
  uint32_t timeout = millis() + 4000;
  while (!due(timeout) && online()) {
    if (!xQueueReceive(received, &answer, pdMS_TO_TICKS(40)))
      continue;
    auto p = answer.bytes;
    if (answer.size < 8 || le(p) != 0x5555 || p[2] != expected || p[3] + 7 != answer.size ||
        le(p + answer.size - 2) != 0xaaaa)
      continue;
    uint8_t sum = 0;
    for (size_t i = 2; i < answer.size - 2; i++)
      sum ^= p[i];
    if (!sum)
      return true;
  }
  return false;
}
bool packet(uint8_t cmd, const uint8_t *data, size_t size) {
  uint8_t frame[54] = {85, 85, cmd, uint8_t(size)};
  if (size > 47)
    return false;
  memcpy(frame + 4, data, size);
  for (unsigned i = 2; i < 4 + size; i++)
    frame[4 + size] ^= frame[i];
  frame[5 + size] = frame[6 + size] = 170;
  return transfer(frame, 7 + size);
}
bool ask(uint8_t cmd, std::initializer_list<uint8_t> v, uint8_t expected) {
  return packet(cmd, v.begin(), v.size()) && ack(expected);
}
bool prepare() {
  const uint8_t connect[] = {3, 85, 85, 193, 1, 1, 193, 170, 170};
  if (!transfer(connect, 9) || !ack(0xc2) || !ask(0xa5, {1}, 0xb5))
    return false;
  for (uint8_t sub : {8, 11, 13, 10, 7, 3, 12, 9})
    if (!ask(0x40, {sub}, 0x40 + sub))
      return false;
  return ask(0xdc, {4}, 0xd9) && ask(0x21, {3}, 0x31) && ask(0x23, {1}, 0x33) &&
         ask(1, {0, 1, 0, 0, 0, 0, 0}, 2) && ask(3, {1}, 4) && ask(0x13, {0, 240, 1, 64, 0, 1}, 0x14);
}
bool rows() {
  for (unsigned i = 0; i < 20; i++) {
    unsigned row = offset / 40 + i, black = 0;
    auto data = block + 40 * i;
    for (unsigned j = 0; j < 40; j++)
      black += __builtin_popcount(data[j]);
    uint8_t line[46] = {0, uint8_t(row), 0, uint8_t(black), uint8_t(black >> 8), 1};
    if (!black) {
      line[2] = 1;
      if (!packet(0x84, line, 3))
        return false;
    } else {
      memcpy(line + 6, data, 40);
      if (!packet(0x85, line, 46))
        return false;
    }
  }
  return true;
}
bool finishLabel() {
  if (!ask(0xe3, {1}, 0xe4))
    return false;
  uint32_t end = millis() + 25000;
  while (!due(end)) {
    delay(350);
    if (!ask(0xa3, {1}, 0xb3))
      return false;
    if (answer.bytes[3] >= 2 && be(answer.bytes + 4) >= 1)
      return ask(0xf3, {1}, 0xf4);
  }
  return false;
}
void setup() {
  static String page = String(uploader) + R"HTML(
<p>40 × 30 mm gap labels</p><input id=label maxlength=36 value="OpenGate">
<button id=print onclick="printLabel()">Print label</button><br>
<canvas id=preview width=320 height=240></canvas>
<script>
function draw(){
 let g=$("preview").getContext("2d");g.fillStyle='white';g.fillRect(0,0,320,240);
 g.fillStyle='black';g.textAlign='center';g.font='bold 54px sans-serif';g.fillText($('label').value,160,140,292);
 return g.getImageData(0,0,320,240).data
}
$('label').oninput=draw;draw();
function printLabel(){
 let d=draw(),a=new Uint8Array(9600);for(let i=0;i<76800;i++)if(d[i*4]<128)a[i>>3]|=128>>(i%8);
 upload(a,800)
}
</script>)HTML";
  start(page.c_str());
  routes(800, 9600, 9600, prepare, rows, finishLabel);
}
void loop() { service(openPrinter); }

#include "Printer.h"
#include <Bridge.h>
#include <soc/gpio_struct.h>
using namespace Bridge;
Printer device;
uint8_t bitmap[70 + 80 * 192];
size_t photoSize;
uint8_t incoming, outgoing, bitCount;
uint32_t lastEdge;
void IRAM_ATTR clockEdge() {
  uint32_t now = micros();
  if (now - lastEdge > 100000) {
    bitCount = incoming = outgoing = device.phase = 0;
  }
  lastEdge = now;
  if (GPIO.in & (1 << 6)) {
    incoming = uint8_t(incoming << 1) | ((GPIO.in >> 4) & 1);
    if (++bitCount == 8) {
      outgoing = device.exchange(incoming);
      bitCount = 0;
      incoming = 0;
    }
  } else {
    if (outgoing & 128)
      GPIO.out_w1ts = 1 << 5;
    else
      GPIO.out_w1tc = 1 << 5;
    outgoing <<= 1;
  }
}
void number(int offset, uint32_t v) { memcpy(bitmap + offset, &v, 4); }
void capture() {
  unsigned rows = device.available / 320 * 8;
  photoSize = 70 + 80 * rows;
  bitmap[0] = 'B';
  bitmap[1] = 'M';
  number(2, photoSize);
  number(10, 70);
  number(14, 40);
  number(18, 160);
  number(22, rows);
  number(26, 1 | (4 << 16));
  number(34, 80 * rows);
  number(46, 4);
  for (int i = 0; i < 4; i++)
    number(54 + 4 * i, (3 - i) * 0x555555);
  for (unsigned y = 0; y < rows; y++) {
    for (unsigned x = 0; x < 160; x += 2) {
      uint8_t b = 0;
      for (unsigned i = 0; i < 2; i++)
        b = (b << 4) | device.pixel(x + i, y);
      bitmap[70 + 80 * (rows - 1 - y) + x / 2] = b;
    }
  }
  device.available = 0;
  state = "image ready";
  report(R"({"width":160,"height":%u})", rows);
}
void setup() {
  pinMode(4, INPUT);
  pinMode(5, OUTPUT);
  digitalWrite(5, LOW);
  pinMode(6, INPUT_PULLUP);
  begin(R"HTML(<img id=image hidden style="width:100%;image-rendering:pixelated">
 <p><a download href="/photo.bmp">Save last print</a></p>
 <script>let current=0;window.render=s=>{if(s.sequence&&current!=s.sequence){
 current=s.sequence;$('image').hidden=false;$('image').src='/photo.bmp?v='+current}}</script>)HTML");
  web.on("/photo.bmp", HTTP_GET, [] {
    if (!photoSize)
      return reply(404, "No image");
    web.sendHeader("Cache-Control", "no-store");
    web.setContentLength(photoSize);
    web.send(200, "image/bmp", "");
    web.client().write(bitmap, photoSize);
  });
  attachInterrupt(6, clockEdge, CHANGE);
}
void loop() {
  if (device.available)
    capture();
  poll();
}

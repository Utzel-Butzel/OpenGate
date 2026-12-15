#include <DeviceOptions.h>
#include <WiFiUdp.h>
#include <driver/uart.h>
using namespace Bridge;
WiFiUDP udp;
bool started;
uint8_t frame[513], packet[530];
uint32_t nextFrame;
void rgb(uint8_t r, uint8_t g, uint8_t b, const char *source) {
  frame[1] = r;
  frame[2] = g;
  frame[3] = b;
  state = source;
  report(R"({"red":%u,"green":%u,"blue":%u})", r, g, b);
}
void setup() {
  begin(
      R"HTML(<input type=color id=rgb value="#225599"><button onclick="applyColor($('rgb').value)">Apply</button>
 <button onclick="localStorage.scene=$('rgb').value">Save scene</button>
 <button onclick="applyColor(localStorage.scene||'#000000')">Recall</button>
 <button onclick="applyColor('#000000')">Blackout</button>
 <script>function applyColor(c){$('rgb').value=c;post('/rgb',new URLSearchParams({red:parseInt(c.slice(1,3),16),green:parseInt(c.slice(3,5),16),blue:parseInt(c.slice(5,7),16)}))}</script>)HTML");
  Serial1.begin(250000, SERIAL_8N2, 4, 5);
  rgb(0, 0, 0, "manual");
  web.on("/rgb", HTTP_POST, [] {
    if (!allowed())
      return;
    int r, g, b;
    if (!Options::number("red", 0, 255, r) || !Options::number("green", 0, 255, g) ||
        !Options::number("blue", 0, 255, b))
      return reply(400, "RGB must be 0 to 255");
    rgb(r, g, b, "manual");
    reply(200, "Applied");
  });
}
void loop() {
  poll();
  if (!WiFi.isConnected() && started) {
    udp.stop();
    started = false;
  }
  if (WiFi.isConnected() && !started)
    started = udp.begin(6454);
  if (started) {
    int n = udp.parsePacket();
    if (n > 0) {
      if (n >= 22 && n <= sizeof packet && udp.read(packet, n) == n &&
          !memcmp(packet, "Art-Net\0\x00\x50", 10) && be(packet + 10) >= 14 && le(packet + 14) == 0 &&
          be(packet + 16) == n - 18 && !(n & 1))
        rgb(packet[18], packet[19], packet[20], "Art-Net");
      else
        udp.flush();
    }
  }
  if (!due(nextFrame))
    return;
  nextFrame = millis() + 33;
  // A zero byte at 80 kbaud holds the line low for 112.5 us, then two stop bits.
  Serial1.flush();
  uart_set_baudrate(UART_NUM_1, 80000);
  Serial1.write(uint8_t(0));
  Serial1.flush();
  uart_set_baudrate(UART_NUM_1, 250000);
  Serial1.write(frame, sizeof frame);
}

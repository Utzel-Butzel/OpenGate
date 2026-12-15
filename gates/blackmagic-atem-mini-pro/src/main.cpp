#include <DeviceOptions.h>
#include <WiFiUdp.h>
using namespace Bridge;
using Options::address;
WiFiUDP udp;
int camera;
uint16_t session, packetId;
uint32_t deadline;
bool bound, handshake;
uint8_t buf[1500];
void display(const char *label, bool red = false, bool green = false) {
  digitalWrite(4, red);
  digitalWrite(5, green && !red);
  state = label;
  report(R"({"camera":%d,"live":%s,"preview":%s})", camera, red ? "true" : "false", green ? "true" : "false");
}
void transmit(const uint8_t *p, size_t n) {
  udp.beginPacket(address, 9910);
  udp.write(p, n);
  udp.endPacket();
}
void receiveTally(const uint8_t *p, size_t n) {
  for (size_t pos = 12; pos + 8 <= n;) {
    const uint8_t *cmd = p + pos;
    size_t len = be(cmd);
    if (len < 8 || len > n - pos)
      return;
    // TlSr is keyed by source ID. TlIn uses a 1-based input index.
    if (len >= 10) {
      unsigned count = be(cmd + 8);
      if (!memcmp(cmd + 4, "TlSr", 4) && count <= (len - 10) / 3) {
        for (unsigned i = 0; i < count; i++)
          if (be(cmd + 10 + 3 * i) == camera) {
            auto f = cmd[12 + 3 * i];
            display("connected", f & 1, f & 2);
          }
      }
      if (!memcmp(cmd + 4, "TlIn", 4) && count <= len - 10 && camera <= count) {
        auto f = cmd[9 + camera];
        display("connected", f & 1, f & 2);
      }
    }
    pos += len;
  }
}
void setup() {
  pinMode(4, OUTPUT);
  pinMode(5, OUTPUT);
  Options::network(R"HTML(<p><input id=cam type=number min=1 max=4 value=1>
 <button onclick="post('/camera',new URLSearchParams({input:$('cam').value}))">Watch input</button></p><h1 id=light></h1>
 <script>window.render=s=>{const el=$('light'),v=s.last,ok=s.state=='connected';el.textContent=ok?'CAM '+v.camera+' · '+(v.live?'LIVE':v.preview?'PREVIEW':'OFF'):s.state;el.style.color=ok&&v.live?'#d22':ok&&v.preview?'green':'#555'}</script>)HTML",
                   "og-atem");
  camera = prefs.getInt("camera", 1);
  web.on("/camera", HTTP_POST, [] {
    if (!allowed())
      return;
    int v;
    if (!Options::number("input", 1, 4, v))
      return reply(400, "Input must be 1 to 4");
    camera = v;
    prefs.putInt("camera", v);
    deadline = millis();
    display("waiting");
    reply(200, "Saved");
  });
}
void loop() {
  poll();
  if (!target.length())
    return;
  if (!WiFi.isConnected()) {
    if (bound) {
      udp.stop();
      bound = false;
      session = 0;
      display("offline");
    }
    return;
  }
  if (!bound) {
    bound = udp.begin(9910);
    if (!bound)
      return;
    deadline = millis();
  }
  if (due(deadline)) {
    display("waiting");
    session = 0;
    deadline = millis() + 3500;
    const uint8_t hello[20] = {0x10, 20, 0x53, 0xab, 0, 0, 0, 0, 0, 0x3a, 0, 0, 1};
    transmit(hello, sizeof hello);
  }
  int n = udp.parsePacket();
  if (n <= 0)
    return;
  if (udp.remoteIP() != address || udp.remotePort() != 9910 || n < 12 || n > sizeof buf) {
    udp.flush();
    return;
  }
  if (udp.read(buf, n) != n || (be(buf) & 2047) != n)
    return;
  unsigned flags = buf[0] >> 3;
  uint16_t seq = be(buf + 10);
  if (flags & 2) {
    handshake = true;
    session = be(buf + 2);
    packetId = seq;
  } else {
    // The switcher can assign the final session ID on its first data packet.
    if (handshake && session && (flags & 1)) {
      session = be(buf + 2);
      handshake = false;
    }
    if (!session || session != be(buf + 2) || !(flags & 1))
      return;
    if (seq == ((packetId + 1) & 0x7fff)) {
      packetId = seq;
      receiveTally(buf, n);
    } else if (seq != packetId) {
      deadline = millis();
      return;
    }
  }
  deadline = millis() + 3500;
  uint8_t ack[12] = {0x80, 12, buf[2], buf[3], buf[10], buf[11]};
  transmit(ack, 12);
}

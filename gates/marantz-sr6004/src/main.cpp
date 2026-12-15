#include <Bridge.h>
using namespace Bridge;
String line, volume, source;
uint32_t nextTx;
bool askVolume;
void setup() {
  Serial1.begin(9600, SERIAL_8N1, 4, 5);
  begin(R"HTML(<h2 id=receiver></h2>
 <script>window.render=s=>{$('receiver').textContent=s.sequence&&s.age_s<7?'Input '+(s.last.source||'—')+' · Volume '+(s.last.volume||'—'):'Waiting for receiver'}</script>
 <p><button onclick="act('down')">Volume −</button>
 <button onclick="act('up')">Volume +</button></p>
 <select id=input><option value=1>TV</option><option value=2>DVD</option><option value=C>CD</option><option value=F>Tuner</option></select>
 <button onclick="act()">Select input</button>
 <script>function act(action){post('/receiver',new URLSearchParams(action?{action}:{source:$('input').value}))}</script>)HTML");
  web.on("/receiver", HTTP_POST, [] {
    if (!allowed())
      return;
    String a = web.arg("action"), s = web.arg("source");
    if (!sequence || millis() - updated > 7000)
      return reply(503, "No recent receiver response");
    if (!due(nextTx - 850))
      return reply(429, "Wait between commands");
    if (s.length() == 1 && strchr("12CF", s[0]) && !a.length())
      Serial1.printf("@SRC:%c\r", s[0]);
    else if (!s.length() && (a == "up" || a == "down"))
      Serial1.print(a == "up" ? "@VOL:1\r" : "@VOL:2\r");
    else
      return reply(400, "Use up, down or input 1, 2, C, F");
    nextTx = millis() + 1200;
    reply(202, "Sent");
  });
}
void loop() {
  poll();
  if (due(nextTx)) {
    Serial1.print(askVolume ? "@VOL:?\r" : "@SRC:?\r");
    askVolume = !askVolume;
    nextTx = millis() + 1200;
  }
  while (Serial1.available()) {
    char c = Serial1.read();
    if (c == '@') {
      line = "@";
      continue;
    }
    if (c == '\r') {
      if (line.length() > 5 && line.length() < 12) {
        if (line.startsWith("@VOL:"))
          volume = line.substring(5);
        else if (line.startsWith("@SRC:"))
          source = line.substring(5);
        else {
          line = "";
          continue;
        }
        report(R"({"source":"%s","volume":"%s"})", source.c_str(), volume.c_str());
        state = "connected";
      }
      line = "";
    } else if (line.length() && line.length() < 12 && (isalnum((unsigned char)c) || strchr(":+- .", c)))
      line += c;
    else
      line = "";
  }
  if (sequence && millis() - updated > 7000)
    state = "no response";
}

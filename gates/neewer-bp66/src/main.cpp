#include <Arduino.h>
#include <GateImprov.h>
#include <WebServer.h>
#include <WiFi.h>

namespace {
WebServer server(80);
const char *headers[] = {"X-OpenGate"};
const char *actions[] = {"toggle", "up", "down"};
const uint8_t pins[2][3] = {{4, 5, 6}, {7, 8, 9}};

const char page[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>BP66 · OpenGate</title>
<style>
*{box-sizing:border-box}body{margin:0 auto;padding:10vh 20px;max-width:550px;background:#17191b;color:#faf8f3;font:16px/1.5 system-ui}
small{color:#ffd08c;letter-spacing:.14em}h1{font-size:2rem;margin:.25em 0}h2{font-size:1.05rem;margin:0 0 14px}
section{padding:20px;margin:18px 0;border-radius:20px;background:#292c30}div{display:grid;grid-template-columns:1.5fr 1fr 1fr;gap:8px}
button{color:inherit;background:#404449;border:0;border-radius:12px;padding:15px 4px;cursor:pointer;font:600 1rem system-ui}
button:first-child{background:#ffcf88;color:#23190b}button:active{transform:scale(.97)}button:disabled{opacity:.55}
p{color:#c6c8cc}output{color:#ffcf88}code{overflow-wrap:anywhere}
</style><main><small>OPENGATE / LIGHTING</small><h1>NEEWER BP66</h1>
<p>Each tap presses one button. The panels do not report their current settings.</p>
<output aria-live="polite">Ready for a button press</output>
<script>
const statusLine=document.querySelector('output');
for(const panel of ['A','B']){
  const section=document.createElement('section');
  section.innerHTML='<h2>Panel '+panel+'</h2><div></div>';
  document.querySelector('main').append(section);
  for(const [action,label] of [['toggle','Power ↻'],['down','− Dim'],['up','+ Bright']]){
    const button=document.createElement('button');
    button.textContent=label;
    button.onclick=async()=>{
      const buttons=document.querySelectorAll('button');
      buttons.forEach(b=>b.disabled=true);
      statusLine.textContent='Sending press…';
      try {
        const r=await fetch('/api/'+panel.toLowerCase()+'/'+action,{method:'POST',headers:{'X-OpenGate':'1'},signal:AbortSignal.timeout(3500)});
        if(!r.ok) throw Error();
        statusLine.textContent='Panel '+panel+' · '+label+' pulse sent';
      } catch { statusLine.textContent='No confirmation. Check the light before retrying.' }
      finally { buttons.forEach(b=>b.disabled=false); }
    };
    section.lastChild.append(button);
  }
}
</script>
<details><summary>Local API</summary><p><code>POST /api/a/up</code> with <code>X-OpenGate: 1</code>. Choose a or b and toggle, up or down.</p></details>
</main></html>)HTML";

void press(uint8_t pin) {
  if (server.header("X-OpenGate") != "1") {
    server.send(403, "application/json", "{\"error\":\"Expected X-OpenGate: 1\"}");
    return;
  }
  // Serialize presses. No network or USB work during contact closure.
  digitalWrite(pin, HIGH);
  delay(150);
  digitalWrite(pin, LOW);
  delay(80);
  server.send(200, "application/json", "{\"pulseMs\":150}");
}
}

void setup() {
  for (int panel = 0; panel < 2; ++panel) {
    for (int action = 0; action < 3; ++action) {
      uint8_t pin = pins[panel][action];
      pinMode(pin, OUTPUT);
      digitalWrite(pin, LOW);
      String path = String(panel ? "/api/b/" : "/api/a/") + actions[action];
      server.on(path, HTTP_POST, [pin]() { press(pin); });
    }
  }
  Serial.begin(115200);
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  GateImprov::begin(nullptr, true, false, true);
  server.collectHeaders(headers, 1);
  server.on("/", HTTP_GET, []() {
    server.sendHeader("X-Frame-Options", "DENY");
    server.send_P(200, "text/html; charset=utf-8", page);
  });
  server.begin();
}

void loop() {
  GateImprov::poll();
  server.handleClient();
  delay(2);
}

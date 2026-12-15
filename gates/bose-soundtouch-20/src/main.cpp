#include <DeviceOptions.h>
#include <HTTPClient.h>
using namespace Bridge;
uint32_t at;
int current = -1;
String tag(const String &xml, const char *name) {
  String a = String("<") + name + ">", b = String("</") + name + ">";
  int i = xml.indexOf(a);
  if (i < 0)
    return "";
  i += a.length();
  int j = xml.indexOf(b, i);
  if (j < i || j - i > 200)
    return "";
  String v = xml.substring(i, j);
  v.replace("&amp;", "&");
  v.replace("&apos;", "'");
  v.replace("&quot;", "\"");
  for (unsigned k = 0; k < v.length(); k++)
    if (uint8_t(v[k]) < 32 || v[k] == '"' || v[k] == '\\')
      v[k] = ' ';
  return v;
}
String request(const char *path, int volume = -1) {
  if (!target.length() || !WiFi.isConnected())
    return "";
  WiFiClient tcp;
  HTTPClient http;
  http.setTimeout(1100);
  http.setConnectTimeout(700);
  if (!http.begin(tcp, "http://" + target + ":8090/" + path))
    return "";
  int code;
  if (volume < 0)
    code = http.GET();
  else {
    http.addHeader("Content-Type", "application/xml");
    code = http.POST(String("<volume>") + volume + "</volume>");
  }
  String data;
  if (code == 200 && http.getSize() < 12288)
    data = volume < 0 ? http.getString() : String("sent");
  http.end();
  return data;
}
bool changeVolume(int v) {
  if (!request("volume", v).length())
    return false;
  current = v;
  at = millis() + 350;
  return true;
}
void setup() {
  Options::network(R"HTML(<h2 id=track></h2>
 <input type=range id=vol min=0 max=100 value=0 onchange="post('/volume',new URLSearchParams({value:this.value}))">
 <script>window.render=s=>{let v=s.last;$('track').textContent=s.state=='connected'?[v.artist,v.title].filter(Boolean).join(' · ')||'No title':s.state;if(v.volume!=null&&document.activeElement!=$('vol'))$('vol').value=v.volume}</script>)HTML",
                   "og-bose");
  pinMode(4, INPUT_PULLUP);
  pinMode(5, INPUT_PULLUP);
  web.on("/volume", HTTP_POST, [] {
    if (!allowed())
      return;
    int v;
    if (!Options::number("value", 0, 100, v))
      return reply(400, "Expected 0 to 100");
    if (!changeVolume(v))
      return reply(503, "Speaker unavailable");
    reply(200, "Sent");
  });
}
void loop() {
  poll();
  if (!target.length())
    return;
  static bool old = true;
  static uint32_t debounce;
  bool clk = digitalRead(4);
  if (old && !clk && due(debounce) && current >= 0) {
    debounce = millis() + 60;
    changeVolume(constrain(current + (digitalRead(5) ? 1 : -1), 0, 100));
  }
  old = clk;
  if (!due(at))
    return;
  at = millis() + 3500;
  String v = tag(request("volume"), "actualvolume");
  if (String(v.toInt()) != v || v.toInt() < 0 || v.toInt() > 100) {
    state = "offline";
    current = -1;
    return;
  }
  current = v.toInt();
  String xml = request("now_playing");
  String title = tag(xml, "track");
  if (!title.length())
    title = tag(xml, "stationName");
  String artist = tag(xml, "artist");
  if (artist.length() > 100)
    artist = "";
  state = "connected";
  report(R"({"title":"%s","artist":"%s","volume":%d})", title.c_str(), artist.c_str(), current);
}

#include <PrintSession.h>
#include <qrcode.h>
using namespace PrintSession;
String qrBits, ui;
uint8_t raster[9600];
void modules(esp_qrcode_handle_t code) {
  int size = esp_qrcode_get_size(code);
  qrBits = "";
  qrBits.reserve(size * size);
  for (int y = 0; y < size; y++)
    for (int x = 0; x < size; x++)
      qrBits += esp_qrcode_get_module(code, x, y) ? '1' : '0';
}
bool printer() {
  token = "";
  output = find("0000ff00-0000-1000-8000-00805f9b34fb", "0000ff02-0000-1000-8000-00805f9b34fb");
  return output && (output->canWrite() || output->canWriteNoResponse());
}
bool printRaster() {
  const uint8_t speed[] = {27, 78, 13, 5}, heat[] = {27, 78, 4, 10}, media[] = {31, 17, 10},
                header[] = {29, 118, 48, 0, 40, 0, 240, 0}, footer[] = {31, 240, 5, 0, 31, 240, 3, 0};
  if (!transfer(speed, 4))
    return false;
  delay(30);
  if (!transfer(heat, 4))
    return false;
  delay(30);
  if (!transfer(media, 3))
    return false;
  delay(30);
  if (!transfer(header, 8))
    return false;
  for (size_t i = 0; i < sizeof raster; i += 128) {
    if (!transfer(raster + i, 128))
      return false;
    delay(20);
  }
  return transfer(footer, sizeof footer);
}
void setup() {
  ui = String(uploader) + R"HTML(
 <p>40 × 30 mm gap label</p><input id=item maxlength=32 value="PART-0042">
 <button onclick="preview()">Preview</button><p><canvas id=label width=320 height=240 style="border:1px solid"></canvas></p>
 <button id=print disabled>Print one label</button>
 <script>
 const ctx=$("label").getContext("2d");let rendered="";
 $("item").oninput=()=>$("print").disabled=true;
 async function preview(){
 const v=$("item").value;$("print").disabled=true;
 const r=await fetch("/qr",{method:"POST",headers:{"X-OpenGate":"1"},body:new URLSearchParams({text:v})});
 if(!r.ok){$("msg").textContent="Enter a short item code";return}
 const bits=await r.text(),n=Math.sqrt(bits.length),m=Math.floor(192/(n+8)),x0=Math.floor((320-n*m)/2),y0=Math.floor((198-n*m)/2);
 if(v!==$("item").value)return;
 ctx.fillStyle="white";ctx.fillRect(0,0,320,240);ctx.fillStyle="black";
 for(let i=0;i<bits.length;i++)if(bits[i]=="1")ctx.fillRect(x0+(i%n)*m,y0+Math.floor(i/n)*m,m,m);
 ctx.font="bold 26px sans-serif";ctx.textAlign="center";ctx.fillText(v,160,222,295);
 rendered=v;$("print").disabled=false}
 $("print").onclick=()=>{if(rendered!==$("item").value)return;
 const image=ctx.getImageData(0,0,320,240).data,bytes=new Uint8Array(9600);
 for(let i=0;i<320*240;i++)if(image[4*i]<128)bytes[i>>3]|=128>>(i%8);
 upload(bytes,800)};preview()
 </script>)HTML";
  start(ui.c_str());
  web.on("/qr", HTTP_POST, [] {
    if (!allowed())
      return;
    String text = web.arg("text");
    auto cfg = ESP_QRCODE_CONFIG_DEFAULT();
    cfg.display_func = modules;
    cfg.max_qrcode_version = 3;
    if (!text.length() || text.length() > 32 || esp_qrcode_generate(&cfg, text.c_str()) != ESP_OK)
      return reply(400, "Invalid code");
    web.send(200, "text/plain", qrBits);
  });
  web.on("/begin", HTTP_POST, [] {
    if (!allowed())
      return;
    if (!online())
      return reply(503, "Offline");
    if (!due(deadline) && token.length())
      return reply(409, "Busy");
    if (web.arg("size") != "9600")
      return reply(400, "Expected 9600 bytes");
    token = String(esp_random(), HEX) + String(esp_random(), HEX);
    offset = 0;
    deadline = millis() + 30000;
    reply(200, token.c_str());
  });
  web.on("/chunk", HTTP_POST, [] {
    if (!allowed())
      return;
    String h = web.arg("hex");
    if (!matches() || String(offset) != web.arg("offset") || offset >= sizeof raster || h.length() != 1600)
      return reply(409, "Unexpected chunk");
    for (size_t i = 0; i < h.length(); i++) {
      char c = tolower((unsigned char)h[i]);
      if (!isxdigit(c))
        return reply(400, "Expected hex");
      auto &b = raster[offset + i / 2];
      b = (i % 2 ? b * 16 : 0) + (c <= '9' ? c - '0' : c - 'a' + 10);
    }
    offset += 800;
    deadline = millis() + 30000;
    reply(200, "Buffered");
  });
  web.on("/finish", HTTP_POST, [] {
    if (!allowed())
      return;
    if (!matches() || offset != sizeof raster)
      return reply(409, "Incomplete");
    token = "";
    if (!printRaster())
      return reply(502, "Interrupted. Check printer");
    report(R"({"sent_bytes":9600})");
    reply(200, "Sent. Check output before retrying");
  });
}
void loop() { service(printer); }

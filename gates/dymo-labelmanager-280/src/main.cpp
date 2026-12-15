#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <OpenGateBase.h>
#include <PrinterNetwork.h>
#include <RawUsbPrinter.h>
#include <qrcode.h>
void reply(int status, const char *message) {
  OpenGateBase::server().send(status, "application/json", String("{\"result\":\"") + message + "\"}");
}
constexpr RawUsbPrinter::Model models[] = {{0x0922, 0x1005, "LabelManager 280", true, 0},
                                           {0x0922, 0x1006, "LabelManager 280", true, 0}};
uint8_t columns[384][8];
void qr(esp_qrcode_handle_t code) {
  int size = esp_qrcode_get_size(code);
  for (int x = 0; x < size; x++)
    for (int y = 0; y < size; y++)
      if (esp_qrcode_get_module(code, x, y)) {
        for (int i = 0; i < 2; i++)
          for (int j = 0; j < 2; j++) {
            int row = 32 - size + 2 * y + j;
            columns[192 - size + 2 * x + i][row / 8] |= 128 >> (row % 8);
          }
      }
}
bool printTape() {
  RawUsbPrinter::reserveForRaster(true);
  uint8_t setup[] = {27, 'C', 0, 27, 'B', 0, 27, 'D', 8};
  bool ok = RawUsbPrinter::writeRaster(setup, sizeof setup);
  for (unsigned i = 0; ok && i < 384; i++) {
    uint8_t line[9] = {22};
    memcpy(line + 1, columns[i], 8);
    ok = RawUsbPrinter::writeRaster(line, 9);
    if ((i + 1) % 64 == 0)
      ok = ok && RawUsbPrinter::flushRaster();
  }
  RawUsbPrinter::reserveForRaster(false);
  return ok;
}
void setup() {
  PrinterNetwork::begin(GATE_NAME, "OpenGate-DYMO", "print-local", R"HTML(
<p id=msg></p>
<script>
const $=id=>document.getElementById(id);
async function post(path,body) {
 try {
  let res=await fetch(path,{method:"POST",headers:{"X-OpenGate":"1"},body});
  $("msg").textContent=(await res.json()).result
 } catch { $("msg").textContent="Check the printer before retrying." }
}
</script>
<input id=label maxlength=48 placeholder="Label or short URL">
<button onclick="printText()">Print text</button>
<button onclick="post('/print',new URLSearchParams({qr:$('label').value}))">Print QR</button>
<canvas id=tape width=384 height=64></canvas>
<script>function printText(){
 const g=$("tape").getContext("2d");g.fillStyle="white";g.fillRect(0,0,384,64);
 g.fillStyle="black";g.font="bold 44px sans-serif";g.textAlign="center";g.fillText($("label").value,192,48,256);
 let p=g.getImageData(0,0,384,64).data,hex="";
 for(let x=0;x<384;x++)for(let y=0;y<64;y+=8){
 let b=0;for(let i=0;i<8;i++)b=b*2+(p[4*((y+i)*384+x)]<128);
 hex+=b.toString(16).padStart(2,"0")}
 post("/print",new URLSearchParams({hex}))
}</script>)HTML");
  RawUsbPrinter::beginModels(models, 2);
  PrinterNetwork::offerHttpPrint();
  const char *headers[] = {"X-OpenGate"};
  OpenGateBase::server().collectHeaders(headers, 1);
  OpenGateBase::server().on("/print", HTTP_POST, [] {
    auto &web = OpenGateBase::server();
    if (web.header("X-OpenGate") != "1")
      return reply(403, "Missing X-OpenGate header");
    if (!RawUsbPrinter::availableForJob())
      return reply(503, "Printer unavailable");
    memset(columns, 0, sizeof columns);
    if (web.hasArg("qr")) {
      auto cfg = ESP_QRCODE_CONFIG_DEFAULT();
      cfg.display_func = qr;
      cfg.max_qrcode_version = 2;
      if (!web.arg("qr").length() || esp_qrcode_generate(&cfg, web.arg("qr").c_str()) != ESP_OK)
        return reply(400, "Use a short QR value");
    } else {
      auto hex = web.arg("hex");
      if (hex.length() != sizeof(columns) * 2)
        return reply(400, "Expected 384 x 64 dots");
      auto p = reinterpret_cast<uint8_t *>(columns);
      for (unsigned i = 0; i < hex.length(); i++) {
        int v = tolower(hex[i]);
        if (!isxdigit(v))
          return reply(400, "Invalid hex");
        p[i / 2] = (p[i / 2] << 4) | (v <= '9' ? v - '0' : v - 'a' + 10);
      }
    }
    if (!printTape())
      return reply(502, "Transfer failed");
    reply(200, "Sent. Use the manual cutter");
  });
}
void loop() { PrinterNetwork::poll(); }

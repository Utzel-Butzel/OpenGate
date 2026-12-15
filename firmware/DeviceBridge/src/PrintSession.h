#pragma once
#include "Peripheral.h"
namespace PrintSession {
using namespace Peripheral;
inline Characteristic *output;
inline uint32_t deadline, total, offset;
inline String token;
inline uint8_t block[1808];
inline bool transfer(const uint8_t *p, size_t n) {
  while (n) {
    if (!online() || client->getMTU() < 23)
      return false;
    size_t count = std::min(n, size_t(client->getMTU() - 3));
    if (!send(output, p, count))
      return false;
    p += count;
    n -= count;
    delay(12);
  }
  return true;
}
inline const char *uploader = R"HTML(
<script>
async function upload(data,step){
  const button=$('print');button.disabled=true;
  try {
    let r=await fetch('/begin',{method:'POST',headers:{'X-OpenGate':'1'},body:new URLSearchParams({size:data.length})});
    const {result}=await r.json(); if(!r.ok){$('msg').textContent=result;return}
    for(let i=0;i<data.length;i+=step){
      const hex=Array.from(data.subarray(i,i+step),v=>v.toString(16).padStart(2,'0')).join('');
      if(!await post('/chunk',new URLSearchParams({token:result,offset:i,hex})))return
      $('msg').textContent=Math.round(100*Math.min(i+step,data.length)/data.length)+'% sent'
    }
    await post('/finish',new URLSearchParams({token:result}))
  }catch{$('msg').textContent='Transfer interrupted. Check printer.'}
  finally{button.disabled=false}
}
</script>)HTML";
inline bool matches() { return online() && token.length() && web.arg("token") == token && !due(deadline); }
inline void routes(size_t stride, size_t minimum, size_t maximum, bool (*beginJob)(), bool (*writeBlock)(),
                   bool (*finishJob)()) {
  web.on("/begin", HTTP_POST, [=] {
    if (!allowed())
      return;
    if (!online())
      return reply(503, "Printer unavailable");
    if (token.length() && !due(deadline))
      return reply(409, "Printer busy");
    long size = web.arg("size").toInt();
    if (size < 0 || size < minimum || size > maximum || web.arg("size") != String(size))
      return reply(400, "Invalid size");
    total = size;
    offset = 0;
    token = "";
    xQueueReset(received);
    if (!beginJob())
      return reply(502, "Printer setup failed");
    token = String(esp_random(), HEX) + String(esp_random(), HEX);
    deadline = millis() + 30000;
    reply(200, token.c_str());
  });
  web.on("/chunk", HTTP_POST, [=] {
    if (!allowed())
      return;
    if (!matches() || String(offset) != web.arg("offset") || offset >= total)
      return reply(409, "Unexpected block");
    size_t count = std::min(stride, size_t(total - offset));
    String hex = web.arg("hex");
    if (hex.length() != 2 * count)
      return reply(400, "Invalid length");
    memset(block, 0, sizeof block);
    for (unsigned i = 0; i < hex.length(); ++i) {
      auto c = tolower((unsigned char)hex[i]);
      if (!isxdigit(c))
        return reply(400, "Invalid hex");
      block[i / 2] = block[i / 2] * 16 + (c <= '9' ? c - '0' : c - 'a' + 10);
    }
    if (!writeBlock()) {
      token = "";
      return reply(502, "Transfer failed");
    }
    offset += count;
    deadline = millis() + 30000;
    reply(200, "Received");
  });
  web.on("/finish", HTTP_POST, [=] {
    if (!allowed())
      return;
    if (!matches() || offset != total)
      return reply(409, "Incomplete job");
    token = "";
    if (!finishJob())
      return reply(502, "No confirmation. Check printer before retrying");
    report(R"({"sent_bytes":%lu})", total);
    reply(200, "Print command acknowledged");
  });
}
} // namespace PrintSession

#include <PrintSession.h>
using namespace PrintSession;
bool openPrinter() {
  token = "";
  const char *serviceId = "70954782-2d83-473d-9e5f-81e1d02d5273";
  output = find(serviceId, "70954783-2d83-473d-9e5f-81e1d02d5273");
  return output && subscribe(find(serviceId, "70954784-2d83-473d-9e5f-81e1d02d5273"));
}
void big32(uint8_t *p, uint32_t v) {
  for (unsigned i = 0; i < 4; i++)
    p[i] = v >> (24 - 8 * i);
}
bool command(uint16_t op) {
  static uint8_t frame[1819];
  frame[0] = 0x41;
  frame[1] = 0x62;
  frame[4] = op >> 8;
  frame[5] = op;
  unsigned size = 7;
  if (op == 0x1000) {
    big32(frame + 6, 0x02000000);
    big32(frame + 10, total);
    size = 15;
  } else if (op == 0x1001) {
    big32(frame + 6, offset / 1808);
    memcpy(frame + 10, block, 1808);
    size = 1819;
  }
  frame[2] = size >> 8;
  frame[3] = size;
  frame[size - 1] = 255;
  for (unsigned i = 0; i < size - 1; i++)
    frame[size - 1] -= frame[i];
  if (!transfer(frame, size))
    return false;
  Event e;
  uint32_t timeout = millis() + 6000;
  while (!due(timeout) && online()) {
    if (!xQueueReceive(received, &e, pdMS_TO_TICKS(40)))
      continue;
    auto p = e.bytes;
    if (e.size < 8 || be(p) != 0x6142 || be(p + 2) != e.size || be(p + 4) != op)
      continue;
    uint8_t sum = 0;
    for (size_t i = 0; i < e.size; i++)
      sum += p[i];
    if (sum != 255 || (p[6] != 0 && p[6] != 12))
      return false;
    if (op == 0x1001 && e.size != 8 && (e.size != 12 || memcmp(p + 7, frame + 6, 4)))
      continue;
    return true;
  }
  return false;
}
bool imageBlock() {
  if (!offset && le(block) != 0xd8ff)
    return false;
  delay(150);
  return command(0x1001);
}
bool finishPhoto() {
  if (!command(0x1002))
    return false;
  delay(1000);
  return command(0x1080);
}
void setup() {
  static String page = String(uploader) + R"HTML(
<input id=file type=file accept="image/*"><button id=print disabled>Print one photo</button>
<canvas id=preview width=800 height=800></canvas>
<script>
$('file').onchange=async()=>{
 $('print').disabled=true;
 let img=await createImageBitmap($('file').files[0]),s=Math.min(img.width,img.height);
 $('preview').getContext('2d').drawImage(img,(img.width-s)/2,(img.height-s)/2,s,s,0,0,800,800);
 img.close();$('print').disabled=false
}
$('print').onclick=async()=>{
 if(!confirm("Use one sheet of square film?"))return;
 for(let quality=.94;quality>.1;quality-=.05){
   let blob=await new Promise(r=>$('preview').toBlob(r,'image/jpeg',quality));
   if(blob && blob.size<=105000)return upload(new Uint8Array(await blob.arrayBuffer()),1808)
 }
 $('msg').textContent="Photo exceeds 105000 bytes"
}
</script>)HTML";
  start(page.c_str());
  routes(1808, 4, 105000, [] { return command(0x1000); }, imageBlock, finishPhoto);
}
void loop() { service(openPrinter); }

#include <PrintSession.h>
using namespace PrintSession;
bool openPrinter() {
  const char *svc = "0000ae30-0000-1000-8000-00805f9b34fb";
  output = find(svc, "0000ae01-0000-1000-8000-00805f9b34fb");
  token = "";
  return output && subscribe(find(svc, "0000ae02-0000-1000-8000-00805f9b34fb"));
}
bool frame(uint8_t cmd, const uint8_t *data, uint8_t count) {
  uint8_t p[56] = {0x51, 0x78, cmd, 0, count, 0}, crc = 0;
  if (count > 48)
    return false;
  for (unsigned i = 0; i < count; i++) {
    p[i + 6] = data[i];
    crc ^= data[i];
    for (int j = 0; j < 8; j++)
      crc = (crc << 1) ^ ((crc & 128) ? 7 : 0);
  }
  p[count + 6] = crc;
  p[count + 7] = 0xff;
  return transfer(p, count + 8);
}
bool command(uint8_t cmd, std::initializer_list<uint8_t> v) { return frame(cmd, v.begin(), v.size()); }
bool prepare() {
  return total % 48 == 0 && command(0xa4, {50}) && command(0xaf, {0x50, 0}) && command(0xbe, {1}) &&
         command(0xa6, {170, 85, 23, 56, 68, 95, 95, 95, 68, 56, 44});
}
bool printRows() {
  for (unsigned i = 0; i < std::min(384u, unsigned(total - offset)); i += 48)
    if (!frame(0xa2, block + i, 48))
      return false;
  return true;
}
bool finish() {
  if (!command(0xa1, {96, 0}) || !command(0xa6, {170, 85, 23, 0, 0, 0, 0, 0, 0, 0, 23}) ||
      !command(0xa3, {0}))
    return false;
  Event e;
  uint32_t end = millis() + 3500;
  while (!due(end) && online()) {
    if (xQueueReceive(received, &e, pdMS_TO_TICKS(40)) && e.size == 9 &&
        !memcmp(e.bytes, "\x51\x78\xae\x01\x01\x00\x00\x00\xff", 9))
      return true;
  }
  return false;
}
void setup() {
  String html = String(uploader) + R"HTML(
 <input id=file type=file accept="image/*"><p>Or type a note</p><textarea id=note rows=4 cols=30></textarea>
 <p><canvas id=page width=384 height=128 style="border:1px solid #ccc"></canvas></p>
 <button id=print disabled>Print preview</button>
 <script>
 const canvas=$('page'),ctx=canvas.getContext('2d');
 function clearCanvas(h){canvas.height=h;ctx.fillStyle='white';ctx.fillRect(0,0,384,h);ctx.fillStyle='black';$('print').disabled=false}
 $('note').oninput=e=>{let lines=e.target.value.split('\n').slice(0,32);clearCanvas(24+lines.length*30);ctx.font='22px sans-serif';lines.forEach((v,i)=>ctx.fillText(v,8,32+i*30,368))};
 $('file').onchange=async e=>{if(!e.target.files[0])return;let img=await createImageBitmap(e.target.files[0]);let k=Math.min(384/img.width,1024/img.height);clearCanvas(Math.ceil(k*img.height));ctx.drawImage(img,(384-img.width*k)/2,0,img.width*k,canvas.height);img.close()};
 $('print').onclick=()=>{let data=ctx.getImageData(0,0,384,canvas.height).data,bytes=new Uint8Array(48*canvas.height);
 for(let i=0;i<data.length;i+=4)if(data[i]*3+data[i+1]*6+data[i+2]<1500)bytes[i>>5]|=1<<((i>>2)%8);
 upload(bytes,384)}
 </script>)HTML";
  start(html.c_str());
  routes(384, 48, 49152, prepare, printRows, finish);
}
void loop() { service(openPrinter); }

#include <Frames.h>
#include <Peripheral.h>
#include <mbedtls/aes.h>
using namespace Peripheral;
Characteristic *cube;
uint32_t started, elapsed;
uint8_t lastId[5];
unsigned moves;
bool armed, running;
void cryptBlocks(uint8_t *p, size_t n, bool encrypt) {
  const uint8_t key[] = {0x57, 0xb1, 0xf9, 0xab, 0xcd, 0x5a, 0xe8, 0xa7,
                         0x9c, 0xb9, 0x8c, 0xe7, 0x57, 0x8c, 0x51, 8};
  mbedtls_aes_context ctx;
  mbedtls_aes_init(&ctx);
  if (encrypt)
    mbedtls_aes_setkey_enc(&ctx, key, 128);
  else
    mbedtls_aes_setkey_dec(&ctx, key, 128);
  for (size_t i = 0; i < n; i += 16)
    mbedtls_aes_crypt_ecb(&ctx, encrypt ? MBEDTLS_AES_ENCRYPT : MBEDTLS_AES_DECRYPT, p + i, p + i);
  mbedtls_aes_free(&ctx);
}
bool transmit(uint8_t *p, size_t len) {
  auto crc = modbusCrc(p, p[1] - 2);
  p[p[1] - 2] = crc;
  p[p[1] - 1] = crc >> 8;
  cryptBlocks(p, len, true);
  return send(cube, p, len);
}
bool connectCube() {
  cube = find("0000fff0-0000-1000-8000-00805f9b34fb", "0000fff6-0000-1000-8000-00805f9b34fb");
  if (!subscribe(cube))
    return false;
  uint8_t hello[32] = {0xfe, 21, 0, 0x6b, 1, 0, 0, 0x22, 6, 0, 2, 8, 0};
  for (int i = 0; i < 6; i++)
    hello[13 + i] = (*selected.getNative())[5 - i];
  running = armed = false;
  memset(lastId, 0, sizeof lastId);
  return transmit(hello, sizeof hello);
}
void turn(Characteristic *, const uint8_t *data, size_t n) {
  if (n < 48 || n % 16 || n > 128)
    return;
  uint8_t p[128];
  memcpy(p, data, n);
  cryptBlocks(p, n, false);
  if (p[0] != 0xfe || p[1] < 38 || p[1] > n || modbusCrc(p, p[1]) || (p[2] != 2 && p[2] != 3))
    return;
  uint8_t ack[16] = {0xfe, 9};
  memcpy(ack + 2, p + 2, 5);
  transmit(ack, 16);
  if (!memcmp(lastId, p + 2, 5))
    return;
  memcpy(lastId, p + 2, 5);
  bool solved = true;
  int colors[6] = {};
  for (int i = 0, first = 0; i < 54; i++) {
    int color = (p[7 + i / 2] >> ((i % 2) * 4)) & 15;
    if (color > 5 || ++colors[color] > 9)
      return;
    if (i % 9 == 0)
      first = color;
    else
      solved &= color == first;
  }
  if (p[2] == 3 && (armed || running)) {
    if (armed) {
      started = millis();
      moves = 0;
      armed = false;
      running = true;
    }
    ++moves;
    elapsed = millis() - started;
    if (solved)
      running = false;
  }
  report(R"({"solved":%s,"battery":%u,"move":%u})", solved ? "true" : "false", p[35], p[34]);
}
void setup() {
  start(
      R"HTML(<h1 id=time>0.00 s</h1><p id=turns></p><button onclick="post('/arm')">Arm after scrambling</button>
 <script>async function tick(){try{const t=await(await fetch('/timer')).json();$('time').textContent=(t.ms/1000).toFixed(2)+' s';$('turns').textContent=t.phase+' · '+t.moves+' moves'}finally{setTimeout(tick,180)}}tick()</script>)HTML");
  web.on("/arm", HTTP_POST, [] {
    if (!allowed())
      return;
    if (!online())
      return reply(503, "Connect cube first");
    running = false;
    armed = true;
    moves = elapsed = 0;
    reply(200, "Turn to start");
  });
  web.on("/timer", HTTP_GET, [] {
    char s[128];
    snprintf(s, sizeof s, R"({"ms":%u,"moves":%u,"phase":"%s"})", running ? millis() - started : elapsed,
             moves,
             !online() ? "offline"
             : armed   ? "armed"
             : running ? "timing"
             : moves   ? "finished"
                       : "idle");
    web.send(200, "application/json", s);
  });
}
void loop() {
  if (!service(connectCube, turn) && running) {
    running = false;
    moves = elapsed = 0;
  }
}

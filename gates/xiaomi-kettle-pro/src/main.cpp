#include "Temperature.h"
#include <Peripheral.h>
#include <mbedtls/ccm.h>
#include <mbedtls/md.h>
#include <mbedtls/platform_util.h>
using namespace Peripheral;
namespace {
Characteristic *control, *auth, *requests, *pushes;
uint8_t key[12], material[64], salt[32], proof[32], tid;
uint16_t counter;
uint32_t dueAt, lastReading;
enum Step {
  Echo,
  SendRandom,
  RandomAck,
  PeerRandom,
  PeerProof,
  SendProof,
  ProofAck,
  Login,
  SendMessage,
  MessageAck,
  Pause,
  Failed
};
Step step;
bool haveKey;
void waitFor(Step s, uint32_t ms = 4500) {
  step = s;
  dueAt = millis() + ms;
}
bool hmac(const uint8_t *secret, size_t length, const uint8_t *data, size_t size, uint8_t *dest) {
  return !mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), secret, length, data, size, dest);
}
bool authenticate(const uint8_t *peer) {
  // HKDF-SHA256 with the two random challenges as salt.
  uint8_t prk[32], block[49] = {}, expected[32], reverse[32];
  if (!hmac(salt, 32, key, 12, prk))
    return false;
  memcpy(block + 32, "mible-login-info", 16);
  block[48] = 1;
  bool ok = hmac(prk, 32, block + 32, 17, material);
  memcpy(block, material, 32);
  block[48] = 2;
  ok = ok && hmac(prk, 32, block, 49, material + 32);
  mbedtls_platform_zeroize(prk, sizeof prk);
  mbedtls_platform_zeroize(block, sizeof block);
  memcpy(reverse, salt + 16, 16);
  memcpy(reverse + 16, salt, 16);
  if (!ok || !hmac(material, 16, reverse, 32, expected))
    return false;
  unsigned diff = 0;
  for (int i = 0; i < 32; i++)
    diff |= peer[i] ^ expected[i];
  return !diff && hmac(material + 16, 16, salt, 32, proof);
}
bool crypt(bool tx, uint16_t count, const uint8_t *in, size_t n, uint8_t *out) {
  uint8_t nonce[12] = {};
  memcpy(nonce, material + (tx ? 36 : 32), 4);
  nonce[8] = count;
  nonce[9] = count >> 8;
  mbedtls_ccm_context ctx;
  mbedtls_ccm_init(&ctx);
  int error = mbedtls_ccm_setkey(&ctx, MBEDTLS_CIPHER_ID_AES, material + (tx ? 16 : 0), 128);
  if (!error)
    error = tx ? mbedtls_ccm_encrypt_and_tag(&ctx, n, nonce, 12, nullptr, 0, in, out, out + n, 4)
               : mbedtls_ccm_auth_decrypt(&ctx, n, nonce, 12, nullptr, 0, in, out, in + n, 4);
  mbedtls_ccm_free(&ctx);
  return !error;
}
void request() {
  if (counter == 65535 || !send(requests, {0, 0, 0, 0, 1, 0}))
    waitFor(Failed);
  else
    waitFor(SendMessage);
}
void sendProperty() {
  // Initial hello followed by a single read-only temperature subscription.
  uint8_t plain[] = {9, 32, ++tid, 0, 2, 1, 3, 6, 0};
  if (!counter) {
    plain[0] = 5;
    plain[4] = 0xf0;
  }
  uint8_t packet[18] = {1, 0, uint8_t(counter), uint8_t(counter >> 8)};
  if (!crypt(true, counter, plain, plain[0], packet + 4) || !send(requests, packet, 8 + plain[0])) {
    waitFor(Failed);
    return;
  }
  ++counter;
  waitFor(MessageAck);
}
bool openKettle() {
  const char *svc = "0000fe95-0000-1000-8000-00805f9b34fb";
  control = find(svc, "00000010-0000-1000-8000-00805f9b34fb");
  auth = find(svc, "00000019-0000-1000-8000-00805f9b34fb");
  requests = find(svc, "0000001a-0000-1000-8000-00805f9b34fb");
  pushes = find(svc, "0000001b-0000-1000-8000-00805f9b34fb");
  if (!subscribe(control) || !subscribe(auth) || !subscribe(requests) || !subscribe(pushes))
    return false;
  esp_fill_random(salt, 16);
  counter = 0;
  tid = 0xb0;
  waitFor(Echo, 2000);
  return send(control, {0xa4});
}
void response(Characteristic *c, const uint8_t *p, size_t n) {
  if (n < 4)
    return;
  if (c == pushes && step >= SendMessage && step != Failed && n >= 11 && !le(p) && p[2] == 2) {
    uint8_t plain[128];
    send(pushes, {0, 0, 3, 0});
    if (crypt(false, le(p + 4), p + 6, n - 10, plain)) {
      int t = kettleReading(plain, n - 10);
      if (t >= 0) {
        report(R"({"water_C":%d})", t);
        lastReading = millis();
        state = "monitoring";
      }
    }
    return;
  }
  if (c == control && step == Login && n == 4 && p[0] == 0x21 && !p[1] && !le(p + 2)) {
    lastReading = millis();
    request();
    return;
  }
  if (le(p) != 0)
    return;
  if (c == requests && p[2] == 1) {
    if (step == SendMessage && p[3] == 1)
      sendProperty();
    else if (step == MessageAck && !p[3])
      waitFor(Pause, counter == 1 ? 1300 : 15000);
    return;
  }
  if (c != auth)
    return;
  if (step == Echo && p[2] == 4) {
    uint8_t echo[128];
    memcpy(echo, p, n);
    echo[2] = 5;
    send(auth, echo, n);
    waitFor(Echo, 2000);
  } else if (step == SendRandom && le(p + 2) == 0x101) {
    uint8_t msg[18] = {1, 0};
    memcpy(msg + 2, salt, 16);
    send(auth, msg, 18);
    waitFor(RandomAck);
  } else if (step == RandomAck && le(p + 2) == 1)
    waitFor(PeerRandom);
  else if (step == PeerRandom && n >= 20 && p[2] == 2 && p[3] == 13) {
    memcpy(salt + 16, p + 4, 16);
    send(auth, {0, 0, 3, 0});
    waitFor(PeerProof);
  } else if (step == PeerProof && n >= 36 && p[2] == 2 && p[3] == 12) {
    send(auth, {0, 0, 3, 0});
    if (!authenticate(p + 4)) {
      waitFor(Failed);
      return;
    }
    send(auth, {0, 0, 0, 10, 1, 0});
    waitFor(SendProof);
  } else if (step == SendProof && le(p + 2) == 257) {
    uint8_t msg[34] = {1, 0};
    memcpy(msg + 2, proof, 32);
    send(auth, msg, 34);
    waitFor(ProofAck);
  } else if (step == ProofAck && le(p + 2) == 1)
    waitFor(Login);
}
// Physical provisioning is separate from the network and Improv commands.
void serialKey() {
  if (digitalRead(0) || Serial.peek() != 't')
    return;
  char line[34] = {};
  Serial.setTimeout(1500);
  size_t n = Serial.readBytesUntil('\n', line, sizeof(line) - 1);
  if (n && line[n - 1] == '\r')
    line[--n] = 0;
  if (digitalRead(0) || strncmp(line, "token ", 6))
    return;
  if (!strcmp(line + 6, "clear"))
    prefs.remove("teaToken");
  else {
    if (n != 30 || !target.length())
      return;
    uint8_t bytes[12] = {};
    for (int i = 6; i < 30; i++) {
      int c = tolower((unsigned char)line[i]);
      if (!isxdigit(c))
        return;
      auto &b = bytes[(i - 6) / 2];
      b = b * 16 + (c <= '9' ? c - '0' : c - 'a' + 10);
    }
    prefs.putString("teaOwner", target);
    if (prefs.putBytes("teaToken", bytes, 12) != 12)
      return;
  }
  mbedtls_platform_zeroize(line, sizeof line);
  Serial.println("Updated");
  delay(150);
  ESP.restart();
}
} // namespace
void setup() {
  start(R"HTML(<p>Use USB serial and hold BOOT to provision your own device token.</p>
 <label>Cool to <input type=number min=20 max=99 value=80 id=temp> °C</label><h2 id=water></h2>
 <script>let hot=false;$('temp').onchange=()=>hot=false;
 window.render=s=>{let v=s.last.water_C,g=Number($('temp').value);
 if(s.state!='monitoring'||s.age_s>40){$('water').textContent="Waiting for water temperature";hot=false;return}
 $('water').textContent=v+' °C';if(hot&&v<=g)alert('Water cooled to '+v+' °C');hot=v>g}</script>)HTML");
  haveKey = prefs.getString("teaOwner") == target && prefs.getBytesLength("teaToken") == 12 &&
            prefs.getBytes("teaToken", key, 12) == 12;
}
void loop() {
  serialKey();
  if (target.length() && !haveKey) {
    state = "set token over USB";
    poll();
    return;
  }
  if (!service(openKettle, response))
    return;
  if (step == Failed || (step != Echo && step != Pause && due(dueAt)) ||
      (step == Pause && millis() - lastReading > 60000)) {
    state = "check model and token";
    client->disconnect();
    return;
  }
  if (!due(dueAt))
    return;
  if (step == Echo) {
    send(control, {0x24, 0, 0, 0});
    send(auth, {0, 0, 0, 11, 1, 0});
    waitFor(SendRandom);
  } else if (step == Pause)
    request();
}

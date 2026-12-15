#include <UsbGate.h>
using namespace UsbGate;
unsigned winner, held, score[4];
void show() {
  report(R"({"winnerMask":%u,"heldMask":%u,"scores":[%u,%u,%u,%u]})", winner, held, score[0], score[1],
         score[2], score[3]);
}
void roundStart() {
  winner = 0;
  step = 1;
  state = "ready";
  show();
}
void input(const uint8_t *p, size_t n) {
  if (n < 5)
    return;
  unsigned bits = le(p + 2) | unsigned(p[4]) << 16;
  unsigned down = 0;
  for (int i = 0; i < 4; i++)
    down |= ((bits >> (5 * i)) & 1) << i;
  if (down == held)
    return;
  if (!winner && (down & ~held)) {
    winner = down & ~held;
    state = (winner & (winner - 1)) ? "tie" : "locked";
    step = 1;
  }
  held = down;
  show();
}
void leds() {
  if (!step)
    return;
  step = 0;
  uint8_t lights[7]{};
  for (int i = 0; i < 4; i++)
    if (winner & (1 << i))
      lights[i + 1] = 255;
  hid(lights, sizeof lights);
}
void setup() {
  begin(R"HTML(<h1 id=result>Ready</h1><p id=scores></p>
<button onclick="post('/round',new URLSearchParams({point:1}))">Award winner</button>
<button onclick="post('/round',new URLSearchParams({point:0}))">Next round</button>
<script>window.render=({last:l})=>{let n=l.winnerMask;$('result').textContent=n?(n&(n-1)?'Tie':'Player '+(1+Math.log2(n))):'Ready';
$('scores').textContent=(l.scores||[]).map((v,i)=>'P'+(i+1)+' · '+v).join('   ')}</script>)HTML");
  web.on("/round", HTTP_POST, [] {
    if (!ready())
      return;
    int point;
    if (!Options::number("point", 0, 1, point))
      return reply(400, "Expected point");
    if (point) {
      if (!winner || (winner & (winner - 1)))
        return reply(409, "No single winner");
      ++score[__builtin_ctz(winner)];
    }
    roundStart();
    reply(200, "Ready");
  });
  start(0x054c, 0x0002, Kind::Hid, input, leds, [] {
    held = 0;
    roundStart();
  });
}
void loop() {
  update();
}

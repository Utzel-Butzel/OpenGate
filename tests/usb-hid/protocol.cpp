#include "Input.h"
#include <cassert>
#include <string>
using namespace Input;

std::string events(const Report &old, const Report &now) {
  std::string result;
  changes(old, now, [&](const char *type, const char *name, bool press) {
    if (result.size()) result += " ";
    result += std::string(type) + ":" + name + (press ? "*" : "");
  });
  return result;
}

int main() {
  Report a, b;
  uint8_t ctrlF5[] = {1,0,62,0,0,0,0,0};
  uint8_t chord[] = {1,0,4,62,0,0,0,0};
  uint8_t rollover[] = {0,0,1,1,1,1,1,1};
  uint8_t duplicate[] = {0,0,4,4,0,0,0,0};
  assert(a.keyboard(ctrlF5) && b.keyboard(chord));
  assert(events({},a) == "keydown:LeftCtrl* keydown:F5*");
  assert(events(a,a).empty());
  assert(events(a,b) == "keydown:A*");
  assert(events(b,a) == "keyup:A");
  assert(events(a,{}) == "keyup:F5 keyup:LeftCtrl");
  assert(!Report{}.keyboard(rollover) && !Report{}.keyboard(duplicate));
  assert(knownTrigger("F5") && knownTrigger("MouseRight") && knownTrigger("WheelUp"));
  assert(!knownTrigger("") && !knownTrigger("mouse") && !knownTrigger("F500"));
  Mouse mouse;
  Report c, d;
  uint8_t packet[] = {5,12,252,255};
  assert(!mouse.decode(c, packet, 2, true));
  assert(mouse.decode(c, packet, 3, true));
  assert(c.dx == 12 && c.dy == -4 && c.wheel == 0);
  assert(events({},c) == "mousedown:MouseLeft* mousedown:MouseMiddle* move:");
  assert(events(c,{}) == "mouseup:MouseLeft mouseup:MouseMiddle");
  // Generic Desktop Mouse, three buttons, five padding bits, signed X/Y and wheel.
  uint8_t descriptor[] = {
    0x05,1, 0x09,2, 0xa1,1, 0x09,1, 0xa1,0,
    0x05,9, 0x19,1, 0x29,3, 0x15,0, 0x25,1, 0x95,3, 0x75,1, 0x81,2,
    0x95,1, 0x75,5, 0x81,1, 0x05,1, 0x09,0x30, 0x09,0x31, 0x09,0x38,
    0x15,0x81, 0x25,0x7f, 0x75,8, 0x95,3, 0x81,6, 0xc0, 0xc0
  };
  assert(mouse.configure(descriptor, sizeof(descriptor)) && mouse.wheel);
  assert(!mouse.decode(d, packet, 2, false));
  assert(mouse.decode(d, packet, sizeof(packet), false));
  assert(d.dx == 12 && d.dy == -4 && d.wheel == -1 && d.buttons == 5);
  assert(events(c,d) == "wheel:WheelDown* move:");
  Motion totals;
  totals.add(c);
  totals.add(d);
  assert(totals.x == 24 && totals.y == -8 && totals.scroll == -1);
  assert(!mouse.configure(descriptor, 3));
}

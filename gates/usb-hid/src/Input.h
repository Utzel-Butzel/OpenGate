#pragma once
#include <hid_report_parser.h>
#include <cstdio>
#include <cstring>
#include <cstdint>

namespace Input {
struct Report {
  uint32_t time = 0, session = 0;
  uint8_t keys[6]{}, mods = 0, buttons = 0;
  int32_t dx = 0, dy = 0, wheel = 0;
  bool held(uint8_t code) const {
    return code && memchr(keys, code, sizeof(keys));
  }
  bool keyboard(const uint8_t *data) {
    mods = data[0];
    for (unsigned i = 0; i < 6; ++i) {
      auto code = data[i + 2];
      if (code && (code < 4 || code >= 224 || held(code))) return false;
      keys[i] = code;
    }
    return true;
  }
};

struct Motion {
  int64_t x = 0, y = 0, scroll = 0;
  void add(const Report &r) {
    x += r.dx;
    y += r.dy;
    scroll += r.wheel;
  }
};

struct Mouse {
  hid::BitField<hid::MouseConfig::NUM_BUTTONS> buttons{};
  hid::Int32Array<hid::MouseConfig::NUM_AXES> axes{};
  hid::SelectiveInputReportParser parser;
  bool wheel = false;

  bool configure(const uint8_t *descriptor, size_t length) {
    auto refs = buttons.Ref();
    auto values = axes.Ref();
    hid::MouseConfig config;
    parser.Reset();
    if (parser.Init(config.Init(&refs, &values), descriptor, length) ||
        !config.axes.mapped[0] || !config.axes.mapped[1] || !config.buttons.mapped[0]) return false;
    wheel = config.axes.mapped[hid::MouseConfig::V_SCROLL];
    return true;
  }
  bool decode(Report &out, const uint8_t *p, size_t length, bool boot) {
    if (boot) {
      if (length < 3) return false;
      out.buttons = p[0] & 7;
      out.dx = int8_t(p[1]);
      out.dy = int8_t(p[2]);
    } else {
      axes = {}; // Relative axes may be split across multiple report IDs.
      if (parser.Parse(p, length)) return false;
      out.buttons = buttons.bytes[0] & 31;
      out.dx = axes[0];
      out.dy = axes[1];
      out.wheel = axes[2];
    }
    return true;
  }
};

constexpr const char *modNames[] = {"CTRL","SHIFT","ALT","META"};
constexpr const char *buttonNames[] = {"MouseLeft","MouseRight","MouseMiddle","MouseBack","MouseForward"};
inline const char *keyName(uint8_t code, char (&buf)[16]) {
  static const char *basic[] = {"Enter","Escape","Backspace","Tab","Space","Minus","Equal",
    "BracketLeft","BracketRight","Backslash","IntlHash","Semicolon","Quote","Backquote",
    "Comma","Period","Slash","CapsLock"};
  static const char *nav[] = {"PrintScreen","ScrollLock","Pause","Insert","Home","PageUp",
    "Delete","End","PageDown","Right","Left","Down","Up","NumLock","PadDivide","PadMultiply",
    "PadMinus","PadPlus","PadEnter","Pad1","Pad2","Pad3","Pad4","Pad5","Pad6","Pad7","Pad8",
    "Pad9","Pad0","PadDecimal"};
  static const char *mods[] = {"LeftCtrl","LeftShift","LeftAlt","LeftMeta","RightCtrl","RightShift","RightAlt","RightMeta"};
  if (code >= 224 && code < 232) return mods[code - 224];
  if (code >= 40 && code <= 57) return basic[code - 40];
  if (code >= 70 && code <= 99) return nav[code - 70];
  if (code >= 4 && code < 40) {
    buf[0] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ1234567890"[code - 4];
    buf[1] = 0;
  } else if (code >= 58 && code <= 69) snprintf(buf, sizeof(buf), "F%u", code - 57);
  else snprintf(buf, sizeof(buf), "HID%u", code);
  return buf;
}

inline bool knownTrigger(const char *name) {
  if (!strcmp(name, "WheelUp") || !strcmp(name, "WheelDown")) return true;
  for (auto button : buttonNames) if (!strcmp(button, name)) return true;
  char buf[16];
  for (unsigned i = 4; i < 232; ++i) if (!strcmp(keyName(i, buf), name)) return true;
  return false;
}

// Compare sets, since keyboards can reorder held keys in every USB packet.
template<class Emit>
void changes(const Report &old, const Report &now, Emit emit) {
  char name[16];
  for (auto k : old.keys)
    if (k && !now.held(k)) emit("keyup", keyName(k, name), false);
  for (int i = 0; i < 8; ++i) {
    if (!((old.mods ^ now.mods) & (1 << i))) continue;
    bool down = now.mods & (1 << i);
    emit(down ? "keydown" : "keyup", keyName(224 + i, name), down);
  }
  for (auto k : now.keys)
    if (k && !old.held(k)) emit("keydown", keyName(k, name), true);
  for (int i = 0; i < 5; ++i) {
    if (!((old.buttons ^ now.buttons) & (1 << i))) continue;
    bool down = now.buttons & (1 << i);
    emit(down ? "mousedown" : "mouseup", buttonNames[i], down);
  }
  if (now.wheel) emit("wheel", now.wheel > 0 ? "WheelUp" : "WheelDown", true);
  if (now.dx || now.dy) emit("move", "", false);
}
}

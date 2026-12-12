#pragma once
namespace esphome {
inline void delay(int) {}
struct GPIOPin {
  bool tx = false;
  void setup() {}
  void digital_write(bool value) { tx = value; }
};
}

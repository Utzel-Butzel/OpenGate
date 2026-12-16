#pragma once
#include "protocol.h"
#include "usb/usb_host.h"
#include "tuner_r82xx.h"

namespace esphome::rtl_radio {
// One task owns the client, drives events and writes tuner registers.
class Receiver {
 public:
  usb_host_client_handle_t client{};
  usb_device_handle_t device{};
  uint8_t address{};
  bool lost{};
  uint8_t tuner_id{};
  usb_device_info_t info{};
  bool open();
  void close();
  bool configure(const Settings &settings, bool initial = false);
  int control(bool read, uint16_t address, uint16_t index, uint8_t *data, int count);
  bool gpio5(bool high);

 private:
  usb_transfer_t *transfer_{};
  r82xx_config config_{};
  r82xx_priv tuner_{};
  Settings current_{};
  bool reg(uint16_t address, uint16_t index, uint16_t value, int bytes = 1);
  bool demod(uint8_t page, uint8_t address, uint16_t value, int bytes = 1);
  bool set_if(int hz);
  bool baseband();
  bool probe(uint8_t addr);
  bool claimed_{};
};
}

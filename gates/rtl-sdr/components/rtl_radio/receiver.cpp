/*
 * rtl-sdr, turns your Realtek RTL2832 based DVB dongle into a SDR receiver
 * Copyright (C) 2012-2014 by Steve Markgraf <steve@steve-m.de>
 * Copyright (C) 2012 by Dimitri Stolnikov <horiz0n@gmx.net>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */
// RTL2832U programming adapted for ESP-IDF Full-Speed USB by OpenGate.
#include "receiver.h"
#include "rtlsdr_i2c.h"
#include <cstring>

using esphome::rtl_radio::Receiver;

static bool matches(const usb_str_desc_t *s, const char *text) {
  if (!s || s->bLength != 2 + 2 * strlen(text)) return false;
  for (size_t i = 0; text[i]; ++i)
    if (s->wData[i] != text[i]) return false;
  return true;
}

extern "C" int rtlsdr_check_dongle_model(void *context, char *maker, char *model) {
  const auto &info = static_cast<Receiver *>(context)->info;
  return matches(info.str_desc_manufacturer, maker) && matches(info.str_desc_product, model);
}
extern "C" int rtlsdr_set_bias_tee_gpio(void *context, int pin, int on) {
  // The V4 uses GPIO5 for its RF input switch. Never power the antenna.
  return pin == 5 && static_cast<Receiver *>(context)->gpio5(on) ? 0 : -1;
}
extern "C" int rtlsdr_i2c_read_fn(void *context, uint8_t addr, uint8_t *buf, int len) {
  return static_cast<Receiver *>(context)->control(true, addr, 0x600, buf, len);
}
extern "C" int rtlsdr_i2c_write_fn(void *context, uint8_t addr, uint8_t *buf, int len) {
  return static_cast<Receiver *>(context)->control(false, addr, 0x610, buf, len);
}

namespace esphome::rtl_radio {
int Receiver::control(bool read, uint16_t addr, uint16_t index, uint8_t *data, int count) {
  if (lost || count < 1 || count > 64) return -1;
  auto *t = transfer_;
  auto *setup = reinterpret_cast<usb_setup_packet_t *>(t->data_buffer);
  setup->bmRequestType = read ? 0xc0 : 0x40;
  setup->bRequest = 0;
  setup->wValue = addr;
  setup->wIndex = index;
  setup->wLength = count;
  if (!read) memcpy(t->data_buffer + 8, data, count);
  bool done = false;
  t->device_handle = device;
  t->bEndpointAddress = 0;
  t->context = &done;
  t->callback = [](usb_transfer_t *x) { *static_cast<bool *>(x->context) = true; };
  t->num_bytes = count + 8;
  if (usb_host_transfer_submit_control(client, t) != ESP_OK) return -1;
  // Callbacks run inside handle_events. Keep the buffer until USB releases it.
  const auto started = xTaskGetTickCount();
  bool cancelled = false;
  while (!done) {
    usb_host_client_handle_events(client, pdMS_TO_TICKS(50));
    if (!done && !lost && !cancelled && xTaskGetTickCount() - started > pdMS_TO_TICKS(1000)) {
      cancelled = true;
      usb_host_endpoint_halt(device, 0);
      usb_host_endpoint_flush(device, 0);
    }
  }
  if (t->status != USB_TRANSFER_STATUS_COMPLETED || t->actual_num_bytes != count + 8) return -1;
  if (read) memcpy(data, t->data_buffer + 8, count);
  return count;
}

bool Receiver::reg(uint16_t addr, uint16_t index, uint16_t value, int bytes) {
  uint8_t data[] = {uint8_t(value >> 8), uint8_t(value)};
  return control(false, addr, index | 0x10, data + 2 - bytes, bytes) == bytes;
}

bool Receiver::demod(uint8_t page, uint8_t addr, uint16_t value, int bytes) {
  uint8_t sync;
  return reg((addr << 8) | 0x20, page, value, bytes) && control(true, 0x120, 0x0a, &sync, 1) == 1;
}

bool Receiver::gpio5(bool high) {
  auto bit = [&](uint16_t addr, bool on) {
    uint8_t val;
    return control(true, addr, 0x200, &val, 1) == 1 &&
           reg(addr, 0x200, on ? val | 32 : val & ~32);
  };
  return bit(0x3004, false) && bit(0x3003, true) && bit(0x3001, high);
}

bool Receiver::set_if(int hz) {
  if (hz <= 0) return false;
  const uint32_t shift = -((uint64_t(hz) << 22) / 28800000);
  return demod(1, 0x19, (shift >> 16) & 63) && demod(1, 0x1a, shift >> 8) && demod(1, 0x1b, shift);
}

bool Receiver::baseband() {
  // Configure the bulk endpoint for 64-byte packets before enabling the ADC.
  if (!reg(0x2000, 0x100, 9) || !reg(0x2158, 0x100, 0x4000, 2) ||
      !reg(0x2148, 0x100, 0x1002, 2) || !reg(0x300b, 0x200, 0x22) ||
      !reg(0x3000, 0x200, 0xe8) || !demod(1, 1, 0x14) || !demod(1, 1, 0x10)) return false;
  for (int i = 0x15; i <= 0x1b; ++i) if (!demod(1, i, 0)) return false;
  // Packed default 8-bit and 12-bit FIR coefficients from librtlsdr.
  const uint8_t fir[] = {0xca,0xdc,0xd7,0xd8,0xe0,0xf2,0x0e,0x35,0x06,0x50,
                         0x9c,0x0d,0x71,0x11,0x14,0x71,0x74,0x19,0x41,0xa5};
  for (size_t i = 0; i < sizeof(fir); ++i) if (!demod(1, 0x1c + i, fir[i])) return false;
  return demod(0,0x19,5) && demod(1,0x93,0xf0) && demod(1,0x94,15) &&
         demod(1,0x11,0) && demod(1,4,0) && demod(0,0x61,0x60) && demod(0,6,0x80) &&
         demod(1,0xb1,0x1b) && demod(0,0x0d,0x83);
}

bool Receiver::probe(uint8_t addr) {
  uint8_t val = R82XX_CHECK_ADDR;
  return rtlsdr_i2c_write_fn(this, addr, &val, 1) == 1 &&
         rtlsdr_i2c_read_fn(this, addr, &val, 1) == 1 && val == R82XX_CHECK_VAL;
}

bool Receiver::open() {
  lost = false;
  if (usb_host_device_open(client, address, &device) != ESP_OK) return false;
  if (usb_host_device_info(device, &info) != ESP_OK ||
      usb_host_interface_claim(client, device, 0, 0) != ESP_OK) return false;
  claimed_ = true;
  if (usb_host_transfer_alloc(72, 0, &transfer_) != ESP_OK ||
      !baseband() || !demod(1, 1, 0x18)) return false;
  const bool v4 = matches(info.str_desc_manufacturer, "RTLSDRBlog") && matches(info.str_desc_product, "Blog V4");
  if (!v4 && probe(R820T_I2C_ADDR)) {
    tuner_id = 5;
    config_ = {R820T_I2C_ADDR, 28800000, CHIP_R820T, 8, 0};
  } else if (probe(R828D_I2C_ADDR)) {
    tuner_id = 6;
    config_ = {R828D_I2C_ADDR, v4 ? 28800000u : R828D_XTAL_FREQ, CHIP_R828D, 8, 0};

  } else return false;
  tuner_ = {};
  tuner_.cfg = &config_;
  tuner_.rtl_dev = this;
  return demod(1,0xb1,0x1a) && demod(0,8,0x4d) && set_if(R82XX_IF_FREQ) &&
         demod(1,0x15,1) && r82xx_init(&tuner_) == 0 && demod(1,1,0x10);
}

bool Receiver::configure(const Settings &s, bool initial) {
  const bool rate = initial || current_.rate != s.rate;
  const bool gain = initial || current_.manual != s.manual || current_.gain != s.gain;
  if (rate || gain || current_.hz != s.hz) {
    if (!demod(1,1,0x18)) return false;
    bool ok = !rate || set_if(r82xx_set_bandwidth(&tuner_, s.rate, s.rate));
    if (ok && (rate || current_.hz != s.hz)) ok = r82xx_set_freq(&tuner_, s.hz) >= 0 && tuner_.has_lock;
    if (ok && gain) ok = r82xx_set_gain(&tuner_, s.manual, s.gain) >= 0;
    if (!demod(1,1,0x10) || !ok) return false;
  }
  if (rate) {
    uint32_t ratio = ((28800000ULL << 22) / s.rate) & 0x0ffffffc;
    if (!demod(1,0x9f,ratio >> 16,2) || !demod(1,0xa1,ratio,2) ||
        !demod(1,1,0x14) || !demod(1,1,0x10)) return false;
  }
  if ((initial || current_.agc != s.agc) && !demod(0,0x19,s.agc ? 0x25 : 5)) return false;
  current_ = s;
  return !initial || (reg(0x2148,0x100,0x1002,2) && reg(0x2148,0x100,0,2));
}

void Receiver::close() {
  if (transfer_) usb_host_transfer_free(transfer_);
  if (claimed_) usb_host_interface_release(client, device, 0);
  if (device) usb_host_device_close(client, device);
  transfer_ = nullptr;
  claimed_ = false;
  device = nullptr;
  tuner_id = 0;
}
}

#include "UsbBootKeyboard.h"
#include <Arduino.h>
#include <usb/usb_host.h>
#include <atomic>

namespace UsbBootKeyboard {
namespace {
usb_host_client_handle_t client;
usb_device_handle_t device;
usb_transfer_t *control, *input;
uint8_t iface, endpoint;
int packetSize;
bool claimed, gone, pending;
std::atomic<const char *> message{"Waiting for USB scanner"};
void (*report)(const uint8_t *);
void (*reset)();

void submitInput();
void inputDone(usb_transfer_t *t) {
  pending = false;
  if (gone || t->status != USB_TRANSFER_STATUS_COMPLETED) {
    reset();
    message = "USB interrupted; reconnect scanner";
    return;
  }
  if (t->actual_num_bytes == 8) report(t->data_buffer);
  else if (t->actual_num_bytes) {
    reset();
    message = "Unexpected HID report; check scanner mode";
    return;
  }
  submitInput();
}
void submitInput() {
  input->device_handle = device;
  input->bEndpointAddress = endpoint;
  input->num_bytes = packetSize;
  pending = usb_host_transfer_submit(input) == ESP_OK;
  if (!pending) { reset(); message = "USB read failed; reconnect scanner"; }
}
void protocolDone(usb_transfer_t *t) {
  pending = false;
  if (gone || t->status != USB_TRANSFER_STATUS_COMPLETED) {
    message = "USB boot keyboard mode unavailable";
    return;
  }
  message = "USB scanner connected";
  submitInput();
}
void closeDevice() {
  reset();
  if (claimed) usb_host_interface_release(client, device, iface);
  usb_host_device_close(client, device);
  device = nullptr;
  claimed = gone = false;
}
void attach(uint8_t address) {
  if (device || usb_host_device_open(client, address, &device) != ESP_OK) return;
  const usb_config_desc_t *config;
  if (usb_host_get_active_config_descriptor(device, &config) == ESP_OK) {
    const auto *p = reinterpret_cast<const uint8_t *>(config);
    const auto *end = p + config->wTotalLength;
    bool keyboard = false;
    while (end - p >= 2 && p[0] >= 2 && p[0] <= end - p) {
      if (p[1] == USB_B_DESCRIPTOR_TYPE_INTERFACE) {
        keyboard = p[0] >= 9 && p[3] == 0 && p[5] == 3 && p[6] == 1 && p[7] == 1;
        if (keyboard) iface = p[2];
      }
      if (keyboard && p[1] == USB_B_DESCRIPTOR_TYPE_ENDPOINT && p[0] >= 7 &&
          (p[2] & 0x80) && (p[3] & 3) == 3) {
        packetSize = p[4] | (p[5] << 8);
        if (packetSize >= 8 && packetSize <= 64 &&
            usb_host_interface_claim(client, device, iface, 0) == ESP_OK) {
          claimed = true;
          endpoint = p[2];
          // HID SET_PROTOCOL(Boot) targets this interface independently of its report descriptor.
          const uint8_t setup[] = {0x21, 0x0b, 0, 0, iface, 0, 0, 0};
          memcpy(control->data_buffer, setup, sizeof(setup));
          control->device_handle = device;
          control->bEndpointAddress = 0;
          control->num_bytes = sizeof(setup);
          pending = usb_host_transfer_submit_control(client, control) == ESP_OK;
          if (!pending) message = "USB setup failed; reconnect scanner";
          return;
        }
      }
      p += p[0];
    }
  }
  message = "Select USB Keyboard (PC) on the scanner";
  closeDevice();
}
void event(const usb_host_client_event_msg_t *e, void *) {
  if (e->event == USB_HOST_CLIENT_EVENT_NEW_DEV) attach(e->new_dev.address);
  if (e->event == USB_HOST_CLIENT_EVENT_DEV_GONE && device == e->dev_gone.dev_hdl) gone = true;
}
void daemon(void *) {
  while (true) { uint32_t flags; usb_host_lib_handle_events(portMAX_DELAY, &flags); }
}
void reader(void *) {
  while (true) {
    usb_host_client_handle_events(client, portMAX_DELAY);
    if (gone && !pending) {
      closeDevice();
      message = "Waiting for USB scanner";
      uint8_t found[8]; int count = 0;
      if (usb_host_device_addr_list_fill(sizeof(found), found, &count) == ESP_OK)
        for (int i = 0; i < count && !device; ++i) attach(found[i]);
    }
  }
}
}
void begin(void (*onReport)(const uint8_t *), void (*onReset)()) {
  report = onReport; reset = onReset;
  usb_host_config_t cfg{};
  cfg.intr_flags = ESP_INTR_FLAG_LEVEL1;
  ESP_ERROR_CHECK(usb_host_install(&cfg));
  usb_host_client_config_t cc{};
  cc.max_num_event_msg = 8; cc.async.client_event_callback = event;
  ESP_ERROR_CHECK(usb_host_client_register(&cc, &client));
  ESP_ERROR_CHECK(usb_host_transfer_alloc(8, 0, &control));
  ESP_ERROR_CHECK(usb_host_transfer_alloc(64, 0, &input));
  control->callback = protocolDone; input->callback = inputDone;
  ESP_ERROR_CHECK(xTaskCreate(daemon,"usb-host",4096,nullptr,4,nullptr) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
  ESP_ERROR_CHECK(xTaskCreate(reader,"usb-scanner",6144,nullptr,3,nullptr) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
}
const char *status() { return message.load(); }
}

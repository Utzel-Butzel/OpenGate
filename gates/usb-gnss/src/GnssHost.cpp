#include "GnssHost.h"
#include "CdcPort.h"
#include <Arduino.h>
#include <esp_timer.h>
#include <usb/usb_host.h>

namespace GnssHost {
namespace {
usb_host_client_handle_t client;
usb_device_handle_t device;
usb_transfer_t *input, *control;
Cdc::Port port;
bool claimedData, claimedControl, pending, gone;
Nmea::Stream stream;
Snapshot state;
portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;

void reset(const char *status) {
  stream.reset();
  portENTER_CRITICAL(&lock);
  state = {};
  state.status = status;
  portEXIT_CRITICAL(&lock);
}
void readPacket() {
  input->device_handle = device;
  input->bEndpointAddress = port.endpoint;
  input->num_bytes = port.packet;
  pending = usb_host_transfer_submit(input) == ESP_OK;
  if (!pending) reset("USB read failed. Reconnect receiver.");
}
void completed(usb_transfer_t *t) {
  pending = false;
  if (gone) return;
  // Some native GNSS receivers continuously stream but stall the optional DTR request.
  if (t->status != USB_TRANSFER_STATUS_COMPLETED &&
      !(t == control && t->status == USB_TRANSFER_STATUS_STALL)) {
    reset("USB interrupted. Reconnect receiver.");
    return;
  }
  if (t == input) {
    for (int i = 0; i < t->actual_num_bytes; ++i) {
      Nmea::Fix fix;
      if (!stream.feed(t->data_buffer[i], fix)) continue;
      const int64_t now = esp_timer_get_time();
      portENTER_CRITICAL(&lock);
      state.fix = fix;
      state.received = now;
      state.status = fix.valid ? "Position fix" : "No satellite fix";
      portEXIT_CRITICAL(&lock);
    }
  }
  readPacket();
}
void attach(uint8_t address) {
  if (device || usb_host_device_open(client, address, &device) != ESP_OK) return;
  const usb_config_desc_t *config;
  if (usb_host_get_active_config_descriptor(device, &config) != ESP_OK) {
    reset("Cannot read USB configuration. Reconnect receiver.");
    return;
  }
  port = Cdc::find(reinterpret_cast<const uint8_t *>(config), config->wTotalLength);
  if (!port.endpoint) { reset("Unsupported USB interface"); return; }
  claimedControl = usb_host_interface_claim(client, device, port.control, 0) == ESP_OK;
  claimedData = claimedControl && usb_host_interface_claim(client, device, port.data, 0) == ESP_OK;
  if (!claimedData) { reset("USB interface unavailable. Reconnect receiver."); return; }
  reset("Waiting for NMEA GGA or RMC");
  if (port.lineState) {
    const uint8_t setup[] = {0x21, 0x22, 3, 0, port.control, 0, 0, 0};  // DTR and RTS
    memcpy(control->data_buffer, setup, sizeof(setup));
    control->device_handle = device;
    control->bEndpointAddress = 0;
    control->num_bytes = sizeof(setup);
    pending = usb_host_transfer_submit_control(client, control) == ESP_OK;
    if (!pending) reset("USB setup failed. Reconnect receiver.");
  } else readPacket();
}
void event(const usb_host_client_event_msg_t *e, void *) {
  if (e->event == USB_HOST_CLIENT_EVENT_NEW_DEV) attach(e->new_dev.address);
  if (e->event == USB_HOST_CLIENT_EVENT_DEV_GONE && device == e->dev_gone.dev_hdl) {
    gone = true;
    reset("Waiting for a USB receiver");
  }
}
void reader(void *) {
  for (;;) {
    usb_host_client_handle_events(client, portMAX_DELAY);
    if (!gone || pending) continue;
    if (claimedData) usb_host_interface_release(client, device, port.data);
    if (claimedControl) usb_host_interface_release(client, device, port.control);
    usb_host_device_close(client, device);
    device = nullptr;
    claimedControl = claimedData = gone = false;
    uint8_t list[8];
    int count = 0;
    if (usb_host_device_addr_list_fill(sizeof(list), list, &count) == ESP_OK)
      for (int i = 0; i < count && !device; ++i) attach(list[i]);
  }
}
void daemon(void *) {
  for (;;) {
    uint32_t flags;
    usb_host_lib_handle_events(portMAX_DELAY, &flags);
  }
}
}
Snapshot latest() {
  portENTER_CRITICAL(&lock);
  Snapshot s = state;
  portEXIT_CRITICAL(&lock);
  if (s.received >= 0 && !Nmea::fresh(s.received, esp_timer_get_time())) {
    s.fix = {};
    s.status = "Position data timed out";
  }
  return s;
}
void begin() {
  usb_host_config_t cfg{};
  cfg.intr_flags = ESP_INTR_FLAG_LEVEL1;
  ESP_ERROR_CHECK(usb_host_install(&cfg));
  usb_host_client_config_t cc{};
  cc.max_num_event_msg = 8;
  cc.async.client_event_callback = event;
  ESP_ERROR_CHECK(usb_host_client_register(&cc, &client));
  ESP_ERROR_CHECK(usb_host_transfer_alloc(64, 0, &input));
  ESP_ERROR_CHECK(usb_host_transfer_alloc(8, 0, &control));
  input->callback = control->callback = completed;
  ESP_ERROR_CHECK(xTaskCreate(daemon,"usb-host",4096,nullptr,4,nullptr) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
  ESP_ERROR_CHECK(xTaskCreate(reader,"gnss-reader",4096,nullptr,3,nullptr) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
}
}

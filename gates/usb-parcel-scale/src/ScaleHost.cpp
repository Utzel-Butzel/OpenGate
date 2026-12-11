#include "ScaleHost.h"
#include <Arduino.h>
#include <esp_timer.h>
#include <usb/usb_host.h>

namespace Scale {
namespace {
usb_host_client_handle_t client;
usb_device_handle_t device;
usb_transfer_t *control, *input;
constexpr unsigned maxDescriptor = 2048;
const uint8_t *cursor, *end;
uint8_t iface, endpoint;
uint16_t packetSize;
bool claimed, gone, pending, probeNext;
Decoder decoder;

portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
Sample latest;

void clear(const char *reason) {
  portENTER_CRITICAL(&lock);
  latest = Sample{};
  latest.state = reason;
  portEXIT_CRITICAL(&lock);
}

void receive(const uint8_t *data, size_t size) {
  Reading reading;
  Result result = decoder.decode(data, size, reading);
  int64_t now = esp_timer_get_time();
  portENTER_CRITICAL(&lock);
  latest.accept(result, reading, now);
  portEXIT_CRITICAL(&lock);
}

void readInput() {
  input->device_handle = device;
  input->bEndpointAddress = endpoint;
  input->num_bytes = packetSize;
  pending = usb_host_transfer_submit(input) == ESP_OK;
  if (!pending) clear("usb_read_error");
}

void inputDone(usb_transfer_t *t) {
  pending = false;
  if (gone) return;
  if (t->status != USB_TRANSFER_STATUS_COMPLETED) { clear("usb_read_error"); return; }
  receive(t->data_buffer, t->actual_num_bytes);
  readInput();
}

void idleDone(usb_transfer_t *) {
  pending = false;
  if (!gone) readInput();  // Devices may stall SET_IDLE and still stream normally.
}

void descriptorDone(usb_transfer_t *t) {
  pending = false;
  if (gone) return;
  if (t->status != USB_TRANSFER_STATUS_COMPLETED || t->actual_num_bytes != t->num_bytes ||
      !decoder.configure(t->data_buffer + 8, t->actual_num_bytes - 8, packetSize)) {
    probeNext = true;
    return;
  }
  clear("waiting_for_weight");
  // Ask change-only HID scales to repeat input once per second (250 × 4 ms).
  const uint8_t setup[] = {0x21, 0x0a, 0, 250, iface, 0, 0, 0};
  memcpy(control->data_buffer, setup, sizeof(setup));
  control->callback = idleDone;
  control->num_bytes = sizeof(setup);
  pending = usb_host_transfer_submit_control(client, control) == ESP_OK;
  if (!pending) readInput();
}

bool valid(const uint8_t *p) {
  return end - p >= 2 && p[0] >= 2 && p[0] <= end - p;
}

// Probe each HID interface independently, including composite devices.
void probe() {
  probeNext = false;
  if (claimed) {
    if (usb_host_interface_release(client, device, iface) != ESP_OK) { clear("usb_read_error"); return; }
    claimed = false;
  }
  while (valid(cursor)) {
    const uint8_t *it = cursor;
    cursor += it[0];
    if (it[1] != USB_B_DESCRIPTOR_TYPE_INTERFACE || it[0] < 9 || it[3] != 0 || it[5] != 3) continue;
    uint16_t descriptorSize = 0;
    packetSize = 0;
    while (valid(cursor) && cursor[1] != USB_B_DESCRIPTOR_TYPE_INTERFACE) {
      const uint8_t *p = cursor;
      cursor += p[0];
      if (p[1] == 0x21 && p[0] >= 6) {
        for (unsigned i = 0; i < p[5] && 9 + 3*i <= p[0]; ++i) {
          const uint8_t *sub = p + 6 + 3*i;
          if (sub[0] == 0x22) descriptorSize = sub[1] | (sub[2] << 8);
        }
      }
      if (p[1] == USB_B_DESCRIPTOR_TYPE_ENDPOINT && p[0] >= 7 && (p[2] & 0x80) &&
          (p[3] & 3) == 3 && !packetSize) {
        packetSize = p[4] | (p[5] << 8);
        endpoint = p[2];
      }
    }
    if (!descriptorSize || descriptorSize > maxDescriptor || !packetSize || packetSize > 64) continue;
    iface = it[2];
    if (usb_host_interface_claim(client, device, iface, 0) != ESP_OK) continue;
    claimed = true;
    const uint8_t setup[] = {0x81, 6, 0, 0x22, iface, 0, uint8_t(descriptorSize), uint8_t(descriptorSize >> 8)};
    memcpy(control->data_buffer, setup, sizeof(setup));
    control->callback = descriptorDone;
    control->device_handle = device;
    control->bEndpointAddress = 0;
    control->num_bytes = sizeof(setup) + descriptorSize;
    pending = usb_host_transfer_submit_control(client, control) == ESP_OK;
    probeNext = !pending;
    return;
  }
  clear("unsupported_device");
}

void attach(uint8_t address) {
  if (device || usb_host_device_open(client, address, &device) != ESP_OK) return;
  clear("identifying_scale");
  const usb_config_desc_t *config;
  if (usb_host_get_active_config_descriptor(device, &config) != ESP_OK) {
    clear("usb_read_error");
    return;
  }
  cursor = reinterpret_cast<const uint8_t *>(config);
  end = cursor + config->wTotalLength;
  probeNext = true;
}

void event(const usb_host_client_event_msg_t *e, void *) {
  if (e->event == USB_HOST_CLIENT_EVENT_NEW_DEV) attach(e->new_dev.address);
  if (e->event == USB_HOST_CLIENT_EVENT_DEV_GONE && device == e->dev_gone.dev_hdl) {
    gone = true;
    probeNext = false;
    clear("disconnected");
  }
}

void daemon(void *) {
  while (true) { uint32_t flags; usb_host_lib_handle_events(portMAX_DELAY, &flags); }
}

void reader(void *) {
  while (true) {
    usb_host_client_handle_events(client, probeNext ? 0 : portMAX_DELAY);
    if (gone && !pending) {
      if (claimed) usb_host_interface_release(client, device, iface);
      usb_host_device_close(client, device);
      device = nullptr;
      claimed = gone = false;
      uint8_t addresses[8]; int count = 0;
      if (usb_host_device_addr_list_fill(sizeof(addresses), addresses, &count) == ESP_OK && count)
        attach(addresses[0]);
    }
    if (probeNext && !gone && !pending) probe();
  }
}
}

Sample sample() {
  portENTER_CRITICAL(&lock);
  Sample result = latest;
  portEXIT_CRITICAL(&lock);
  result.expire(esp_timer_get_time());
  return result;
}

void begin() {
  usb_host_config_t config{};
  config.intr_flags = ESP_INTR_FLAG_LEVEL1;
  ESP_ERROR_CHECK(usb_host_install(&config));
  usb_host_client_config_t cc{};
  cc.max_num_event_msg = 8;
  cc.async.client_event_callback = event;
  ESP_ERROR_CHECK(usb_host_client_register(&cc, &client));
  ESP_ERROR_CHECK(usb_host_transfer_alloc(8 + maxDescriptor, 0, &control));
  ESP_ERROR_CHECK(usb_host_transfer_alloc(64, 0, &input));
  input->callback = inputDone;
  ESP_ERROR_CHECK(xTaskCreate(daemon, "usb-host", 4096, nullptr, 4, nullptr) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
  ESP_ERROR_CHECK(xTaskCreate(reader, "usb-scale", 8192, nullptr, 3, nullptr) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
}
}

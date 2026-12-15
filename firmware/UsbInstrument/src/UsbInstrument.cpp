#include "UsbInstrument.h"
#include <Arduino.h>
#include <usb/usb_host.h>

namespace Instrument {
namespace {
Driver driver;
Port port;
usb_host_client_handle_t client;
usb_device_handle_t device;
usb_transfer_t *in, *out, *setup;
bool claimed, gone, failed, receiving, sending;

void fail(const char *error) {
  failed = true;
  driver.offline(error);
}

void transferDone(usb_transfer_t *t) {
  if (t == in)
    receiving = false;
  else
    sending = false;
  if (failed || gone)
    return;
  if (t->status != USB_TRANSFER_STATUS_COMPLETED || (t == out && t->actual_num_bytes != t->num_bytes)) {
    fail("USB transfer failed. Reconnect device.");
  } else if (t == in) {
    driver.input(t->data_buffer, t->actual_num_bytes);
  } else if (t == setup && driver.controlData && (t->data_buffer[0] & 128) && t->actual_num_bytes >= 8) {
    driver.controlData(t->data_buffer + 8, t->actual_num_bytes - 8);
  }
}

void attach(uint8_t addr) {
  if (device || usb_host_device_open(client, addr, &device) != ESP_OK)
    return;
  const usb_device_desc_t *d;
  const usb_config_desc_t *cfg;
  if (usb_host_get_device_descriptor(device, &d) != ESP_OK ||
      usb_host_get_active_config_descriptor(device, &cfg) != ESP_OK) {
    fail("USB descriptor error");
    return;
  }
  const auto *raw = reinterpret_cast<const uint8_t *>(cfg);
  bool legacy = driver.kind == Kind::Legacy;
  port = legacy ? findPort(raw, cfg->wTotalLength, driver.iface, driver.serial)
                : selectPort(raw, cfg->wTotalLength, driver.kind, driver.iface);
  if (!driver.accept(d->idVendor, d->idProduct) || !port.input ||
      ((driver.serial || driver.outputBytes > 64) && !port.output) ||
      (legacy && !driver.serial && port.size < 5)) {
    fail("Unsupported USB device");
    return;
  }
  claimed = usb_host_interface_claim(client, device, port.number, 0) == ESP_OK;
  if (!claimed) {
    fail("USB interface unavailable");
    return;
  }
  driver.connected();
}

void event(const usb_host_client_event_msg_t *e, void *) {
  if (e->event == USB_HOST_CLIENT_EVENT_NEW_DEV)
    attach(e->new_dev.address);
  if (e->event == USB_HOST_CLIENT_EVENT_DEV_GONE && device == e->dev_gone.dev_hdl) {
    gone = true;
    driver.offline("Disconnected");
  }
}

void daemon(void *) {
  for (;;) {
    uint32_t flags;
    usb_host_lib_handle_events(portMAX_DELAY, &flags);
  }
}

void process(TickType_t wait) {
  usb_host_client_handle_events(client, wait);
  if (gone && !sending && !receiving) {
    if (claimed)
      usb_host_interface_release(client, device, port.number);
    usb_host_device_close(client, device);
    device = nullptr;
    gone = failed = claimed = false;
    uint8_t addresses[8];
    int count = 0;
    if (usb_host_device_addr_list_fill(sizeof(addresses), addresses, &count) == ESP_OK && count)
      attach(addresses[0]);
  }
  if (claimed && !gone && !failed)
    driver.tick();
}
void run(void *) {
  for (;;)
    process(claimed && !gone && !failed ? 2 : portMAX_DELAY);
}

usb_transfer_t *allocate(size_t size) {
  usb_transfer_t *t;
  ESP_ERROR_CHECK(usb_host_transfer_alloc(size, 0, &t));
  t->callback = transferDone;
  return t;
}
} // namespace

void begin(const Driver &profile) {
  driver = profile;
  usb_host_config_t cfg{};
  cfg.intr_flags = ESP_INTR_FLAG_LEVEL1;
  ESP_ERROR_CHECK(usb_host_install(&cfg));
  usb_host_client_config_t cc{};
  cc.max_num_event_msg = 8;
  cc.async.client_event_callback = event;
  ESP_ERROR_CHECK(usb_host_client_register(&cc, &client));
  in = allocate(64);
  out = allocate(driver.outputBytes);
  setup = allocate(8 + driver.controlBytes);
  ESP_ERROR_CHECK(xTaskCreate(daemon, "usb-host", 4096, nullptr, 4, nullptr) == pdPASS ? ESP_OK
                                                                                       : ESP_ERR_NO_MEM);
  if (driver.kind == Kind::Legacy)
    ESP_ERROR_CHECK(xTaskCreate(run, "instrument", 6144, nullptr, 3, nullptr) == pdPASS ? ESP_OK
                                                                                        : ESP_ERR_NO_MEM);
}
void poll() {
  process(0);
}
const Port &activePort() {
  return port;
}

bool reading() {
  return receiving;
}
bool writing() {
  return sending;
}

void read() {
  if (failed || receiving)
    return;
  in->device_handle = device;
  in->bEndpointAddress = port.input;
  in->num_bytes = port.size;
  receiving = usb_host_transfer_submit(in) == ESP_OK;
  if (!receiving)
    fail("USB read error");
}

void write(const uint8_t *bytes, size_t n) {
  if (!claimed || gone || failed || sending || !port.output || !n || n > driver.outputBytes)
    return;
  out->device_handle = device;
  out->bEndpointAddress = port.output;
  out->num_bytes = n;
  memcpy(out->data_buffer, bytes, n);
  sending = usb_host_transfer_submit(out) == ESP_OK;
  if (!sending)
    fail("USB write error");
}

void control(uint8_t type, uint8_t request, uint16_t value, uint16_t index, const uint8_t *data,
             uint16_t length) {
  if (!claimed || gone || failed || sending || length > driver.controlBytes ||
      (length && !data && !(type & 128)))
    return;
  const uint8_t packet[] = {type,
                            request,
                            uint8_t(value),
                            uint8_t(value >> 8),
                            uint8_t(index),
                            uint8_t(index >> 8),
                            uint8_t(length),
                            uint8_t(length >> 8)};
  memcpy(setup->data_buffer, packet, 8);
  if (length && data)
    memcpy(setup->data_buffer + 8, data, length);
  setup->device_handle = device;
  setup->bEndpointAddress = 0;
  setup->num_bytes = 8 + length;
  sending = usb_host_transfer_submit_control(client, setup) == ESP_OK;
  if (!sending)
    fail("USB configuration failed");
}
} // namespace Instrument

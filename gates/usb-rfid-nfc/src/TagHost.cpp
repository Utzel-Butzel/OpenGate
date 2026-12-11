#include "TagHost.h"
#include <Arduino.h>
#include <KeyboardScan.h>
#include <esp_timer.h>
#include <usb/usb_host.h>

namespace TagHost {
namespace {
using namespace Reader;
usb_host_client_handle_t client;
usb_device_handle_t device;
usb_transfer_t *setupTransfer, *input, *output, *pending;
Interface iface;
bool claimed, gone, stopped;
Command command;
uint8_t seq;
int64_t nextPoll, deadline;
KeyboardScan::Decoder keyboard;
Presentation presentation;
portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
Snapshot state;

// Only the USB client task writes. Copy the complete event before serving it on Wi-Fi.
void status(const char *msg) {
  portENTER_CRITICAL(&lock);
  state.status = msg;
  portEXIT_CRITICAL(&lock);
}
void setReader(Mode mode, const char *msg) {
  portENTER_CRITICAL(&lock);
  state.mode = mode;
  state.status = msg;
  state.id[0] = 0;
  portEXIT_CRITICAL(&lock);
}
void publish(const char *id) {
  portENTER_CRITICAL(&lock);
  strcpy(state.id, id);
  ++state.sequence;
  state.status = "Tag read";
  portEXIT_CRITICAL(&lock);
}
void rejected() { status("Reader sent an unsupported identifier"); }
void keyboardId(const char *id) {
  if (validKeyboardId(id)) publish(id);
  else rejected();
}
void stop(const char *msg) {
  stopped = true;
  deadline = 0;
  keyboard.reset();
  setReader(iface.mode, msg);
}
void submit(usb_transfer_t *t, uint8_t ep, size_t bytes) {
  t->device_handle = device;
  t->bEndpointAddress = ep;
  t->num_bytes = bytes;
  esp_err_t err = t == setupTransfer ? usb_host_transfer_submit_control(client, t)
                                     : usb_host_transfer_submit(t);
  if (err == ESP_OK) pending = t;
  else stop("USB transfer failed. Reconnect reader.");
}
void sendCommand(Command next) {
  command = next;
  ++seq;
  size_t bytes = encode(output->data_buffer, command, seq);
  deadline = esp_timer_get_time() + 5000000;
  submit(output, iface.out, bytes);
}
void ccidReply(usb_transfer_t *t) {
  char id[33];
  Reply reply = decode(command, seq, t->data_buffer, t->actual_num_bytes, id);
  switch (reply) {
    case Reply::MoreTime:
      submit(input, iface.in, 128); // Keep the original deadline and sequence.
      return;
    case Reply::NeedsPower: sendCommand(Command::PowerOn); return;
    case Reply::Active: sendCommand(Command::Uid); return;
    case Reply::Absent:
      presentation.removed();
      status("Waiting for a tag");
      break;
    case Reply::Uid:
      if (presentation.changed(id)) publish(id);
      else status("Tag present");
      break;
    case Reply::Failed:
      status("Reader could not read this tag");
      break;
    case Reply::Malformed:
      stop("Unexpected CCID response. Reconnect reader.");
      return;
  }
  deadline = 0;
  nextPoll = esp_timer_get_time() + 300000;
}
void completed(usb_transfer_t *t) {
  pending = nullptr;
  if (gone || stopped) return;
  if (t->status != USB_TRANSFER_STATUS_COMPLETED) {
    stop("USB interrupted. Reconnect reader.");
    return;
  }
  if (t == setupTransfer) {
    deadline = 0;
    status("Waiting for a keyboard scan");
    submit(input, iface.in, iface.packet);
  } else if (t == output) {
    if (t->actual_num_bytes != t->num_bytes) stop("Incomplete USB command. Reconnect reader.");
    else submit(input, iface.in, 128);
  } else if (iface.mode == Mode::Keyboard) {
    if (t->actual_num_bytes == 8) keyboard.report(t->data_buffer, keyboardId, rejected);
    else if (t->actual_num_bytes != 0) {
      stop("Unexpected keyboard report. Check reader mode and reconnect.");
      return;
    }
    submit(input, iface.in, iface.packet);
  } else {
    ccidReply(t);
  }
}
void attach(uint8_t address) {
  if (device || usb_host_device_open(client, address, &device) != ESP_OK) return;
  stopped = false;
  const usb_config_desc_t *config;
  if (usb_host_get_active_config_descriptor(device, &config) != ESP_OK) {
    stop("Cannot read USB configuration. Reconnect reader.");
    return;
  }
  iface = discover(reinterpret_cast<const uint8_t *>(config), config->wTotalLength);
  if (iface.mode == Mode::None) {
    stop("Unsupported USB reader interface");
    return;
  }
  if (usb_host_interface_claim(client, device, iface.number, 0) != ESP_OK) {
    stop("USB reader interface unavailable. Reconnect reader.");
    return;
  }
  claimed = true;
  setReader(iface.mode, "Starting reader");
  if (iface.mode == Mode::Keyboard) {
    const uint8_t boot[] = {0x21, 0x0b, 0, 0, iface.number, 0, 0, 0};
    memcpy(setupTransfer->data_buffer, boot, sizeof(boot));
    deadline = esp_timer_get_time() + 5000000;
    submit(setupTransfer, 0, sizeof(boot));
  } else {
    sendCommand(Command::Status);
  }
}
void event(const usb_host_client_event_msg_t *e, void *) {
  if (e->event == USB_HOST_CLIENT_EVENT_NEW_DEV) attach(e->new_dev.address);
  if (e->event == USB_HOST_CLIENT_EVENT_DEV_GONE && device == e->dev_gone.dev_hdl) {
    gone = true;
    setReader(Mode::None, "Waiting for a USB reader");
  }
}
void detach() {
  if (claimed) usb_host_interface_release(client, device, iface.number);
  usb_host_device_close(client, device);
  device = nullptr;
  iface = {};
  claimed = gone = stopped = false;
  deadline = nextPoll = 0;
  keyboard.reset();
  presentation.removed();
  uint8_t list[8];
  int count = 0;
  if (usb_host_device_addr_list_fill(sizeof(list), list, &count) == ESP_OK) {
    for (int i = 0; i < count && !device; ++i) attach(list[i]);
  }
}
void daemon(void *) {
  for (;;) {
    uint32_t flags;
    usb_host_lib_handle_events(portMAX_DELAY, &flags);
  }
}
void reader(void *) {
  for (;;) {
    usb_host_client_handle_events(client, pdMS_TO_TICKS(40));
    if (gone && !pending) detach();
    if (!device || gone || stopped) continue;
    int64_t now = esp_timer_get_time();
    if (deadline && now >= deadline) {
      // The host stack owns an outstanding transfer until its callback on disconnect.
      stop("Reader timed out. Reconnect reader.");
    } else if (!pending && iface.mode == Mode::Ccid && now >= nextPoll) {
      sendCommand(Command::Status);
    }
  }
}
}

Snapshot latest() {
  portENTER_CRITICAL(&lock);
  Snapshot copy = state;
  portEXIT_CRITICAL(&lock);
  return copy;
}
void begin() {
  usb_host_config_t config{};
  config.intr_flags = ESP_INTR_FLAG_LEVEL1;
  ESP_ERROR_CHECK(usb_host_install(&config));
  usb_host_client_config_t cc{};
  cc.max_num_event_msg = 8;
  cc.async.client_event_callback = event;
  ESP_ERROR_CHECK(usb_host_client_register(&cc, &client));
  ESP_ERROR_CHECK(usb_host_transfer_alloc(8, 0, &setupTransfer));
  ESP_ERROR_CHECK(usb_host_transfer_alloc(128, 0, &input));
  ESP_ERROR_CHECK(usb_host_transfer_alloc(16, 0, &output));
  setupTransfer->callback = input->callback = output->callback = completed;
  ESP_ERROR_CHECK(xTaskCreate(daemon, "usb-host", 4096, nullptr, 4, nullptr) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
  ESP_ERROR_CHECK(xTaskCreate(reader, "tag-reader", 6144, nullptr, 3, nullptr) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
}
}

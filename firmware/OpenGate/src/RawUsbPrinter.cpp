// Streams printer-ready bytes from a single TCP client to a USB Printer Class device.
#include "RawUsbPrinter.h"
#include <Arduino.h>
#include <WiFi.h>
#include <usb/usb_host.h>

namespace RawUsbPrinter {
namespace {
const Model *allowedModels;
size_t modelCount;
const Model *activeModel;
uint16_t connectedVendor, connectedProduct;
uint32_t generation;
WiFiServer server(9100);
WiFiClient streamClient;
usb_host_client_handle_t hostClient;
usb_device_handle_t printer;
usb_transfer_t *transfer;
int interfaceNumber = -1;
uint8_t outputEndpoint;
bool pending = false, disconnected = false;
bool writeFault = false;
uint8_t deferredAddress = 0;
constexpr size_t chunkSize = 1024;

usb_transfer_t *control;
bool controlPending, printerClass, queryId;
char identity[255];
int portStatus = -1;
uint32_t lastStatus;
bool rasterOwner, rasterFailed;
uint8_t staged[chunkSize];
size_t stagedLength;

void detachPrinter() {
  if (rasterOwner) rasterFailed = true;
  identity[0] = 0;
  portStatus = -1;
  printerClass = false;
  streamClient.stop();
  if (modelCount && interfaceNumber >= 0) server.end();
  if (interfaceNumber >= 0)
    usb_host_interface_release(hostClient, printer, interfaceNumber);
  if (printer) usb_host_device_close(hostClient, printer);
  printer = nullptr;
  activeModel = nullptr;
  interfaceNumber = -1;
  disconnected = false;
  writeFault = false;
}

void attachPrinter(uint8_t address) {
  if (printer || usb_host_device_open(hostClient, address, &printer) != ESP_OK) return;
  const usb_device_desc_t *device = nullptr;
  usb_host_get_device_descriptor(printer, &device);
  connectedVendor = device ? device->idVendor : 0;
  connectedProduct = device ? device->idProduct : 0;
  if (modelCount) {
    for (size_t i = 0; i < modelCount; ++i) {
      const auto &model = allowedModels[i];
      if (connectedVendor == model.vendor && connectedProduct == model.product) {
        activeModel = &model;
        break;
      }
    }
    if (!activeModel) { detachPrinter(); return; }
  }
  const usb_config_desc_t *config;
  if (usb_host_get_active_config_descriptor(printer, &config) == ESP_OK) {
    const uint8_t *p = reinterpret_cast<const uint8_t *>(config);
    const uint8_t *end = p + config->wTotalLength;
    int candidate = -1;
    bool standardInterface = false;
    while (end - p >= 2 && p[0] >= 2 && p[0] <= end - p) {
      if (p[1] == USB_B_DESCRIPTOR_TYPE_INTERFACE && p[0] >= 9) {
        standardInterface = p[5] == 7 && p[6] == 1 && (p[7] == 1 || p[7] == 2);
        bool matches = activeModel && activeModel->useInterfaceZero ? p[2] == 0 : standardInterface;
        candidate = matches && p[3] == 0 ? p[2] : -1;
      }
      if (candidate >= 0 && p[1] == USB_B_DESCRIPTOR_TYPE_ENDPOINT && p[0] >= 7 &&
          !(p[2] & 0x80) && (p[3] & 3) == 2 &&
          (!activeModel || !activeModel->requiredOutputEndpoint || p[2] == activeModel->requiredOutputEndpoint) &&
          usb_host_interface_claim(hostClient, printer, candidate, 0) == ESP_OK) {
        if (++generation == 0) ++generation;
        interfaceNumber = candidate;
        printerClass = standardInterface;
        queryId = true;
        lastStatus = millis() - 5000;
        outputEndpoint = p[2];
        if (modelCount) server.begin();
        Serial.println("USB printer ready");
        return;
      }
      p += p[0];
    }
  }
  detachPrinter();
}

void onDevice(const usb_host_client_event_msg_t *event, void *) {
  if (event->event == USB_HOST_CLIENT_EVENT_NEW_DEV) {
    if (disconnected) deferredAddress = event->new_dev.address;
    else attachPrinter(event->new_dev.address);
  }
  if (event->event == USB_HOST_CLIENT_EVENT_DEV_GONE && event->dev_gone.dev_hdl == printer)
    disconnected = true;
}

void abortJob() {
  if (rasterOwner) rasterFailed = true;
  streamClient.stop();
  if (modelCount && !writeFault) {
    writeFault = true;
    server.end();
  }
}

void onTransfer(usb_transfer_t *completed) {
  pending = false;
  if (completed->status != USB_TRANSFER_STATUS_COMPLETED ||
      completed->actual_num_bytes != completed->num_bytes) abortJob();
}

void onControl(usb_transfer_t *completed) {
  controlPending = false;
  const auto *setup = reinterpret_cast<usb_setup_packet_t *>(completed->data_buffer);
  const uint8_t *data = completed->data_buffer + sizeof(*setup);
  int size = completed->actual_num_bytes - int(sizeof(*setup));
  if (setup->bRequest == 1) {
    portStatus = completed->status == USB_TRANSFER_STATUS_COMPLETED && size == 1 ? data[0] : -1;
  } else if (completed->status == USB_TRANSFER_STATUS_COMPLETED && size >= 2) {
    int length = std::min(size, int(data[0]) * 256 + data[1]) - 2;
    for (int i = 0; i < length && i < int(sizeof(identity))-1; ++i) {
      identity[i] = data[i+2] >= 32 && data[i+2] <= 126 ? char(data[i+2]) : ' ';
      identity[i+1] = 0;
    }
  }
}

void pollStatus() {
  if (!printerClass || controlPending || (!queryId && millis() - lastStatus < 5000)) return;
  auto *setup = reinterpret_cast<usb_setup_packet_t *>(control->data_buffer);
  setup->bmRequestType = 0xa1;
  setup->bRequest = queryId ? 0 : 1;
  setup->wValue = 0;
  setup->wIndex = queryId ? interfaceNumber << 8 : interfaceNumber;
  setup->wLength = queryId ? sizeof(identity) + 1 : 1;
  if (!queryId) lastStatus = millis();
  queryId = false;
  control->device_handle = printer;
  control->num_bytes = sizeof(*setup) + setup->wLength;
  controlPending = usb_host_transfer_submit_control(hostClient, control) == ESP_OK;
}

bool submitTransfer(size_t length) {
  transfer->device_handle = printer;
  transfer->bEndpointAddress = outputEndpoint;
  transfer->num_bytes = length;
  if (usb_host_transfer_submit(transfer) != ESP_OK) {
    abortJob();
    return false;
  }
  pending = true;
  return true;
}

void usbDaemon(void *) {
  while (true) {
    uint32_t events;
    usb_host_lib_handle_events(portMAX_DELAY, &events);
    if (events & USB_HOST_LIB_EVENT_FLAGS_NO_CLIENTS) usb_host_device_free_all();
  }
}

} // namespace

uint32_t connectionFor(uint16_t vendor, uint16_t product) {
  return interfaceNumber >= 0 && !disconnected && connectedVendor == vendor && connectedProduct == product
             ? generation : 0;
}

uint32_t usbId() {
  if (interfaceNumber < 0 || disconnected) return 0;
  return (uint32_t(connectedVendor) << 16) | connectedProduct;
}

const Model *connectedModel() {
  return interfaceNumber >= 0 && !disconnected ? activeModel : nullptr;
}

const char *deviceId() { return identity[0] ? identity : "USB printer identity unavailable"; }

const char *stateReason() {
  if (!printer || disconnected) return "offline";
  if (writeFault) return "other";
  if (portStatus >= 0) {
    if (portStatus & 0x20) return "media-empty";
    if (!(portStatus & 0x08)) return "other";
    if (!(portStatus & 0x10)) return "offline";
  }
  return "none";
}

const char *status() {
  if (!printer || disconnected) return "Waiting for USB printer";
  if (writeFault) return "USB write failed. Reconnect printer before resending.";
  if (portStatus >= 0 && (portStatus & 0x20)) return "Printer out of paper";
  if (portStatus >= 0 && !(portStatus & 0x08)) return "Printer reports an error";
  if (portStatus >= 0 && !(portStatus & 0x10)) return "Printer offline";
  if (pending || rasterOwner || streamClient.connected()) return "Transferring print data";
  return activeModel && activeModel->connectedStatus ? activeModel->connectedStatus : "USB printer connected";
}

bool availableForJob() {
  return !strcmp(stateReason(), "none") && !rasterOwner && !pending &&
         !streamClient.available() && !streamClient.connected();
}

void reserveForRaster(bool active) {
  rasterOwner = active;
  rasterFailed = false;
  stagedLength = 0;
}

bool flushRaster() {
  if (!rasterOwner || rasterFailed || !printer || disconnected || writeFault) return false;
  if (!stagedLength) return true;
  memcpy(transfer->data_buffer, staged, stagedLength);
  auto length = stagedLength;
  stagedLength = 0;
  if (!submitTransfer(length)) return false;
  uint32_t start = millis();
  while (pending && !disconnected && millis() - start < 3000)
    usb_host_client_handle_events(hostClient, 1);
  if (pending || disconnected || writeFault || rasterFailed) {
    rasterFailed = true;
    if (pending && !disconnected) abortJob();
    return false;
  }
  return true;
}

bool writeRaster(const uint8_t *bytes, size_t length) {
  if (!rasterOwner || rasterFailed || !printer || disconnected || writeFault) return false;
  while (length) {
    size_t count = std::min(length, chunkSize - stagedLength);
    memcpy(staged + stagedLength, bytes, count);
    bytes += count;
    length -= count;
    stagedLength += count;
    if (stagedLength == chunkSize && !flushRaster()) return false;
  }
  return true;
}

SubmitResult submitJob(const uint8_t *bytes, size_t length) {
  if (!printer || disconnected || writeFault) return SubmitResult::Unavailable;
  if (rasterOwner || pending || streamClient.available() || streamClient.connected()) return SubmitResult::Busy;
  if (!length || length > chunkSize) return SubmitResult::TooLarge;
  memcpy(transfer->data_buffer, bytes, length);
  return submitTransfer(length) ? SubmitResult::Accepted : SubmitResult::Unavailable;
}

void begin(uint16_t vendorId, uint16_t productId) {
  static Model single;
  single = {vendorId, productId, nullptr};
  beginModels(&single, vendorId ? 1 : 0);
}

void beginModels(const Model *models, size_t count) {
  allowedModels = models;
  modelCount = count;
  usb_host_config_t config = {};
  config.intr_flags = ESP_INTR_FLAG_LEVEL1;
  ESP_ERROR_CHECK(usb_host_install(&config));
  ESP_ERROR_CHECK(xTaskCreate(usbDaemon, "usb-events", 4096, nullptr, 3, nullptr)
                  == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
  usb_host_client_config_t client = {};
  client.max_num_event_msg = 8;
  client.async.client_event_callback = onDevice;
  ESP_ERROR_CHECK(usb_host_client_register(&client, &hostClient));
  ESP_ERROR_CHECK(usb_host_transfer_alloc(chunkSize, 0, &transfer));
  transfer->callback = onTransfer;
  ESP_ERROR_CHECK(usb_host_transfer_alloc(sizeof(usb_setup_packet_t) + 256, 0, &control));
  control->callback = onControl;
  if (!modelCount) server.begin();
}

void poll() {
  usb_host_client_handle_events(hostClient, pdMS_TO_TICKS(1));
  if (pending) return;
  if (disconnected) {
    if (controlPending) return;
    detachPrinter();
    if (deferredAddress) {
      attachPrinter(deferredAddress);
      deferredAddress = 0;
    }
  }
  if (!printer || writeFault) return;
  pollStatus();
  if (rasterOwner) return;
  if (!streamClient.available() && !streamClient.connected()) streamClient = server.available();
  int available = streamClient.available();
  if (available <= 0) return;
  int length = streamClient.read(transfer->data_buffer, std::min((size_t)available, chunkSize));
  if (length <= 0) return;
  submitTransfer(length);
}
} // namespace RawUsbPrinter

// Streams printer-ready bytes from a single TCP client to a USB Printer Class device.
#include <Arduino.h>
#include <WiFi.h>
#include <usb/usb_host.h>

WiFiServer server(9100);
WiFiClient streamClient;
usb_host_client_handle_t hostClient;
usb_device_handle_t printer;
usb_transfer_t *transfer;
int interfaceNumber = -1;
uint8_t outputEndpoint;
bool pending = false, disconnected = false;
constexpr size_t chunkSize = 1024;

void detachPrinter() {
  streamClient.stop();
  if (interfaceNumber >= 0)
    usb_host_interface_release(hostClient, printer, interfaceNumber);
  if (printer) usb_host_device_close(hostClient, printer);
  printer = nullptr;
  interfaceNumber = -1;
  disconnected = false;
}

void attachPrinter(uint8_t address) {
  if (printer || usb_host_device_open(hostClient, address, &printer) != ESP_OK) return;
  const usb_config_desc_t *config;
  if (usb_host_get_active_config_descriptor(printer, &config) == ESP_OK) {
    const uint8_t *p = reinterpret_cast<const uint8_t *>(config);
    const uint8_t *end = p + config->wTotalLength;
    int candidate = -1;
    while (end - p >= 2 && p[0] >= 2 && p[0] <= end - p) {
      if (p[1] == USB_B_DESCRIPTOR_TYPE_INTERFACE && p[0] >= 9)
        candidate = (p[5] == 7 && p[6] == 1 && (p[7] == 1 || p[7] == 2) && p[3] == 0) ? p[2] : -1;
      if (candidate >= 0 && p[1] == USB_B_DESCRIPTOR_TYPE_ENDPOINT && p[0] >= 7 &&
          !(p[2] & 0x80) && (p[3] & 3) == 2 &&
          usb_host_interface_claim(hostClient, printer, candidate, 0) == ESP_OK) {
        interfaceNumber = candidate;
        outputEndpoint = p[2];
        Serial.println("USB printer ready");
        return;
      }
      p += p[0];
    }
  }
  detachPrinter();
}

void onDevice(const usb_host_client_event_msg_t *event, void *) {
  if (event->event == USB_HOST_CLIENT_EVENT_NEW_DEV) attachPrinter(event->new_dev.address);
  if (event->event == USB_HOST_CLIENT_EVENT_DEV_GONE && event->dev_gone.dev_hdl == printer)
    disconnected = true;
}

void onTransfer(usb_transfer_t *completed) {
  pending = false;
  if (completed->status != USB_TRANSFER_STATUS_COMPLETED ||
      completed->actual_num_bytes != completed->num_bytes) streamClient.stop();
}

void usbDaemon(void *) {
  while (true) {
    uint32_t events;
    usb_host_lib_handle_events(portMAX_DELAY, &events);
    if (events & USB_HOST_LIB_EVENT_FLAGS_NO_CLIENTS) usb_host_device_free_all();
  }
}

void setup() {
  Serial.begin(115200);
  usb_host_config_t config = {};
  config.intr_flags = ESP_INTR_FLAG_LEVEL1;
  ESP_ERROR_CHECK(usb_host_install(&config));
  xTaskCreate(usbDaemon, "usb-events", 4096, nullptr, 3, nullptr);
  usb_host_client_config_t client = {};
  client.max_num_event_msg = 8;
  client.async.client_event_callback = onDevice;
  ESP_ERROR_CHECK(usb_host_client_register(&client, &hostClient));
  ESP_ERROR_CHECK(usb_host_transfer_alloc(chunkSize, 0, &transfer));
  transfer->callback = onTransfer;
  WiFi.softAP("OpenGate-Print", "print-local");
  server.begin();
}

void loop() {
  usb_host_client_handle_events(hostClient, pdMS_TO_TICKS(1));
  if (pending) return;
  if (disconnected) detachPrinter();
  if (!printer) return;
  if (!streamClient.available() && !streamClient.connected()) streamClient = server.available();
  int available = streamClient.available();
  if (available <= 0) return;
  int length = streamClient.read(transfer->data_buffer, std::min((size_t)available, chunkSize));
  if (length <= 0) return;
  transfer->device_handle = printer;
  transfer->bEndpointAddress = outputEndpoint;
  transfer->num_bytes = length;
  if (usb_host_transfer_submit(transfer) == ESP_OK) pending = true;
  else streamClient.stop();
}

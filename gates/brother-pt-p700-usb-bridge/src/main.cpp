#include <Arduino.h>
#include "usb/usb_host.h"

// Brother PT-P700 USB identifiers (documented USB Printer Class)
static const uint16_t BROTHER_VID = 0x04F9;
static const uint16_t PT_P700_PID = 0x2061;

static usb_host_client_handle_t client_hdl = NULL;
static usb_device_handle_t dev_hdl = NULL;
static uint8_t ep_out_addr = 0;
static uint8_t ep_in_addr = 0;
static uint8_t printer_iface = 0;
static bool device_connected = false;
static bool interface_claimed = false;
static uint16_t connected_vid = 0;
static uint16_t connected_pid = 0;

static void parse_descriptors(const usb_config_desc_t *config_desc) {
  const uint8_t *p = (const uint8_t *)config_desc;
  int offset = 0;
  ep_out_addr = 0;
  ep_in_addr = 0;
  bool in_printer_iface = false;

  while (offset < config_desc->wTotalLength) {
    const usb_standard_desc_t *desc = (const usb_standard_desc_t *)(p + offset);
    if (desc->bLength == 0) break;

    if (desc->bDescriptorType == USB_B_DESCRIPTOR_TYPE_INTERFACE) {
      const usb_intf_desc_t *intf = (const usb_intf_desc_t *)desc;
      if (intf->bInterfaceClass == 0x07) { // USB Printer Class
        printer_iface = intf->bInterfaceNumber;
        in_printer_iface = true;
      } else {
        in_printer_iface = false;
      }
    } else if (desc->bDescriptorType == USB_B_DESCRIPTOR_TYPE_ENDPOINT && in_printer_iface) {
      const usb_ep_desc_t *ep = (const usb_ep_desc_t *)desc;
      if ((ep->bmAttributes & USB_BM_ATTRIBUTES_XFERTYPE_MASK) == USB_BM_ATTRIBUTES_XFER_BULK) {
        if (USB_EP_DESC_GET_EP_DIR(ep)) {
          ep_in_addr = ep->bEndpointAddress;
        } else {
          ep_out_addr = ep->bEndpointAddress;
        }
      }
    }
    offset += desc->bLength;
  }
}

static void client_event_cb(const usb_host_client_event_msg_t *event_msg, void *arg) {
  if (event_msg->event == USB_HOST_CLIENT_EVENT_NEW_DEV) {
    uint8_t dev_addr = event_msg->new_dev.address;
    if (usb_host_device_open(client_hdl, dev_addr, &dev_hdl) == ESP_OK) {
      const usb_device_desc_t *dev_desc = NULL;
      if (usb_host_get_device_descriptor(dev_hdl, &dev_desc) == ESP_OK && dev_desc != NULL) {
        connected_vid = dev_desc->idVendor;
        connected_pid = dev_desc->idProduct;
        Serial.printf("USB device connected: VID=0x%04X PID=0x%04X\n", connected_vid, connected_pid);
        if (connected_vid == BROTHER_VID && connected_pid == PT_P700_PID) {
          Serial.println("Matched Brother PT-P700.");
        }
      }

      const usb_config_desc_t *config_desc = NULL;
      if (usb_host_get_active_config_descriptor(dev_hdl, &config_desc) == ESP_OK && config_desc != NULL) {
        parse_descriptors(config_desc);
        if (ep_out_addr != 0) {
          if (usb_host_interface_claim(client_hdl, dev_hdl, printer_iface, 0) == ESP_OK) {
            interface_claimed = true;
            device_connected = true;
            Serial.printf("Claimed printer iface %u (OUT=0x%02X IN=0x%02X)\n", printer_iface, ep_out_addr, ep_in_addr);
          } else {
            Serial.println("Failed to claim USB Printer interface.");
          }
        } else {
          Serial.println("No bulk OUT endpoint found for USB Printer Class.");
        }
      }
    }
  } else if (event_msg->event == USB_HOST_CLIENT_EVENT_DEV_GONE) {
    Serial.println("USB device disconnected.");
    if (interface_claimed && dev_hdl != NULL) {
      usb_host_interface_release(client_hdl, dev_hdl, printer_iface);
    }
    if (dev_hdl != NULL) {
      usb_host_device_close(client_hdl, dev_hdl);
    }
    dev_hdl = NULL;
    interface_claimed = false;
    device_connected = false;
    ep_out_addr = 0;
    ep_in_addr = 0;
    connected_vid = 0;
    connected_pid = 0;
  }
}

static void xfer_cb(usb_transfer_t *transfer) {
  if (transfer->status == USB_TRANSFER_STATUS_COMPLETED) {
    if (transfer->bEndpointAddress == ep_in_addr && transfer->actual_num_bytes > 0) {
      Serial.print("RX (");
      Serial.print(transfer->actual_num_bytes);
      Serial.print(" bytes):");
      for (int i = 0; i < transfer->actual_num_bytes; i++) {
        Serial.printf(" %02X", transfer->data_buffer[i]);
      }
      Serial.println();
    } else {
      Serial.printf("TX OK (%d bytes)\n", transfer->actual_num_bytes);
    }
  } else {
    Serial.printf("USB transfer failed, status=%d\n", (int)transfer->status);
  }
  usb_host_transfer_free(transfer);
}

static bool send_bulk_out(const uint8_t *data, size_t len) {
  if (!device_connected || dev_hdl == NULL || ep_out_addr == 0) {
    Serial.println("Error: PT-P700 not connected.");
    return false;
  }
  usb_transfer_t *transfer = NULL;
  if (usb_host_transfer_alloc(len, 0, &transfer) != ESP_OK || transfer == NULL) {
    Serial.println("Error: transfer alloc failed.");
    return false;
  }
  memcpy(transfer->data_buffer, data, len);
  transfer->num_bytes = len;
  transfer->device_handle = dev_hdl;
  transfer->bEndpointAddress = ep_out_addr;
  transfer->callback = xfer_cb;
  transfer->context = NULL;
  esp_err_t err = usb_host_transfer_submit(transfer);
  if (err != ESP_OK) {
    Serial.printf("Error: transfer submit failed (%d)\n", (int)err);
    usb_host_transfer_free(transfer);
    return false;
  }
  return true;
}

static bool request_bulk_in(size_t max_len) {
  if (!device_connected || dev_hdl == NULL || ep_in_addr == 0) {
    Serial.println("Error: no bulk IN endpoint available.");
    return false;
  }
  usb_transfer_t *transfer = NULL;
  if (usb_host_transfer_alloc(max_len, 0, &transfer) != ESP_OK || transfer == NULL) {
    return false;
  }
  transfer->num_bytes = max_len;
  transfer->device_handle = dev_hdl;
  transfer->bEndpointAddress = ep_in_addr;
  transfer->callback = xfer_cb;
  transfer->context = NULL;
  esp_err_t err = usb_host_transfer_submit(transfer);
  if (err != ESP_OK) {
    usb_host_transfer_free(transfer);
    return false;
  }
  return true;
}

// Documented PT-P700 Raster Command Reference sequences
static void cmd_init_raster() {
  uint8_t buf[105];
  memset(buf, 0x00, 100);        // Invalidate: 100 null bytes
  buf[100] = 0x1B; buf[101] = 0x40; // Initialize: ESC @
  buf[102] = 0x1B; buf[103] = 0x69; buf[104] = 0x61; // Switch dynamic command mode
  // Append 0x01 for Raster mode
  uint8_t init_seq[106];
  memcpy(init_seq, buf, 105);
  init_seq[105] = 0x01;
  Serial.println("Sending documented PT-P700 raster init...");
  send_bulk_out(init_seq, sizeof(init_seq));
}

static void cmd_status_request() {
  const uint8_t req[] = { 0x1B, 0x69, 0x53 }; // ESC i S: Status information request
  Serial.println("Sending ESC i S status request...");
  if (send_bulk_out(req, sizeof(req))) {
    request_bulk_in(32);
  }
}

static void cmd_print_blank_feed() {
  // Minimal documented sequence: 0x5A (Zero raster graphics) x 4, then 0x1A (Print with feeding)
  const uint8_t seq[] = { 0x5A, 0x5A, 0x5A, 0x5A, 0x1A };
  Serial.println("Sending minimal zero-raster print command (0x5A... 0x1A)...");
  send_bulk_out(seq, sizeof(seq));
}

static void handle_serial_command(String cmd) {
  cmd.trim();
  cmd.toUpperCase();
  if (cmd == "STATUS") {
    Serial.printf("CONNECTED: %s", device_connected ? "yes" : "no");
    if (device_connected) {
      Serial.printf(" (VID=0x%04X PID=0x%04X)", connected_vid, connected_pid);
    }
    Serial.println();
  } else if (cmd == "INIT") {
    cmd_init_raster();
  } else if (cmd == "STATUSREQ") {
    cmd_status_request();
  } else if (cmd == "PRINT") {
    cmd_print_blank_feed();
  } else if (cmd.length() > 0) {
    Serial.println("Commands: STATUS | INIT | STATUSREQ | PRINT");
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("OpenGate Brother PT-P700 USB-only ready (ESP32-S3-DevKitC-1 N16R8).");
  Serial.println("Commands: STATUS | INIT | STATUSREQ | PRINT");

  const usb_host_config_t host_config = {
    .skip_phy_setup = false,
    .intr_flags = ESP_INTR_FLAG_LEVEL1,
  };
  if (usb_host_install(&host_config) != ESP_OK) {
    Serial.println("Failed to install USB Host library.");
    return;
  }

  const usb_host_client_config_t client_config = {
    .is_synchronous = false,
    .max_num_event_msg = 5,
    .async = {
      .client_event_callback = client_event_cb,
      .callback_arg = NULL,
    },
  };
  if (usb_host_client_register(&client_config, &client_hdl) != ESP_OK) {
    Serial.println("Failed to register USB Host client.");
    return;
  }
}

void loop() {
  uint32_t event_flags = 0;
  usb_host_lib_handle_events(0, &event_flags);
  if (client_hdl != NULL) {
    usb_host_client_handle_events(client_hdl, 0);
  }

  if (Serial.available() > 0) {
    String line = Serial.readStringUntil('\n');
    handle_serial_command(line);
  }
}

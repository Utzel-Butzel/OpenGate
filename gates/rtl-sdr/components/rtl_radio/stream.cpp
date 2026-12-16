#include "stream.h"
#include "receiver.h"
#include "esphome/components/usbip/rtl_sdr.h"
#include "esp_timer.h"
#include "esp_intr_alloc.h"
#include <lwip/sockets.h>
#include <fcntl.h>
#include <unistd.h>

namespace esphome::rtl_radio {
namespace {
constexpr int block = 4096;
constexpr int depth = 5;

// USB callbacks run on this task, never on the network or library task.
struct Pipeline {
  usb_transfer_t *transfers[depth]{};
  usb_transfer_t *ready[depth]{};
  unsigned head{}, tail{}, pending{};

  bool submit(usb_transfer_t *t) {
    if (usb_host_transfer_submit(t) != ESP_OK) return false;
    ++pending;
    return true;
  }
  bool begin(Receiver &rx) {
    for (auto &t : transfers) {
      if (usb_host_transfer_alloc(block, 0, &t) != ESP_OK) return false;
      t->device_handle = rx.device;
      t->num_bytes = block;
      t->bEndpointAddress = 0x81;
      t->context = this;
      t->callback = [](usb_transfer_t *done) {
        auto &q = *static_cast<Pipeline *>(done->context);
        --q.pending;
        q.ready[q.tail++ % depth] = done;
      };
      if (!submit(t)) return false;
    }
    return true;
  }
  void stop(Receiver &rx) {
    if (pending && !rx.lost) {
      usb_host_endpoint_halt(rx.device, 0x81);
      usb_host_endpoint_flush(rx.device, 0x81);
    }
    while (pending) usb_host_client_handle_events(rx.client, pdMS_TO_TICKS(50));
    for (auto *t : transfers) if (t) usb_host_transfer_free(t);
  }
};

bool write_all(int fd, const uint8_t *bytes, size_t count) {
  while (count) {
    int sent = send(fd, bytes, count, 0);
    if (sent <= 0) return false;
    count -= sent;
    bytes += sent;
  }
  return true;
}

class Client {
  int fd_ = -1;
  Commands commands_;
 public:
  ~Client() { end(); }
  void end() {
    if (fd_ >= 0) close(fd_);
    fd_ = -1;
    monitor.connected = false;
  }
  void poll(int server, uint8_t tuner, Settings &settings) {
    int peer = accept(server, nullptr, nullptr);
    if (peer >= 0) {
      if (fd_ >= 0 || !tuner) {
        close(peer);
      } else {
        fd_ = peer;
        commands_ = {};
        monitor.connected = true;
        timeval timeout{0, 150000};
        setsockopt(fd_, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
        uint8_t header[12];
        hello(header, tuner);
        if (!write_all(fd_, header, sizeof(header))) end();
      }
    }
    const auto requested = monitor.tune.exchange(0);
    if (fd_ < 0) {
      if (requested) settings.hz = requested;
      return;
    }
    uint8_t bytes[128];
    int n = recv(fd_, bytes, sizeof(bytes), MSG_DONTWAIT);
    if (n > 0) commands_.read(settings, bytes, n);
    else if (!n || (errno != EAGAIN && errno != EWOULDBLOCK)) end();
  }
  void send_iq(usb_transfer_t *t) {
    if (fd_ >= 0 && !write_all(fd_, t->data_buffer, t->actual_num_bytes)) end();
  }
};

void receive(Receiver &rx, int server, Settings &s) {
  Client client;
  Pipeline pipe;
  monitor.state = "Initializing";
  if (!rx.open() || !rx.configure(s, true)) {
    monitor.state = "Tuner initialization failed";
    return;
  }
  monitor.state = "Waiting for samples";
  int64_t last = esp_timer_get_time(), frame = 0;
  bool running = pipe.begin(rx);
  while (running && !rx.lost) {
    usb_host_client_handle_events(rx.client, pdMS_TO_TICKS(4));
    if (rx.lost || esp_timer_get_time() - last > 2000000) break;
    client.poll(server, rx.tuner_id, s);
    if (!rx.configure(s)) {
      monitor.state = "Tuning failed";
      pipe.stop(rx);
      return;
    }
    while (pipe.head != pipe.tail) {
      auto *t = pipe.ready[pipe.head++ % depth];
      if (t->status != USB_TRANSFER_STATUS_COMPLETED || t->actual_num_bytes < frame_size) {
        running = false;
        break;
      }
      last = esp_timer_get_time();
      monitor.hz = s.hz;
      monitor.rate = s.rate;
      monitor.state = "Receiving";
      if (last - frame >= 80000) {
        monitor.publish(t->data_buffer);
        monitor.tuner = rx.tuner_id;
        frame = last;
      }
      client.send_iq(t);
      if (!pipe.submit(t)) {
        running = false;
        break;
      }
    }
  }
  pipe.stop(rx);
  monitor.state = "USB stream stopped";
}

void run() {
  static Receiver rx;
  Settings settings;
  usb_host_config_t host{};
  host.intr_flags = ESP_INTR_FLAG_LEVEL1;
  host.root_port_unpowered = true;
  host.enum_filter_cb = [](const usb_device_desc_t *d, uint8_t *config) {
    *config = 1;
    return usbip::rtl_sdr_device(d->idVendor, d->idProduct);
  };
  if (usb_host_install(&host) != ESP_OK) return;
  if (xTaskCreate([](void *) {
        uint32_t events;
        for (;;) usb_host_lib_handle_events(portMAX_DELAY, &events);
      }, "rtl-usb", 4096, nullptr, 6, nullptr) != pdPASS) return;

  usb_host_client_config_t config{};
  config.max_num_event_msg = 5;
  config.async.callback_arg = &rx;
  config.async.client_event_callback = [](const usb_host_client_event_msg_t *e, void *context) {
    auto &receiver = *static_cast<Receiver *>(context);
    if (e->event == USB_HOST_CLIENT_EVENT_NEW_DEV) receiver.address = e->new_dev.address;
    if (e->event == USB_HOST_CLIENT_EVENT_DEV_GONE) receiver.lost = true;
  };
  if (usb_host_client_register(&config, &rx.client) != ESP_OK ||
      usb_host_lib_set_root_port_power(true) != ESP_OK) return;

  int server = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  sockaddr_in local{};
  local.sin_family = AF_INET;
  local.sin_port = htons(1234);
  if (server < 0 || bind(server, reinterpret_cast<sockaddr *>(&local), sizeof(local)) ||
      listen(server, 1) || fcntl(server, F_SETFL, O_NONBLOCK) < 0) {
    if (server >= 0) close(server);
    return;
  }
  monitor.state = "Connect an RTL-SDR";
  for (;;) {
    usb_host_client_handle_events(rx.client, pdMS_TO_TICKS(100));
    if (!rx.address) {
      int peer = accept(server, nullptr, nullptr);
      if (peer >= 0) close(peer);
      continue;
    }
    const auto address = rx.address;
    receive(rx, server, settings);
    rx.close();
    monitor.tuner = 0;
    monitor.tune = 0;
    if (rx.lost) monitor.state = "Connect an RTL-SDR";
    if (rx.address == address) rx.address = 0;
    settings = {};
  }
}
}

void stream_task(void *) {
  run();
  monitor.state = "Receiver startup failed";
  vTaskDelete(nullptr);
}
}

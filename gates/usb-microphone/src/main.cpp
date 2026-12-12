#include <Arduino.h>
#include <GateImprov.h>
#include <USB_STREAM.h>
#include <WiFi.h>
#include <esp_http_server.h>
#include "Wave.h"
#include "Page.h"

namespace {
constexpr int mutePin = 4;
constexpr size_t capacity = 64 * 1024;
uint8_t *pcm;
SemaphoreHandle_t lock;
struct Capture {
  size_t end = 0, queued = 0;
  uint32_t epoch = 0, last = 0, overflows = 0;
  uint8_t channels = 0;
  bool active = false, muted = false, fresh = false;
} audio;
bool started = false;

void resetSession() {
  ++audio.epoch;
  audio.queued = 0;
  audio.active = audio.fresh = false;
}

void usbState(usb_stream_state_t event, void *) {
  uint8_t channels = 0;
  if (event == STREAM_CONNECTED) {
    size_t count = 0, index = 0;
    if (uac_frame_size_list_get(STREAM_UAC_MIC, nullptr, &count, &index) == ESP_OK &&
        count && count <= 255 && index < count) {
      auto *formats = static_cast<uac_frame_size_t *>(calloc(count, sizeof(uac_frame_size_t)));
      if (formats && uac_frame_size_list_get(STREAM_UAC_MIC, formats, nullptr, nullptr) == ESP_OK) {
        const auto &selected = formats[index];
        if (selected.bit_resolution == 16 && selected.samples_frequence == Wave::rate &&
            (selected.ch_num == 1 || selected.ch_num == 2)) channels = selected.ch_num;
      }
      free(formats);
    }
  }
  xSemaphoreTake(lock, portMAX_DELAY);
  resetSession();
  audio.channels = channels;
  xSemaphoreGive(lock);
}

// The USB callback never waits for a network consumer.
void receive(mic_frame_t *frame, void *) {
  if (frame->bit_resolution != 16 || frame->samples_frequence != Wave::rate ||
      !frame->data_bytes || frame->data_bytes > capacity || !xSemaphoreTake(lock, 0)) return;
  size_t n = frame->data_bytes;
  if (!audio.muted && audio.channels && n % (audio.channels * 2) == 0) {
    audio.last = millis();
    audio.fresh = true;
    if (audio.active) {
      size_t first = std::min(n, capacity - audio.end);
      memcpy(pcm + audio.end, frame->data, first);
      memcpy(pcm, static_cast<uint8_t *>(frame->data) + first, n - first);
      audio.end = (audio.end + n) % capacity;
      if (audio.queued + n > capacity) ++audio.overflows;
      audio.queued = std::min(capacity, audio.queued + n);
    }
  }
  xSemaphoreGive(lock);
}

bool ready() {
  return audio.fresh && !audio.muted && millis() - audio.last < 1000;
}

esp_err_t status(httpd_req_t *req) {
  xSemaphoreTake(lock, portMAX_DELAY);
  Capture state = audio;
  bool live = ready();
  xSemaphoreGive(lock);
  char json[192];
  snprintf(json, sizeof(json),
           "{\"ready\":%s,\"muted\":%s,\"streaming\":%s,\"channels\":%u,\"overflows\":%lu,\"started\":%s}",
           live ? "true" : "false", state.muted ? "true" : "false", state.active ? "true" : "false",
           state.channels, (unsigned long)state.overflows, started ? "true" : "false");
  httpd_resp_set_type(req, "application/json");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  return httpd_resp_sendstr(req, json);
}

// Port 81 has its own HTTP task and serializes consumers. Keep /status responsive.
esp_err_t stream(httpd_req_t *req) {
  xSemaphoreTake(lock, portMAX_DELAY);
  if (!ready()) {
    xSemaphoreGive(lock);
    httpd_resp_set_status(req, "503 Service Unavailable");
    return httpd_resp_sendstr(req, "Microphone unavailable");
  }
  bool live = !strncmp(req->uri, "/live.wav", 9);
  Wave::Header header(audio.channels, live);
  uint32_t epoch = audio.epoch;
  audio.active = true;
  audio.queued = 0;
  xSemaphoreGive(lock);

  httpd_resp_set_type(req, "audio/wav");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  if (!live) httpd_resp_set_hdr(req, "Content-Disposition", "attachment; filename=nt-usb.wav");
  esp_err_t result = httpd_resp_send_chunk(req, reinterpret_cast<const char *>(&header), sizeof(header));
  uint32_t remaining = header.bytes;
  static char block[4096];
  while (result == ESP_OK && (live || remaining)) {
    xSemaphoreTake(lock, portMAX_DELAY);
    if (epoch != audio.epoch || !ready()) {
      xSemaphoreGive(lock);
      result = ESP_FAIL;
      break;
    }
    size_t start = (audio.end + capacity - audio.queued) % capacity;
    size_t bytes = std::min(std::min(audio.queued, capacity - start), sizeof(block));
    if (!live) bytes = std::min<size_t>(bytes, remaining);
    memcpy(block, pcm + start, bytes);
    audio.queued -= bytes;
    xSemaphoreGive(lock);
    if (!bytes) { delay(3); continue; }
    result = httpd_resp_send_chunk(req, block, bytes);
    if (!live) remaining -= bytes;
  }
  xSemaphoreTake(lock, portMAX_DELAY);
  audio.active = false;
  audio.queued = 0;
  xSemaphoreGive(lock);
  return result == ESP_OK ? httpd_resp_send_chunk(req, nullptr, 0) : ESP_FAIL;
}

void route(httpd_handle_t server, const char *path, esp_err_t (*fn)(httpd_req_t *)) {
  httpd_uri_t uri{};
  uri.uri = path;
  uri.method = HTTP_GET;
  uri.handler = fn;
  ESP_ERROR_CHECK(httpd_register_uri_handler(server, &uri));
}
}

void setup() {
  Serial.begin(115200);
  pinMode(mutePin, INPUT_PULLUP);
  audio.muted = digitalRead(mutePin) == LOW;
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  GateImprov::begin(nullptr, true, false, true);
  lock = xSemaphoreCreateMutex();
  pcm = static_cast<uint8_t *>(ps_malloc(capacity));
  uac_config_t mic{};
  mic.mic_ch_num = UAC_CH_ANY;
  mic.mic_bit_resolution = 16;
  mic.mic_samples_frequence = Wave::rate;
  mic.mic_cb = receive;
  started = pcm && uac_streaming_config(&mic) == ESP_OK &&
      usb_streaming_state_register(usbState, nullptr) == ESP_OK && usb_streaming_start() == ESP_OK;
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.max_open_sockets = 4;
  config.lru_purge_enable = true;
  httpd_handle_t server;
  ESP_ERROR_CHECK(httpd_start(&server, &config));
  route(server, "/", [](httpd_req_t *r) { return httpd_resp_sendstr(r, page); });
  route(server, "/status", status);
  config.server_port = 81;
  ++config.ctrl_port;
  config.send_wait_timeout = 2;
  config.max_open_sockets = 1;
  ESP_ERROR_CHECK(httpd_start(&server, &config));
  route(server, "/live.wav", stream);
  route(server, "/sample.wav", stream);
}

void loop() {
  bool muted = digitalRead(mutePin) == LOW;
  xSemaphoreTake(lock, portMAX_DELAY);
  if (muted != audio.muted) {
    audio.muted = muted;
    resetSession();
  }
  xSemaphoreGive(lock);
  GateImprov::poll();
  delay(3);
}

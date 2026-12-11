#include <Arduino.h>
#include <GateImprov.h>
#include <USB_STREAM.h>
#include <WiFi.h>
#include <esp_http_server.h>
#include <esp_timer.h>

namespace {
constexpr size_t frameCapacity = 192 * 1024;
constexpr int64_t frameTimeoutUs = 3000000;
StaticSemaphore_t mutexStorage;
SemaphoreHandle_t frameMutex;
uint8_t *latestJpeg, *snapshotBuffer, *streamBuffer;
const char *startupError = nullptr;
bool cameraConnected = false;

struct Frame {
  size_t bytes = 0;
  uint32_t width = 0, height = 0, sequence = 0;
  int64_t receivedAt = 0;
};
Frame latest;

void cameraState(usb_stream_state_t event, void *) {
  xSemaphoreTake(frameMutex, portMAX_DELAY);
  cameraConnected = event == STREAM_CONNECTED;
  latest.bytes = 0;
  xSemaphoreGive(frameMutex);
}

void receiveFrame(uvc_frame_t *frame, void *) {
  auto *data = static_cast<const uint8_t *>(frame->data);
  const size_t size = frame->data_bytes;
  if (frame->frame_format != UVC_FRAME_FORMAT_MJPEG || !data || size < 4 ||
      size > frameCapacity || data[0] != 0xff || data[1] != 0xd8) return;
  // Some webcams pad the final payload after the JPEG end marker.
  size_t end = size;
  while (end > 3 && !(data[end - 2] == 0xff && data[end - 1] == 0xd9)) --end;
  if (end < 4 || xSemaphoreTake(frameMutex, 0) != pdTRUE) return;
  if (cameraConnected) {
    memcpy(latestJpeg, data, end);
    latest.bytes = end;
    latest.width = frame->width;
    latest.height = frame->height;
    latest.receivedAt = esp_timer_get_time();
    ++latest.sequence;
  }
  xSemaphoreGive(frameMutex);
}

void startCamera() {
  // The driver copies USB payloads out of internal DMA buffers. Large frame
  // buffers can live in PSRAM, including one private copy per HTTP server.
  auto *buffers = static_cast<uint8_t *>(ps_malloc(6 * frameCapacity));
  if (!buffers) {
    startupError = "Camera buffers unavailable. Check for an octal PSRAM board.";
    return;
  }
  uvc_config_t config{};
  config.format = UVC_FORMAT_MJPEG;
  config.frame_width = FRAME_RESOLUTION_ANY;
  config.frame_height = FRAME_RESOLUTION_ANY;
  config.frame_interval = FRAME_INTERVAL_FPS_15;
  config.xfer_buffer_size = config.frame_buffer_size = frameCapacity;
  config.xfer_buffer_a = buffers;
  config.xfer_buffer_b = buffers + frameCapacity;
  config.frame_buffer = buffers + 2 * frameCapacity;
  config.frame_cb = receiveFrame;
  latestJpeg = buffers + 3 * frameCapacity;
  snapshotBuffer = buffers + 4 * frameCapacity;
  streamBuffer = buffers + 5 * frameCapacity;

  esp_err_t err = uvc_streaming_config(&config);
  if (err == ESP_OK) err = usb_streaming_state_register(cameraState, nullptr);
  if (err == ESP_OK) err = usb_streaming_start();
  if (err != ESP_OK) {
    Serial.printf("USB host startup: %s\n", esp_err_to_name(err));
    startupError = "USB host startup failed. Check the UART log.";
  }
}

// A socket write can take seconds. Copy under the lock and send after release.
Frame readFrame(uint8_t *dest, const uint32_t *previous = nullptr) {
  xSemaphoreTake(frameMutex, portMAX_DELAY);
  Frame frame = latest;
  if (esp_timer_get_time() - frame.receivedAt > frameTimeoutUs) frame.bytes = 0;
  if (dest && frame.bytes && (!previous || frame.sequence != *previous))
    memcpy(dest, latestJpeg, frame.bytes);
  xSemaphoreGive(frameMutex);
  return frame;
}

esp_err_t unavailable(httpd_req_t *req) {
  httpd_resp_set_status(req, "503 Service Unavailable");
  httpd_resp_set_type(req, "text/plain");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  return httpd_resp_sendstr(req, startupError ? startupError : "No fresh MJPEG frame.");
}

esp_err_t snapshot(httpd_req_t *req) {
  Frame frame = readFrame(snapshotBuffer);
  if (!frame.bytes) return unavailable(req);
  httpd_resp_set_type(req, "image/jpeg");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  return httpd_resp_send(req, reinterpret_cast<char *>(snapshotBuffer), frame.bytes);
}

esp_err_t stream(httpd_req_t *req) {
  Frame frame = readFrame(streamBuffer);
  if (!frame.bytes) return unavailable(req);
  httpd_resp_set_type(req, "multipart/x-mixed-replace; boundary=opengate-frame");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  while (frame.bytes) {
    char header[100];
    int length = snprintf(header, sizeof(header),
        "--opengate-frame\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n",
        unsigned(frame.bytes));
    if (httpd_resp_send_chunk(req, header, length) != ESP_OK ||
        httpd_resp_send_chunk(req, reinterpret_cast<char *>(streamBuffer), frame.bytes) != ESP_OK ||
        httpd_resp_send_chunk(req, "\r\n", 2) != ESP_OK) return ESP_FAIL;
    uint32_t previous = frame.sequence;
    do {
      vTaskDelay(pdMS_TO_TICKS(20));
      frame = readFrame(streamBuffer, &previous);
    } while (frame.bytes && frame.sequence == previous);
  }
  if (httpd_resp_send_chunk(req, "--opengate-frame--\r\n", HTTPD_RESP_USE_STRLEN) != ESP_OK)
    return ESP_FAIL;
  return httpd_resp_send_chunk(req, nullptr, 0);
}

esp_err_t status(httpd_req_t *req) {
  xSemaphoreTake(frameMutex, portMAX_DELAY);
  Frame frame = latest;
  bool connected = cameraConnected;
  xSemaphoreGive(frameMutex);
  bool fresh = frame.bytes && esp_timer_get_time() - frame.receivedAt <= frameTimeoutUs;
  const char *state = startupError;
  if (!state) {
    if (fresh) state = "Streaming";
    else if (connected) state = "USB connected. Waiting for a usable MJPEG frame.";
    else state = "Waiting for a Full-Speed MJPEG webcam.";
  }
  char json[240];
  snprintf(json, sizeof(json),
      "{\"message\":\"%s\",\"live\":%s,\"frames\":%lu,\"width\":%lu,\"height\":%lu}",
      state, fresh ? "true" : "false", (unsigned long)frame.sequence,
      fresh ? (unsigned long)frame.width : 0UL, fresh ? (unsigned long)frame.height : 0UL);
  httpd_resp_set_type(req, "application/json");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  return httpd_resp_sendstr(req, json);
}

esp_err_t indexPage(httpd_req_t *req) {
  httpd_resp_set_type(req, "text/html; charset=utf-8");
  return httpd_resp_sendstr(req, R"HTML(<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>USB Webcam to Wi-Fi</title>
<style>body{font:1rem system-ui;max-width:48rem;margin:auto;padding:1.2rem}img{display:block;max-width:100%;margin-top:1rem}a,button{margin-right:1rem}button{font:inherit}</style>
<h1>USB Webcam to Wi-Fi</h1><p id="state" role="status">Checking camera…</p>
<button id="play" disabled>Start live view</button><a href="/snapshot.jpg">JPEG snapshot</a>
<img id="video" alt="" hidden>
<script>
const play = document.querySelector('#play'), video = document.querySelector('#video');
function stop() { video.removeAttribute('src'); video.hidden = true; play.textContent = 'Start live view'; }
play.onclick = () => {
  if (video.hasAttribute('src')) { stop(); return; }
  const url = new URL('/stream', location.href); url.port = '81';
  video.hidden = false; video.src = url.href; play.textContent = 'Stop live view';
};
video.onerror = stop;
async function refresh() {
  try {
    const s = await (await fetch('/status', {cache:'no-store'})).json();
    document.querySelector('#state').textContent = s.live ? s.width+' × '+s.height+' · '+s.frames+' frames' : s.message;
    play.disabled = !s.live;
    if (!s.live) stop();
  } catch { stop(); play.disabled = true; document.querySelector('#state').textContent = 'Gate unreachable'; }
  setTimeout(refresh, 1500);
}
refresh();
</script></html>)HTML");
}

void serve(httpd_handle_t server, const char *path, esp_err_t (*handler)(httpd_req_t *)) {
  httpd_uri_t route{};
  route.uri = path;
  route.method = HTTP_GET;
  route.handler = handler;
  ESP_ERROR_CHECK(httpd_register_uri_handler(server, &route));
}

void startWeb() {
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.max_open_sockets = 4;
  config.lru_purge_enable = true;
  config.send_wait_timeout = 2;
  httpd_handle_t server;
  ESP_ERROR_CHECK(httpd_start(&server, &config));
  serve(server, "/", indexPage);
  serve(server, "/status", status);
  serve(server, "/snapshot.jpg", snapshot);

  // The long-running stream handler has its own server task.
  config.server_port = 81;
  ++config.ctrl_port;
  config.max_open_sockets = 1;
  ESP_ERROR_CHECK(httpd_start(&server, &config));
  serve(server, "/stream", stream);
}
}

void setup() {
  Serial.begin(115200);
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  GateImprov::begin(nullptr, true, false, true);
  frameMutex = xSemaphoreCreateMutexStatic(&mutexStorage);
  startCamera();
  startWeb();
}

void loop() {
  GateImprov::poll();
  static IPAddress lastAddress;
  IPAddress address = WiFi.localIP();
  if (address != lastAddress) {
    lastAddress = address;
    if (uint32_t(address)) Serial.printf("Webcam: http://%s/\n", address.toString().c_str());
  }
  delay(5);
}

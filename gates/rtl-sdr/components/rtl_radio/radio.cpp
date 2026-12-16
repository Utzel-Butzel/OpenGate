#include "radio.h"
#include "stream.h"
#include "esp_http_server.h"
#include "esp_system.h"
#include "nvs.h"
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include "page.h"

namespace esphome::rtl_radio {
Monitor monitor;
namespace {
portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
uint8_t frame[frame_size];
uint32_t sequence = 0;
bool usbip = false;

esp_err_t json(httpd_req_t *req, const char *body, const char *status = "200 OK") {
  httpd_resp_set_status(req, status);
  httpd_resp_set_type(req, "application/json");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  return httpd_resp_sendstr(req, body);
}

esp_err_t status(httpd_req_t *req) {
  char body[256];
  snprintf(body, sizeof(body),
    "{\"mode\":\"%s\",\"state\":\"%s\",\"connected\":%s,\"tuner\":%d,\"hz\":%u,\"rate\":%u}",
    usbip ? "usbip" : "direct", usbip ? "USB/IP mode" : monitor.state.load(),
    monitor.connected ? "true" : "false", monitor.tuner.load(),
    unsigned(monitor.hz.load()), unsigned(monitor.rate.load()));
  return json(req, body);
}
esp_err_t iq(httpd_req_t *req) {
  if (usbip || !monitor.tuner) return json(req, "{}", "503 Service Unavailable");
  uint8_t bytes[frame_size];
  portENTER_CRITICAL(&lock);
  const auto id = sequence;
  memcpy(bytes, frame, sizeof(bytes));
  portEXIT_CRITICAL(&lock);
  if (!id) return json(req, "{}", "503 Service Unavailable");
  char number[16];
  snprintf(number, sizeof(number), "%u", unsigned(id));
  httpd_resp_set_type(req, "application/octet-stream");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  httpd_resp_set_hdr(req, "X-Frame", number);
  return httpd_resp_send(req, reinterpret_cast<const char *>(bytes), sizeof(bytes));
}

esp_err_t update(httpd_req_t *req) {
  char type[32], query[40];
  if (httpd_req_get_hdr_value_str(req, "Content-Type", type, sizeof(type)) != ESP_OK ||
      strcmp(type,"application/json") || req->content_len ||
      httpd_req_get_url_query_str(req,query,sizeof(query)) != ESP_OK)
    return json(req, "{}", "400 Bad Request");
  if (strncmp(req->uri,"/tune?",6) == 0) {
    if (usbip || monitor.connected || !monitor.tuner) return json(req, "{}", "409 Conflict");
    if (strncmp(query,"hz=",3) || strlen(query+3) > 10 || strspn(query+3,"0123456789") != strlen(query+3))
      return json(req, "{}", "400 Bad Request");
    auto hz = strtoul(query+3,nullptr,10);
    if (!valid_hz(hz)) return json(req, "{}", "400 Bad Request");
    monitor.tune = hz;
    return json(req, "{\"accepted\":true}", "202 Accepted");
  }
  bool next = !strcmp(query,"value=usbip");
  if (!next && strcmp(query,"value=direct")) return json(req,"{}", "400 Bad Request");
  if (next == usbip) return json(req,"{\"restart\":false}");
  if (monitor.connected) return json(req,"{}", "409 Conflict");
  nvs_handle_t nvs;
  if (nvs_open("og_radio", NVS_READWRITE, &nvs) != ESP_OK) return json(req,"{}", "500 Internal Server Error");
  bool ok = nvs_set_u8(nvs,"usbip",next) == ESP_OK && nvs_commit(nvs) == ESP_OK;
  nvs_close(nvs);
  if (!ok) return json(req,"{}", "500 Internal Server Error");
  json(req,"{\"restart\":true}");
  vTaskDelay(pdMS_TO_TICKS(400));
  esp_restart();
}
}

void Monitor::publish(const uint8_t *iq) {
  portENTER_CRITICAL(&lock);
  memcpy(frame, iq, sizeof(frame));
  ++sequence;
  portEXIT_CRITICAL(&lock);
}

bool usbip_mode() {
  static const bool stored = [] {
    nvs_handle_t nvs;
    uint8_t value = 0;
    if (nvs_open("og_radio",NVS_READONLY,&nvs) == ESP_OK) {
      nvs_get_u8(nvs,"usbip",&value);
      nvs_close(nvs);
    }
    return value == 1;
  }();
  return stored;
}

void service(bool attached) {
  if (usbip_mode()) monitor.connected = attached;
  static httpd_handle_t http = nullptr;
  if (http) return;
  usbip = usbip_mode();
  httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
  cfg.server_port = 8080;
  cfg.ctrl_port = 32769;
  cfg.max_open_sockets = 3;
  cfg.lru_purge_enable = true;
  cfg.stack_size = 6144;
  if (httpd_start(&http, &cfg) != ESP_OK) return;
  auto route = [](const char *uri, httpd_method_t method, esp_err_t (*fn)(httpd_req_t *)) {
    httpd_uri_t handler{};
    handler.uri = uri;
    handler.method = method;
    handler.handler = fn;
    httpd_register_uri_handler(http,&handler);
  };
  route("/", HTTP_GET, [](httpd_req_t *req) {
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    return httpd_resp_sendstr(req, page);
  });
  route("/status", HTTP_GET, status);
  route("/iq", HTTP_GET, iq);
  route("/mode", HTTP_POST, update);
  route("/tune", HTTP_POST, update);
  if (!usbip && xTaskCreatePinnedToCore(stream_task, "rtl-tcp", 10240, nullptr, 5, nullptr, 1) != pdPASS)
    monitor.state = "Receiver task failed";
}
}

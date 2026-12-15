#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <GateImprov.h>
#include <dirent.h>
#include <sys/stat.h>
#include <atomic>
#include <usb/usb_host.h>
#include <usb/msc_host.h>
#include <usb/msc_host_vfs.h>
#include "Path.h"

namespace {
WebServer web(80);
msc_host_device_handle_t drive;
msc_host_vfs_handle_t volume;
std::atomic<bool> removed{false};
std::atomic<uint8_t> pending{0};
const char *state = "Insert a FAT32 drive";
uint8_t block[4096];

void event(const msc_host_event_t *e, void *) {
  if (e->event == msc_host_event_t::MSC_DEVICE_CONNECTED)
    pending = e->device.address;
  else
    removed = true;
}

void daemon(void *) {
  for (;;) {
    uint32_t flags;
    usb_host_lib_handle_events(portMAX_DELAY, &flags);
  }
}

// Only the Arduino loop owns file handles and mount lifetime. The callback
// can interrupt streaming, but cannot tear down the VFS under an open file.
void media() {
  if (removed.exchange(false)) {
    if (volume) msc_host_vfs_unregister(volume);
    if (drive) msc_host_uninstall_device(drive);
    volume = nullptr;
    drive = nullptr;
    state = "Drive removed";
  }
  if (drive) return;
  auto address = pending.exchange(0);
  if (!address) return;
  state = "USB device unavailable";
  if (msc_host_install_device(address, &drive) != ESP_OK) return;
  esp_vfs_fat_mount_config_t config{};
  config.max_files = 2;
  config.format_if_mount_failed = false;
  state = msc_host_vfs_register(drive, "/usb", &config, &volume) == ESP_OK
              ? "Drive ready"
              : "Cannot mount drive. Check FAT32 format";
}

String encode(const String &path) {
  String result;
  const char *hex = "0123456789ABCDEF";
  for (size_t i = 0; i < path.length(); ++i) {
    uint8_t c = path[i];
    if (isalnum(c) || c == '/' || c == '-' || c == '.' || c == '_')
      result += char(c);
    else {
      result += '%';
      result += hex[c >> 4];
      result += hex[c & 15];
    }
  }
  return result;
}

String escape(String name) {
  name.replace("&", "&amp;");
  name.replace("<", "&lt;");
  name.replace(">", "&gt;");
  return name;
}

void download(const String &path) {
  struct stat info;
  if (stat(path.c_str(), &info) || !S_ISREG(info.st_mode) || info.st_size < 0)
    return web.send(404, "text/plain", "File unavailable");
  FILE *file = fopen(path.c_str(), "rb");
  if (!file) return web.send(404, "text/plain", "Cannot open file");
  web.sendHeader("Content-Disposition",
                 "attachment; filename*=UTF-8''" + encode(path.substring(path.lastIndexOf('/') + 1)));
  web.sendHeader("X-Content-Type-Options", "nosniff");
  size_t left = info.st_size;
  web.setContentLength(left);
  web.send(200, "application/octet-stream", "");
  WiFiClient client = web.client();
  while (left && !removed && client.connected()) {
    size_t n = fread(block, 1, std::min(left, sizeof(block)), file);
    if (!n || client.write(block, n) != n) break;
    left -= n;
    GateImprov::poll();
    delay(1);
  }
  fclose(file);
  if (left) client.stop();
}

void serve(bool file) {
  String path = web.hasArg("path") ? web.arg("path") : "/";
  web.sendHeader("Cache-Control", "no-store");
  if (!Files::valid(path.c_str(), path.length())) return web.send(400, "text/plain", "Invalid path");
  if (!volume || removed)
    return web.send(503, "text/plain", String(state) + ". Refresh after connecting a drive.");
  String full = "/usb" + path;
  if (file) return download(full);
  DIR *dir = opendir(full.c_str());
  if (!dir) return web.send(404, "text/plain", "Folder unavailable");
  web.setContentLength(CONTENT_LENGTH_UNKNOWN);
  web.send(200, "text/html; charset=utf-8", R"HTML(<!doctype html><meta charset=utf-8>
<meta name=viewport content="width=device-width, initial-scale=1"><title>USB files · OpenGate</title>
<style>body{font:16px/1.5 system-ui;color:#172e47;max-width:42rem;margin:6vh auto;padding:1rem;overflow-wrap:anywhere}
a{display:block;color:#154da0;padding:1rem 0;border-bottom:1px solid #d6e0ed}span{float:right;color:#456}</style>
<small>OPENGATE / USB FILES · READ ONLY</small>)HTML");
  web.sendContent("<h1>" + escape(path) + "</h1>");
  if (path != "/") {
    String parent = path.substring(0, path.lastIndexOf('/'));
    web.sendContent("<a href='/?path=" + encode(parent.length() ? parent : String("/")) +
                    "'>↑ Parent folder</a>");
    path += '/';
  }
  while (!removed && web.client().connected()) {
    auto *entry = readdir(dir);
    if (!entry) break;
    String child = path + entry->d_name;
    if (!Files::valid(child.c_str(), child.length())) continue;
    bool folder = entry->d_type == DT_DIR;
    web.sendContent(String("<a href='/") + (folder ? "" : "download") + "?path=" + encode(child) +
                    "'><span>" + (folder ? "Open" : "Download") + "</span>" + escape(entry->d_name) +
                    (folder ? "/" : "") + "</a>");
    GateImprov::poll();
    delay(1);
  }
  closedir(dir);
  web.sendContent("");
}
}  // namespace

void setup() {
  Serial.begin(115200);
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  GateImprov::begin(nullptr, true, false, true);
  usb_host_config_t usb{};
  usb.intr_flags = ESP_INTR_FLAG_LEVEL1;
  ESP_ERROR_CHECK(usb_host_install(&usb));
  ESP_ERROR_CHECK(xTaskCreate(daemon, "usb-host", 4096, nullptr, 4, nullptr) == pdPASS ? ESP_OK
                                                                                       : ESP_ERR_NO_MEM);
  msc_host_driver_config_t config{true, 5, 6144, tskNO_AFFINITY, event, nullptr};
  ESP_ERROR_CHECK(msc_host_install(&config));
  web.on("/", HTTP_GET, [] { serve(false); });
  web.on("/download", HTTP_GET, [] { serve(true); });
  web.on("/status", HTTP_GET, [] {
    web.send(200, "application/json",
             String("{\"state\":\"") + state + "\",\"mounted\":" + (volume ? "true" : "false") + "}");
  });
  web.begin();
}
void loop() {
  media();
  GateImprov::poll();
  web.handleClient();
  delay(2);
}

#pragma once
#include <UsbGate.h>
#include "Power.h"
// Small, read-only subset of the NUT upsd protocol for upsc. No control,
// login, shutdown, or simulated battery states. Serve one monitor at a time.
namespace Monitor {
inline WiFiServer listener(3493);
inline WiFiClient client;
inline bool started;
inline String line;
inline uint32_t active;
inline void command(const Power::Layout &layout) {
  if (line == "VER")
    return (void)client.print("OpenGate USB monitor\n");
  if (line == "NETVER")
    return (void)client.print("1.2\n");
  if (line == "LIST UPS")
    return (void)client.print("BEGIN LIST UPS\nUPS ups \"CyberPower CP1500PFCLCD\"\nEND LIST UPS\n");
  if (line == "GET UPSDESC ups")
    return (void)client.print("UPSDESC ups \"CyberPower CP1500PFCLCD\"\n");
  if (line == "LOGOUT") {
    client.print("OK Goodbye\n");
    client.stop();
    return;
  }
  bool list = line == "LIST VAR ups";
  if (!list && !line.startsWith("GET VAR ups "))
    return (void)client.print("ERR UNKNOWN-COMMAND\n");
  if (!UsbGate::online || !Bridge::sequence || millis() - Bridge::updated > 15000)
    return (void)client.print("ERR DATA-STALE\n");
  String response;
  if (list)
    response = "BEGIN LIST VAR ups\n";
  auto field = [&](const char *name, const String &value) {
    if (list || line.substring(12) == name)
      response += String("VAR ups ") + name + " \"" + value + "\"\n";
  };
  auto d = layout.data;
  field("ups.mfr", "CyberPower");
  field("ups.model", "CP1500PFCLCD");
  if (d[Power::AC] >= 0 || d[Power::Discharging] == 1)
    field("ups.status", d[Power::Discharging] == 1 ? "OB DISCHRG" : d[Power::AC] ? "OL" : "OB");
  if (d[Power::Charge] >= 0)
    field("battery.charge", String(d[Power::Charge]));
  if (d[Power::Load] >= 0)
    field("ups.load", String(d[Power::Load]));
  if (d[Power::Runtime] >= 0)
    field("battery.runtime", String(d[Power::Runtime]));
  if (list)
    response += "END LIST VAR ups\n";
  if (!response.length())
    response = "ERR VAR-NOT-SUPPORTED\n";
  client.print(response);
}
inline void poll(const Power::Layout &layout) {
  if (!WiFi.isConnected()) {
    if (started) {
      client.stop();
      listener.stop();
      started = false;
    }
    return;
  }
  if (!started) {
    listener.begin();
    started = true;
  }
  if (!client.connected()) {
    client = listener.available();
    if (!client)
      return;
    active = millis();
    line = "";
  }
  if (millis() - active > 5000) {
    client.stop();
    return;
  }
  for (int i = 0; i < 128 && client.available(); i++) {
    int b = client.read();
    if (b == '\r')
      continue;
    if (b == '\n') {
      command(layout);
      line = "";
      active = millis();
      return;
    }
    if (b < 32 || b > 126 || line.length() >= 100) {
      client.stop();
      return;
    }
    line += char(b);
  }
}
} // namespace Monitor

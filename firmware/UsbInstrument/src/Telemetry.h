#pragma once
#include "UsbGate.h"
#include <PubSubClient.h>
namespace Telemetry {
using namespace UsbGate;
inline WiFiClient socket;
inline PubSubClient broker(socket);
inline String topic;
inline unsigned sent;
inline uint32_t retry;
inline void begin(const char *id, const char *description, const char *ns) {
  topic = "opengate/" + String(id);
  String controls = String("<p>Optional MQTT · ") + topic + " on port 1883</p>" + description;
  Options::network(controls.c_str(), ns);
  socket.setTimeout(1);
  broker.setSocketTimeout(1);
  broker.setBufferSize(512);
  if (target.length())
    broker.setServer(Options::address, 1883);
}
inline void update() {
  UsbGate::update();
  if (!target.length() || !WiFi.isConnected())
    return;
  if (!broker.connected()) {
    if (!due(retry))
      return;
    retry = millis() + 15000;
    String client = "opengate-" + WiFi.macAddress();
    if (!broker.connect(client.c_str()))
      return;
    sent = 0;
  }
  broker.loop();
  if (!online)
    sent = 0;
  else if (sequence && sent != sequence && broker.publish(topic.c_str(), values.c_str()))
    sent = sequence;
}
} // namespace Telemetry

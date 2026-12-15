#pragma once
#include "esphome/components/esp32_improv/esp32_improv_component.h"
#include "ImprovProtocol.h"

namespace esphome::opengate_improv {

class ScanImprov : public esp32_improv::ESP32ImprovComponent,
                   public esp32_ble::GATTsEventHandler, public wifi::WiFiScanResultsListener {
 public:
  void setup() override {
    ESP32ImprovComponent::setup();
    wifi::global_wifi_component->add_scan_results_listener(this);
  }

  void gatts_event_handler(esp_gatts_cb_event_t event, esp_gatt_if_t, esp_ble_gatts_cb_param_t *param) override {
    if (event == ESP_GATTS_MTU_EVT) mtu_ = param->mtu.mtu;
    if (event == ESP_GATTS_DISCONNECT_EVT) {
      mtu_ = 23;
      scanning_ = false;
      if (rpc_response_) rpc_response_->set_value({});
    }
  }

  void loop() override {
    // Let ESPHome handle credential writes, malformed packets and BOOT authorization.
    if (incoming_data_.size() == 3 && incoming_data_[0] == 4 &&
        incoming_data_[1] == 0 && incoming_data_[2] == 4) {
      incoming_data_.clear();
      if (state_ != improv::STATE_AUTHORIZED) {
        set_error_(improv::ERROR_NOT_AUTHORIZED);
      } else {
        set_error_(improv::ERROR_NONE);
        scanning_ = true;
        wifi::global_wifi_component->start_scanning();
      }
    }
    ESP32ImprovComponent::loop();
    if (capabilities_ && !capabilities_->get_value().empty())
      capabilities_->get_value()[0] |= 0x04;
    if (state_ != improv::STATE_AUTHORIZED) scanning_ = false;
  }

  void on_wifi_scan_results(const wifi::wifi_scan_vector_t<wifi::WiFiScanResult> &results) override {
    if (!scanning_ || state_ != improv::STATE_AUTHORIZED) return;
    scanning_ = false;
    ImprovProtocol::WifiList list;
    for (const auto &network : results) {
      if (network.get_is_hidden()) continue;
      char rssi[6];
      snprintf(rssi, sizeof(rssi), "%d", network.get_rssi());
      // ESPHome exposes only a secured flag, not the precise authentication mode.
      list.append(network.get_ssid().c_str(), rssi, network.get_with_auth() ? "UNKNOWN" : "NO", mtu_);
    }
    auto size = list.finish();
    send_response_(std::vector<uint8_t>(list.bytes, list.bytes + size));
  }

 private:
  uint16_t mtu_{23};
  bool scanning_{false};
};
}  // namespace esphome::opengate_improv

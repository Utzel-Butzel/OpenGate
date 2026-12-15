"""Add the Wi-Fi list RPC to the pinned ESPHome Improv component."""
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import esp32_ble, esp32_improv, wifi
from esphome.const import CONF_ID
from esphome.core import CORE, coroutine_with_priority

DEPENDENCIES = ["esp32_improv", "improv_serial"]
ScanImprov = cg.esphome_ns.namespace("opengate_improv").class_(
    "ScanImprov", esp32_improv.ESP32ImprovComponent, esp32_ble.GATTsEventHandler
)
CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(esp32_ble.CONF_BLE_ID): cv.use_id(esp32_ble.ESP32BLE),
})


@coroutine_with_priority(50)
async def to_code(config):
    # Have esp32_improv construct our subclass with its existing IDs and authorizer.
    service = CORE.config["esp32_improv"][CONF_ID]
    service.type = ScanImprov
    wifi.request_wifi_scan_results_listener()
    parent = await cg.get_variable(config[esp32_ble.CONF_BLE_ID])
    esp32_ble.register_gatts_event_handler(parent, await cg.get_variable(service))

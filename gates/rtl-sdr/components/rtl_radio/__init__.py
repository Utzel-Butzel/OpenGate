import esphome.codegen as cg
import esphome.config_validation as cv

DEPENDENCIES = ["usbip", "wifi"]
CONFIG_SCHEMA = cv.Schema({})


async def to_code(config):
    cg.add_build_flag("-DOPENGATE_RTL_RADIO")

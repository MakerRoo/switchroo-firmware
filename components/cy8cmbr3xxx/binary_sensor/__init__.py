import esphome.codegen as cg
from esphome.components import binary_sensor
import esphome.config_validation as cv
from esphome.const import CONF_CHANNEL, CONF_TYPE

from .. import (
    CONF_CY8CMBR3XXX_ID,
    CY8CMBR3xxxComponent,
    cy8cmbr3xxx_ns,
    validate_channel_in_hub,
)

DEPENDENCIES = ["cy8cmbr3xxx"]

CY8CMBR3xxxBinarySensor = cy8cmbr3xxx_ns.class_(
    "CY8CMBR3xxxBinarySensor", binary_sensor.BinarySensor
)

TYPE_TOUCH = "touch"
TYPE_PROXIMITY = "proximity"

# touch: BUTTON_STAT, which on a proximity channel uses its touch_threshold.
# proximity: PROX_STAT, proximity channels only.
CONFIG_SCHEMA = binary_sensor.binary_sensor_schema(CY8CMBR3xxxBinarySensor).extend(
    {
        cv.GenerateID(CONF_CY8CMBR3XXX_ID): cv.use_id(CY8CMBR3xxxComponent),
        cv.Required(CONF_CHANNEL): cv.int_range(min=0, max=15),
        cv.Optional(CONF_TYPE, default=TYPE_TOUCH): cv.one_of(
            TYPE_TOUCH, TYPE_PROXIMITY, lower=True
        ),
    }
)


def _final_validate(config):
    return validate_channel_in_hub(config[CONF_TYPE] == TYPE_PROXIMITY)(config)


FINAL_VALIDATE_SCHEMA = _final_validate


async def to_code(config):
    var = await binary_sensor.new_binary_sensor(config)
    hub = await cg.get_variable(config[CONF_CY8CMBR3XXX_ID])
    cg.add(var.set_channel(config[CONF_CHANNEL]))
    cg.add(var.set_proximity(config[CONF_TYPE] == TYPE_PROXIMITY))
    cg.add(hub.register_listener(var))

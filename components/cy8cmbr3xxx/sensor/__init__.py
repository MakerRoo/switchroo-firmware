import esphome.codegen as cg
from esphome.components import sensor
import esphome.config_validation as cv
from esphome.const import (
    CONF_CHANNEL,
    CONF_TYPE,
    ENTITY_CATEGORY_DIAGNOSTIC,
    STATE_CLASS_MEASUREMENT,
)

from .. import (
    CONF_CY8CMBR3XXX_ID,
    CY8CMBR3xxxComponent,
    cy8cmbr3xxx_ns,
    validate_channel_in_hub,
)

DEPENDENCIES = ["cy8cmbr3xxx"]

CY8CMBR3xxxSensor = cy8cmbr3xxx_ns.class_(
    "CY8CMBR3xxxSensor", sensor.Sensor, cg.PollingComponent
)
SensorType = cy8cmbr3xxx_ns.enum("SensorType", is_class=True)

# difference_count: DIFFERENCE_COUNT_SENSORn, the signal the thresholds apply to.
# The others are the chip's debug data for one sensor at a time (SENSOR_ID):
# raw_count, baseline, and parasitic_capacitance (DEBUG_CP, the total
# capacitance in pF, which is the sensor's Cp when nothing touches it).
SENSOR_TYPES = {
    "difference_count": SensorType.DIFFERENCE_COUNT,
    "raw_count": SensorType.RAW_COUNT,
    "baseline": SensorType.BASELINE,
    "parasitic_capacitance": SensorType.PARASITIC_CAPACITANCE,
}


def _sensor_schema(config):
    unit = "pF" if config.get(CONF_TYPE) == "parasitic_capacitance" else ""
    return (
        sensor.sensor_schema(
            CY8CMBR3xxxSensor,
            unit_of_measurement=unit,
            accuracy_decimals=0,
            state_class=STATE_CLASS_MEASUREMENT,
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        )
        .extend(
            {
                cv.GenerateID(CONF_CY8CMBR3XXX_ID): cv.use_id(CY8CMBR3xxxComponent),
                cv.Required(CONF_CHANNEL): cv.int_range(min=0, max=15),
                cv.Required(CONF_TYPE): cv.enum(SENSOR_TYPES, lower=True),
            }
        )
        .extend(cv.polling_component_schema("1s"))(config)
    )


CONFIG_SCHEMA = _sensor_schema
FINAL_VALIDATE_SCHEMA = validate_channel_in_hub(False)


async def to_code(config):
    var = await sensor.new_sensor(config)
    await cg.register_component(var, config)
    await cg.register_parented(var, config[CONF_CY8CMBR3XXX_ID])
    cg.add(var.set_channel(config[CONF_CHANNEL]))
    cg.add(var.set_type(config[CONF_TYPE]))

"""ST VL53L4CD time-of-flight distance sensor, ported from ST's VL53L4CD Ultra
Lite Driver (ULD) v2.2.3 (STSW-IMG026, user manual UM2931).

The sensor ranges continuously (or autonomously, with inter_measurement set).
loop() collects each result when the chip's data-ready bit says it's there;
update() publishes the latest one. The main sensor is the distance in metres,
NaN when there is no valid target.
"""

from esphome import pins
import esphome.codegen as cg
from esphome.components import i2c, sensor
import esphome.config_validation as cv
from esphome.const import (
    CONF_ADDRESS,
    CONF_ENABLE_PIN,
    CONF_OFFSET,
    ENTITY_CATEGORY_DIAGNOSTIC,
    ICON_ARROW_EXPAND_VERTICAL,
    STATE_CLASS_MEASUREMENT,
    UNIT_METER,
)
from esphome.types import ConfigType

CODEOWNERS = ["@samturner3"]
DEPENDENCIES = ["i2c"]

vl53l4cd_ns = cg.esphome_ns.namespace("vl53l4cd")
VL53L4CDSensor = vl53l4cd_ns.class_(
    "VL53L4CDSensor", sensor.Sensor, cg.PollingComponent, i2c.I2CDevice
)

CONF_TIMING_BUDGET = "timing_budget"
CONF_INTER_MEASUREMENT = "inter_measurement"
CONF_XTALK = "xtalk"
CONF_SIGMA_THRESHOLD = "sigma_threshold"
CONF_SIGNAL_THRESHOLD = "signal_threshold"
CONF_SIGNAL_RATE = "signal_rate"
CONF_AMBIENT_RATE = "ambient_rate"
CONF_RANGE_STATUS = "range_status"

DEFAULT_ADDRESS = 0x29
UNIT_KCPS = "kcps"


def validate_timing(config: ConfigType) -> ConfigType:
    # ULD SetRangeTiming: 10-200 ms budget; an inter-measurement period, when
    # set, must be longer than the budget.
    budget = config[CONF_TIMING_BUDGET].total_milliseconds
    period = config[CONF_INTER_MEASUREMENT].total_milliseconds
    if period != 0 and period <= budget:
        raise cv.Invalid(
            f"inter_measurement must be 0 (continuous) or longer than the timing "
            f"budget ({budget} ms)",
            path=[CONF_INTER_MEASUREMENT],
        )
    return config


def validate_address(config: ConfigType) -> ConfigType:
    if config[CONF_ADDRESS] != DEFAULT_ADDRESS and CONF_ENABLE_PIN not in config:
        raise cv.Invalid(
            "An address other than 0x29 needs enable_pin: the sensor always "
            "boots at 0x29 and is re-addressed while the others are held in reset"
        )
    return config


CONFIG_SCHEMA = cv.All(
    sensor.sensor_schema(
        VL53L4CDSensor,
        unit_of_measurement=UNIT_METER,
        accuracy_decimals=3,
        state_class=STATE_CLASS_MEASUREMENT,
        icon=ICON_ARROW_EXPAND_VERTICAL,
    )
    .extend(
        {
            cv.Optional(CONF_ENABLE_PIN): pins.gpio_output_pin_schema,
            cv.Optional(CONF_TIMING_BUDGET, default="50ms"): cv.All(
                cv.positive_time_period_milliseconds,
                cv.Range(
                    min=cv.TimePeriod(milliseconds=10),
                    max=cv.TimePeriod(milliseconds=200),
                ),
            ),
            # 0 ranges back to back; otherwise the sensor sleeps between ranges.
            cv.Optional(
                CONF_INTER_MEASUREMENT, default="0ms"
            ): cv.positive_time_period_milliseconds,
            # Added to every distance, in mm (ULD SetOffset).
            cv.Optional(CONF_OFFSET, default=0): cv.int_range(min=-1024, max=1023),
            # Crosstalk from the cover glass, in kcps (ULD SetXtalk). 0 disables
            # the correction; 127 is the register's limit.
            cv.Optional(CONF_XTALK, default=0): cv.int_range(min=0, max=127),
            # Ranges with a larger sigma (mm) or a weaker signal (kcps) report
            # no target. Left at the ULD defaults when not set.
            cv.Optional(CONF_SIGMA_THRESHOLD): cv.int_range(min=1, max=16383),
            cv.Optional(CONF_SIGNAL_THRESHOLD): cv.int_range(min=8, max=524280),
            cv.Optional(CONF_SIGNAL_RATE): sensor.sensor_schema(
                unit_of_measurement=UNIT_KCPS,
                accuracy_decimals=0,
                state_class=STATE_CLASS_MEASUREMENT,
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
            cv.Optional(CONF_AMBIENT_RATE): sensor.sensor_schema(
                unit_of_measurement=UNIT_KCPS,
                accuracy_decimals=0,
                state_class=STATE_CLASS_MEASUREMENT,
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
            # The ULD's status code: 0 is a valid range (UM2931 table 4).
            cv.Optional(CONF_RANGE_STATUS): sensor.sensor_schema(
                accuracy_decimals=0,
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
        }
    )
    .extend(cv.polling_component_schema("1s"))
    .extend(i2c.i2c_device_schema(DEFAULT_ADDRESS)),
    validate_timing,
    validate_address,
)


async def to_code(config: ConfigType) -> None:
    var = await i2c.new_i2c_component(config)
    await sensor.register_sensor(var, config)

    cg.add(var.set_timing_budget(config[CONF_TIMING_BUDGET].total_milliseconds))
    cg.add(
        var.set_inter_measurement(config[CONF_INTER_MEASUREMENT].total_milliseconds)
    )
    cg.add(var.set_offset(config[CONF_OFFSET]))
    cg.add(var.set_xtalk(config[CONF_XTALK]))
    if (sigma := config.get(CONF_SIGMA_THRESHOLD)) is not None:
        cg.add(var.set_sigma_threshold(sigma))
    if (signal := config.get(CONF_SIGNAL_THRESHOLD)) is not None:
        cg.add(var.set_signal_threshold(signal))
    if CONF_ENABLE_PIN in config:
        pin = await cg.gpio_pin_expression(config[CONF_ENABLE_PIN])
        cg.add(var.set_enable_pin(pin))
    for key, setter in (
        (CONF_SIGNAL_RATE, var.set_signal_rate_sensor),
        (CONF_AMBIENT_RATE, var.set_ambient_rate_sensor),
        (CONF_RANGE_STATUS, var.set_range_status_sensor),
    ):
        if key in config:
            cg.add(setter(await sensor.new_sensor(config[key])))

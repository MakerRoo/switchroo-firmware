"""Infineon (Cypress) CY8CMBR3xxx CapSense Express touch and proximity controllers.

The chip keeps its configuration (registers 0x00-0x7F) in its own flash. This
component builds that 128-byte image at compile time from the YAML, starting
from the TRM's factory defaults, and adds the CRC. At boot it reads the chip's
image back and writes and saves it only if it differs, so the chip's flash
isn't rewritten on every boot.

Sources: CY8CMBR3xxx Registers TRM 001-91082 Rev *E (register map, the
per-model factory defaults in section 1.4) and the datasheet 001-85330 Rev *Q.
The CY8CMBR3106S isn't supported: its sliders and filter rules differ.
"""

from esphome import automation, pins
import esphome.codegen as cg
from esphome.components import i2c
import esphome.config_validation as cv
from esphome.const import (
    CONF_ADDRESS,
    CONF_CHANNEL,
    CONF_CHANNELS,
    CONF_DEBOUNCE,
    CONF_ID,
    CONF_MODEL,
    CONF_RESOLUTION,
    CONF_TYPE,
)
import esphome.final_validate as fv

CODEOWNERS = ["@samturner3"]
DEPENDENCIES = ["i2c"]
MULTI_CONF = True

CONF_CY8CMBR3XXX_ID = "cy8cmbr3xxx_id"
CONF_INTERRUPT_PIN = "interrupt_pin"
CONF_SPO0 = "spo0"
CONF_SPO1 = "spo1"
CONF_REFRESH_INTERVAL = "refresh_interval"
CONF_STATE_TIMEOUT = "state_timeout"
CONF_BUTTON_AUTO_RESET = "button_auto_reset"
CONF_PROXIMITY_AUTO_RESET = "proximity_auto_reset"
CONF_AUTOMATIC_THRESHOLD = "automatic_threshold"
CONF_EMC = "emc"
CONF_SENSITIVITY = "sensitivity"
CONF_THRESHOLD = "threshold"
CONF_TOUCH_THRESHOLD = "touch_threshold"
CONF_POSITIVE_THRESHOLD = "positive_threshold"
CONF_NEGATIVE_THRESHOLD = "negative_threshold"
CONF_WAKE_ON_APPROACH = "wake_on_approach"
CONF_FLANKING_SUPPRESSION = "flanking_suppression"
CONF_CONFIG_IMAGE_ID = "config_image_id"
CONF_PROXIMITY_FILTER = "proximity_filter"

TYPE_BUTTON = "button"
TYPE_PROXIMITY = "proximity"

cy8cmbr3xxx_ns = cg.esphome_ns.namespace("cy8cmbr3xxx")
CY8CMBR3xxxComponent = cy8cmbr3xxx_ns.class_(
    "CY8CMBR3xxxComponent", cg.PollingComponent, i2c.I2CDevice
)
ResetProximityFilterAction = cy8cmbr3xxx_ns.class_(
    "ResetProximityFilterAction",
    automation.Action,
    cg.Parented.template(CY8CMBR3xxxComponent),
)
TuneAction = cy8cmbr3xxx_ns.class_(
    "TuneAction",
    automation.Action,
    cg.Parented.template(CY8CMBR3xxxComponent),
)

# ── Register map (TRM 1.5) ──────────────────────────────────────────────────
REG_SENSOR_EN = 0x00
REG_FSS_EN = 0x02
REG_SENSITIVITY0 = 0x08
REG_BASE_THRESHOLD0 = 0x0C  # 0x0C-0x1B: BASE_THRESHOLD0/1, FINGER_THRESHOLD2-15
REG_SENSOR_DEBOUNCE = 0x1C
REG_BUTTON_HYS = 0x1D
REG_BUTTON_LBR = 0x1F
REG_BUTTON_NNT = 0x20
REG_BUTTON_NT = 0x21
REG_PROX_EN = 0x26
REG_PROX_CFG = 0x27
REG_PROX_CFG2 = 0x28
REG_PROX_TOUCH_TH0 = 0x2A  # 16 bit; TH1 at 0x2C
REG_PROX_RESOLUTION0 = 0x2E  # RESOLUTION1 at 0x2F
REG_PROX_HYS = 0x30
REG_PROX_LBR = 0x32
REG_PROX_NNT = 0x33
REG_PROX_NT = 0x34
REG_PROX_POSITIVE_TH0 = 0x35  # TH1 at 0x36
REG_PROX_NEGATIVE_TH0 = 0x39  # TH1 at 0x3A
REG_BUZZER_CFG = 0x3E
REG_BUZZER_ON_TIME = 0x3F
REG_PWM_DUTYCYCLE_CFG0 = 0x41
REG_SPO_CFG = 0x4C
REG_DEVICE_CFG0 = 0x4D
REG_DEVICE_CFG1 = 0x4E
REG_DEVICE_CFG2 = 0x4F
REG_I2C_ADDR = 0x51
REG_REFRESH_CTRL = 0x52
REG_STATE_TIMEOUT = 0x55
REG_CONFIG_CRC = 0x7E
CONFIG_DATA_LENGTH = 126  # the CRC covers 0x00-0x7D
CONFIG_IMAGE_LENGTH = 128  # data plus the CRC

# Per model: sensors (CS0..n-1), GPO count, factory SENSOR_EN and SPO_CFG,
# DEVICE_ID, and which SPO pins exist. From the TRM's tables 1.4.1-1.4.5.
MODELS = {
    "3102": dict(sensors=2, gpos=1, sensor_en=0x0003, spo_cfg=0x01, device_id=2561, spo1=False),
    "3108": dict(sensors=8, gpos=4, sensor_en=0x000F, spo_cfg=0x54, device_id=2563, spo1=True),
    "3110": dict(sensors=10, gpos=5, sensor_en=0x001F, spo_cfg=0x51, device_id=2562, spo1=True),
    "3116": dict(sensors=16, gpos=8, sensor_en=0x00FF, spo_cfg=0x45, device_id=2565, spo1=True),
}

# SPO_CFG pin functions (TRM 1.5.57). "sensor" keeps the pin a CSx input, as
# the 3102 and 3110 ship with SPO0.
SPO_FUNCTIONS = {
    "disabled": 0,
    "sensor": 1,
    "shield": 2,
    "buzzer": 3,
    "host_interrupt": 4,
    "gpo": 5,
}

# SENSITIVITYn: the capacitance that gives 50 counts. 0.1pF is the most
# sensitive.
SENSITIVITIES = {"0.1pF": 0, "0.2pF": 1, "0.3pF": 2, "0.4pF": 3}

AUTO_RESET = {"disabled": 0, "5s": 1, "20s": 2}

# The advanced low-pass filter on the proximity sensors: off, or its
# ALP_FILTER_K (TRM 1.5.31-1.5.32). Higher K filters harder: more range and
# less noise, but a slower response. One setting for both proximity channels.
PROXIMITY_FILTERS = {"off": None, "low": 4, "medium": 5, "high": 6}

# PROX_RESOLUTIONn: 0 = 16 bit ... 4 = 12 bit
RESOLUTIONS = {16: 0, 15: 1, 14: 2, 13: 3, 12: 4}


def factory_image(model: str) -> bytearray:
    """The TRM's factory default configuration for a model, CRC not set."""
    m = MODELS[model]
    img = bytearray(CONFIG_IMAGE_LENGTH)
    img[REG_SENSOR_EN] = m["sensor_en"] & 0xFF
    img[REG_SENSOR_EN + 1] = m["sensor_en"] >> 8
    # FSS_EN, TOGGLE_EN, LED_ON_EN, SENSITIVITY0-3: 0
    for i in range(min(m["sensors"], 16)):
        img[REG_BASE_THRESHOLD0 + i] = 128
    img[REG_SENSOR_DEBOUNCE] = 3
    img[REG_BUTTON_HYS] = 12
    img[REG_BUTTON_LBR] = 50
    img[REG_BUTTON_NNT] = 51
    img[REG_BUTTON_NT] = 51
    img[REG_PROX_CFG] = 0x80  # ALP filter on, no wake on approach
    img[REG_PROX_CFG2] = 5  # ALP filter K: medium
    for reg in (REG_PROX_TOUCH_TH0, REG_PROX_TOUCH_TH0 + 2):
        img[reg] = 512 & 0xFF
        img[reg + 1] = 512 >> 8
    img[REG_PROX_HYS] = 5
    img[REG_PROX_LBR] = 50
    img[REG_PROX_NNT] = 20
    img[REG_PROX_NT] = 20
    for i in range(2):
        img[REG_PROX_POSITIVE_TH0 + i] = 30
        img[REG_PROX_NEGATIVE_TH0 + i] = 30
    if model != "3102":  # no buzzer on the 3102
        img[REG_BUZZER_CFG] = 0x01
        img[REG_BUZZER_ON_TIME] = 1
    for i in range(m["gpos"]):
        img[REG_PWM_DUTYCYCLE_CFG0 + i] = 0x0F
    img[REG_SPO_CFG] = m["spo_cfg"]
    img[REG_DEVICE_CFG0] = 0x03  # median and IIR filters on
    img[REG_DEVICE_CFG1] = 0x01  # system diagnostics on
    img[REG_DEVICE_CFG2] = 0x08  # automatic thresholds on
    img[REG_I2C_ADDR] = 0x37
    img[REG_REFRESH_CTRL] = 6
    img[REG_STATE_TIMEOUT] = 10
    return img


def crc16_ccitt(data: bytes) -> int:
    """CRC16-CCITT as the chip computes CONFIG_CRC: polynomial 0x1021, seed
    0xFFFF, no reflection, no final XOR (the "CCITT-FALSE" variant)."""
    crc = 0xFFFF
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) if crc & 0x8000 else (crc << 1)
            crc &= 0xFFFF
    return crc


def build_image(config) -> bytearray:
    """The 128-byte configuration image for a validated hub config."""
    model = config[CONF_MODEL]
    img = factory_image(model)

    sensor_en = fss_en = prox_en = prox_wake = 0
    sensitivity = [0, 0, 0, 0]
    for ch in config[CONF_CHANNELS]:
        n = ch[CONF_CHANNEL]
        sensor_en |= 1 << n
        if ch[CONF_FLANKING_SUPPRESSION]:
            fss_en |= 1 << n
        sensitivity[n // 4] |= SENSITIVITIES[ch[CONF_SENSITIVITY]] << (2 * (n % 4))
        img[REG_BASE_THRESHOLD0 + n] = ch[CONF_THRESHOLD]
        if ch[CONF_TYPE] == TYPE_PROXIMITY:
            prox_en |= 1 << n
            if ch[CONF_WAKE_ON_APPROACH]:
                prox_wake |= 1 << n
            th = ch[CONF_TOUCH_THRESHOLD]
            img[REG_PROX_TOUCH_TH0 + 2 * n] = th & 0xFF
            img[REG_PROX_TOUCH_TH0 + 2 * n + 1] = th >> 8
            img[REG_PROX_RESOLUTION0 + n] = RESOLUTIONS[ch[CONF_RESOLUTION]]
            img[REG_PROX_POSITIVE_TH0 + n] = ch[CONF_POSITIVE_THRESHOLD]
            img[REG_PROX_NEGATIVE_TH0 + n] = ch[CONF_NEGATIVE_THRESHOLD]

    img[REG_SENSOR_EN] = sensor_en & 0xFF
    img[REG_SENSOR_EN + 1] = sensor_en >> 8
    img[REG_FSS_EN] = fss_en & 0xFF
    img[REG_FSS_EN + 1] = fss_en >> 8
    for i in range(4):
        img[REG_SENSITIVITY0 + i] = sensitivity[i]
    img[REG_PROX_EN] = prox_en
    k = PROXIMITY_FILTERS[config[CONF_PROXIMITY_FILTER]]
    img[REG_PROX_CFG] = (0x80 if k is not None else 0) | prox_wake
    if k is not None:
        img[REG_PROX_CFG2] = k

    spo0 = SPO_FUNCTIONS[config[CONF_SPO0]]
    spo1 = SPO_FUNCTIONS[config[CONF_SPO1]] if CONF_SPO1 in config else 0
    img[REG_SPO_CFG] = (spo1 << 4) | spo0

    img[REG_SENSOR_DEBOUNCE] = config[CONF_DEBOUNCE]
    shield = int(config[CONF_SPO0] == "shield" or config.get(CONF_SPO1) == "shield")
    img[REG_DEVICE_CFG2] = (
        (AUTO_RESET[config[CONF_PROXIMITY_AUTO_RESET]] << 6)
        | (AUTO_RESET[config[CONF_BUTTON_AUTO_RESET]] << 4)
        | (int(config[CONF_AUTOMATIC_THRESHOLD]) << 3)
        | (int(config[CONF_EMC]) << 2)
        | shield
    )
    img[REG_I2C_ADDR] = config[CONF_ADDRESS]
    img[REG_REFRESH_CTRL] = config[CONF_REFRESH_INTERVAL].total_milliseconds // 20
    img[REG_STATE_TIMEOUT] = config[CONF_STATE_TIMEOUT].total_seconds

    crc = crc16_ccitt(img[:CONFIG_DATA_LENGTH])
    # Registers are little endian (TRM 1.3): CRC LSB at 0x7E, MSB at 0x7F.
    img[REG_CONFIG_CRC] = crc & 0xFF
    img[REG_CONFIG_CRC + 1] = crc >> 8
    return img


def _refresh_interval(value):
    value = cv.positive_time_period_milliseconds(value)
    ms = value.total_milliseconds
    if ms % 20 or not 20 <= ms <= 500:
        raise cv.Invalid("refresh_interval must be a multiple of 20ms, from 20ms to 500ms")
    return value


def _channel_schema(value):
    value = cv.Schema(
        {
            cv.Required(CONF_CHANNEL): cv.int_range(min=0, max=15),
            cv.Optional(CONF_TYPE, default=TYPE_BUTTON): cv.one_of(
                TYPE_BUTTON, TYPE_PROXIMITY, lower=True
            ),
            cv.Optional(CONF_SENSITIVITY, default="0.1pF"): cv.enum(SENSITIVITIES),
            # BASE_THRESHOLDn/FINGER_THRESHOLDn: the touch threshold of a
            # button, the proximity threshold of a proximity sensor. Used when
            # automatic thresholds are off (or EMC is on).
            cv.Optional(CONF_THRESHOLD, default=128): cv.int_range(min=31, max=200),
            cv.Optional(CONF_FLANKING_SUPPRESSION, default=False): cv.boolean,
            # Proximity sensors only:
            cv.Optional(CONF_TOUCH_THRESHOLD): cv.int_range(min=62, max=65000),
            cv.Optional(CONF_RESOLUTION): cv.one_of(*RESOLUTIONS, int=True),
            cv.Optional(CONF_POSITIVE_THRESHOLD): cv.uint8_t,
            cv.Optional(CONF_NEGATIVE_THRESHOLD): cv.uint8_t,
            cv.Optional(CONF_WAKE_ON_APPROACH): cv.boolean,
        }
    )(value)
    prox_only = (
        CONF_TOUCH_THRESHOLD,
        CONF_RESOLUTION,
        CONF_POSITIVE_THRESHOLD,
        CONF_NEGATIVE_THRESHOLD,
        CONF_WAKE_ON_APPROACH,
    )
    if value[CONF_TYPE] == TYPE_BUTTON:
        for key in prox_only:
            if key in value:
                raise cv.Invalid(f"{key} only applies to proximity channels", path=[key])
        return value
    if value[CONF_CHANNEL] > 1:
        raise cv.Invalid("only channels 0 and 1 can be proximity sensors", path=[CONF_CHANNEL])
    value.setdefault(CONF_TOUCH_THRESHOLD, 512)
    value.setdefault(CONF_RESOLUTION, 16)
    value.setdefault(CONF_POSITIVE_THRESHOLD, 30)
    value.setdefault(CONF_NEGATIVE_THRESHOLD, 30)
    value.setdefault(CONF_WAKE_ON_APPROACH, False)
    if value[CONF_TOUCH_THRESHOLD] <= value[CONF_THRESHOLD]:
        # TRM 1.5.9: undefined behaviour otherwise.
        raise cv.Invalid(
            "touch_threshold must be above threshold on a proximity channel",
            path=[CONF_TOUCH_THRESHOLD],
        )
    return value


def _validate_hub(config):
    model = MODELS[config[CONF_MODEL]]
    seen = set()
    for i, ch in enumerate(config[CONF_CHANNELS]):
        n = ch[CONF_CHANNEL]
        if n >= model["sensors"]:
            raise cv.Invalid(
                f"the CY8CMBR{config[CONF_MODEL]} has channels 0-{model['sensors'] - 1}",
                path=[CONF_CHANNELS, i, CONF_CHANNEL],
            )
        if n in seen:
            raise cv.Invalid(f"channel {n} is listed twice", path=[CONF_CHANNELS, i])
        seen.add(n)
    # Factory pin functions where the YAML doesn't choose.
    config.setdefault(CONF_SPO0, _spo_name(model["spo_cfg"] & 0x07))
    if model["spo1"]:
        config.setdefault(CONF_SPO1, _spo_name(model["spo_cfg"] >> 4))
    elif CONF_SPO1 in config:
        raise cv.Invalid(f"the CY8CMBR{config[CONF_MODEL]} has no SPO1 pin", path=[CONF_SPO1])
    spos = [config[CONF_SPO0], config.get(CONF_SPO1)]
    if spos.count("host_interrupt") > 1:
        raise cv.Invalid("only one pin can be the host interrupt (datasheet)")
    if CONF_INTERRUPT_PIN in config and "host_interrupt" not in spos:
        raise cv.Invalid(
            "interrupt_pin needs spo0 or spo1 set to host_interrupt",
            path=[CONF_INTERRUPT_PIN],
        )
    if config[CONF_EMC] and "buzzer" in spos:
        raise cv.Invalid("the buzzer and EMC mode can't both be on (TRM 1.5.46)")
    return config


def _spo_name(code: int) -> str:
    for name, value in SPO_FUNCTIONS.items():
        if value == code:
            return name
    return "disabled"


CONFIG_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(CY8CMBR3xxxComponent),
            cv.GenerateID(CONF_CONFIG_IMAGE_ID): cv.declare_id(cg.uint8),
            cv.Required(CONF_MODEL): cv.one_of(*MODELS, string=True),
            cv.Optional(CONF_INTERRUPT_PIN): pins.internal_gpio_input_pin_schema,
            cv.Optional(CONF_SPO0): cv.one_of(*SPO_FUNCTIONS, lower=True),
            cv.Optional(CONF_SPO1): cv.one_of(*SPO_FUNCTIONS, lower=True),
            cv.Optional(CONF_DEBOUNCE, default=3): cv.int_range(min=1, max=15),
            cv.Optional(CONF_REFRESH_INTERVAL, default="120ms"): _refresh_interval,
            cv.Optional(CONF_STATE_TIMEOUT, default="10s"): cv.All(
                cv.positive_time_period_seconds,
                cv.Range(max=cv.TimePeriod(seconds=63)),
            ),
            cv.Optional(CONF_BUTTON_AUTO_RESET, default="disabled"): cv.one_of(
                *AUTO_RESET, lower=True
            ),
            cv.Optional(CONF_PROXIMITY_AUTO_RESET, default="disabled"): cv.one_of(
                *AUTO_RESET, lower=True
            ),
            cv.Optional(CONF_AUTOMATIC_THRESHOLD, default=True): cv.boolean,
            cv.Optional(CONF_EMC, default=False): cv.boolean,
            cv.Optional(CONF_PROXIMITY_FILTER, default="medium"): cv.one_of(
                *PROXIMITY_FILTERS, lower=True
            ),
            cv.Required(CONF_CHANNELS): cv.ensure_list(_channel_schema),
        }
    )
    .extend(cv.polling_component_schema("100ms"))
    .extend(i2c.i2c_device_schema(0x37)),
    _validate_hub,
)


def channel_config(hub_config, channel: int):
    for ch in hub_config[CONF_CHANNELS]:
        if ch[CONF_CHANNEL] == channel:
            return ch
    return None


def validate_channel_in_hub(require_proximity: bool):
    """For platforms: the channel must be enabled in the hub's `channels:`,
    and be a proximity channel if `require_proximity`."""

    def validator(config):
        full = fv.full_config.get()
        hub_path = full.get_path_for_id(config[CONF_CY8CMBR3XXX_ID])[:-1]
        hub = full.get_config_for_path(hub_path)
        ch = channel_config(hub, config[CONF_CHANNEL])
        if ch is None:
            raise cv.Invalid(
                f"channel {config[CONF_CHANNEL]} isn't in the cy8cmbr3xxx hub's channels"
            )
        if require_proximity and ch[CONF_TYPE] != TYPE_PROXIMITY:
            raise cv.Invalid(f"channel {config[CONF_CHANNEL]} isn't a proximity channel")
        return config

    return validator


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await i2c.register_i2c_device(var, config)

    image = build_image(config)
    arr = cg.static_const_array(config[CONF_CONFIG_IMAGE_ID], cg.ArrayInitializer(*image))
    cg.add(var.set_config_image(arr))
    cg.add(var.set_device_id(MODELS[config[CONF_MODEL]]["device_id"]))
    cg.add(var.set_num_sensors(MODELS[config[CONF_MODEL]]["sensors"]))
    if CONF_INTERRUPT_PIN in config:
        pin = await cg.gpio_pin_expression(config[CONF_INTERRUPT_PIN])
        cg.add(var.set_interrupt_pin(pin))


@automation.register_action(
    "cy8cmbr3xxx.reset_proximity_filter",
    ResetProximityFilterAction,
    cv.Schema(
        {
            cv.GenerateID(): cv.use_id(CY8CMBR3xxxComponent),
            cv.Required(CONF_CHANNEL): cv.int_range(min=0, max=1),
        }
    ),
    synchronous=True,
)
async def reset_proximity_filter_to_code(config, action_id, template_arg, args):
    var = cg.new_Pvariable(action_id, template_arg)
    await cg.register_parented(var, config[CONF_ID])
    cg.add(var.set_channel(config[CONF_CHANNEL]))
    return var


def _validate_tune(config):
    per_channel = (CONF_THRESHOLD, CONF_POSITIVE_THRESHOLD, CONF_NEGATIVE_THRESHOLD)
    if any(key in config for key in per_channel) and CONF_CHANNEL not in config:
        raise cv.Invalid("channel is required with a threshold")
    return config


# Changes the chip's config at run time, for tuning. Every option is optional
# and templatable; the ones given are written in one go (a flash save and a
# chip reset). Out-of-range template values are logged and skipped.
@automation.register_action(
    "cy8cmbr3xxx.tune",
    TuneAction,
    cv.All(
        cv.Schema(
            {
                cv.GenerateID(): cv.use_id(CY8CMBR3xxxComponent),
                cv.Optional(CONF_PROXIMITY_FILTER): cv.templatable(
                    cv.one_of(*PROXIMITY_FILTERS, lower=True)
                ),
                cv.Optional(CONF_REFRESH_INTERVAL): cv.templatable(_refresh_interval),
                cv.Optional(CONF_CHANNEL): cv.int_range(min=0, max=1),
                cv.Optional(CONF_THRESHOLD): cv.templatable(cv.int_range(min=31, max=200)),
                cv.Optional(CONF_POSITIVE_THRESHOLD): cv.templatable(cv.uint8_t),
                cv.Optional(CONF_NEGATIVE_THRESHOLD): cv.templatable(cv.uint8_t),
            }
        ),
        _validate_tune,
    ),
    synchronous=True,
)
async def tune_to_code(config, action_id, template_arg, args):
    var = cg.new_Pvariable(action_id, template_arg)
    await cg.register_parented(var, config[CONF_ID])
    if CONF_PROXIMITY_FILTER in config:
        cg.add(
            var.set_proximity_filter(
                await cg.templatable(config[CONF_PROXIMITY_FILTER], args, cg.std_string)
            )
        )
    if CONF_REFRESH_INTERVAL in config:
        value = config[CONF_REFRESH_INTERVAL]
        if not cg.is_template(value):
            value = value.total_milliseconds
        cg.add(var.set_refresh_interval(await cg.templatable(value, args, cg.uint32)))
    if CONF_CHANNEL in config:
        cg.add(var.set_channel(config[CONF_CHANNEL]))
    for key, setter in (
        (CONF_THRESHOLD, var.set_threshold),
        (CONF_POSITIVE_THRESHOLD, var.set_positive_threshold),
        (CONF_NEGATIVE_THRESHOLD, var.set_negative_threshold),
    ):
        if key in config:
            cg.add(setter(await cg.templatable(config[key], args, cg.uint8)))
    return var

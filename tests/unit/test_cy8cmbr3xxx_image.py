"""Unit tests for the cy8cmbr3xxx config image and CRC (no hardware needed).

Run with the ESPHome Python environment, from the repo root:
    python public/tests/unit/test_cy8cmbr3xxx_image.py
or with pytest.
"""

from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "components"))

from esphome.config_validation import TimePeriod  # noqa: E402

import cy8cmbr3xxx as c  # noqa: E402


def hub_config(**overrides):
    """A validated-looking hub config: what CONFIG_SCHEMA produces with its defaults."""
    config = {
        "model": "3116",
        "address": 0x37,
        "spo0": "gpo",
        "spo1": "host_interrupt",
        "debounce": 3,
        "refresh_interval": TimePeriod(milliseconds=120),
        "state_timeout": TimePeriod(seconds=10),
        "button_auto_reset": "disabled",
        "proximity_auto_reset": "disabled",
        "automatic_threshold": True,
        "emc": False,
        "proximity_filter": "medium",
        "channels": [],
    }
    config.update(overrides)
    return config


def button(n, **kw):
    ch = {"channel": n, "type": "button", "sensitivity": "0.1pF", "threshold": 128, "flanking_suppression": False}
    ch.update(kw)
    return ch


def proximity(n, **kw):
    ch = button(n, type="proximity")
    ch.update(touch_threshold=512, resolution=16, positive_threshold=30, negative_threshold=30, wake_on_approach=False)
    ch.update(kw)
    return ch


def test_crc_check_value():
    # The standard check value for CRC-16/CCITT-FALSE.
    assert c.crc16_ccitt(b"123456789") == 0x29B1


def test_factory_3116_matches_trm():
    """Spot checks against TRM 001-91082 Rev *E, table 1.4.5."""
    img = c.factory_image("3116")
    assert img[0x00:0x02] == bytes([0xFF, 0x00])  # SENSOR_EN: CS0-CS7
    assert all(b == 128 for b in img[0x0C:0x1C])  # BASE/FINGER_THRESHOLDn
    assert img[0x1C] == 3  # SENSOR_DEBOUNCE
    assert list(img[0x1D:0x22]) == [12, 0, 50, 51, 51]  # BUTTON_HYS, (reserved), LBR, NNT, NT
    assert img[0x27] == 0x80 and img[0x28] == 5  # PROX_CFG (ALP on), PROX_CFG2
    assert img[0x2A:0x2E] == bytes([0x00, 0x02, 0x00, 0x02])  # PROX_TOUCH_TH0/1 = 512
    assert list(img[0x30:0x35]) == [5, 0, 50, 20, 20]  # PROX_HYS, (reserved), LBR, NNT, NT
    assert list(img[0x35:0x37]) == [30, 30] and list(img[0x39:0x3B]) == [30, 30]
    assert list(img[0x3E:0x40]) == [1, 1]  # BUZZER_CFG, BUZZER_ON_TIME
    assert all(b == 0x0F for b in img[0x41:0x49])  # PWM_DUTYCYCLE_CFG0-7
    assert img[0x4C] == 0x45  # SPO_CFG: SPO1 host interrupt, SPO0 GPO
    assert list(img[0x4D:0x51]) == [0x03, 0x01, 0x08, 0x00]  # DEVICE_CFG0-3
    assert list(img[0x51:0x53]) == [0x37, 6] and img[0x55] == 10  # I2C_ADDR, REFRESH_CTRL, STATE_TIMEOUT


def test_factory_settings_rebuild_factory_image():
    """A config listing the factory settings gives back the factory image."""
    for model, sensors, spo0, spo1 in (
        ("3116", 8, "gpo", "host_interrupt"),
        ("3110", 5, "sensor", "gpo"),
        ("3108", 4, "host_interrupt", "gpo"),
    ):
        config = hub_config(model=model, spo0=spo0, spo1=spo1, channels=[button(n) for n in range(sensors)])
        img = c.build_image(config)
        assert img[: c.CONFIG_DATA_LENGTH] == c.factory_image(model)[: c.CONFIG_DATA_LENGTH], model
    config = hub_config(model="3102", spo0="sensor", channels=[button(0), button(1)])
    del config["spo1"]
    assert c.build_image(config)[:126] == c.factory_image("3102")[:126]


def test_proximity_and_buttons():
    """Two proximity inputs (CS0, CS1) and two buttons (CS2, CS3), with HI
    moved to SPO0 and SPO1 disabled."""
    config = hub_config(
        spo0="host_interrupt",
        spo1="disabled",
        proximity_auto_reset="20s",
        channels=[
            proximity(0, threshold=60, touch_threshold=0x1234, resolution=14),
            proximity(1, sensitivity="0.4pF", wake_on_approach=True),
            button(2),
            button(3, threshold=100, flanking_suppression=True),
        ],
    )
    img = c.build_image(config)
    assert img[0x00:0x02] == bytes([0x0F, 0x00])  # SENSOR_EN: CS0-CS3 only
    assert img[0x02:0x04] == bytes([0x08, 0x00])  # FSS_EN: CS3
    assert img[0x08] == 0b00_00_11_00  # SENSITIVITY0: CS1 = 3
    assert img[0x0C] == 60 and img[0x0F] == 100
    assert img[0x26] == 0x03  # PROX_EN: PS0, PS1
    assert img[0x27] == 0x82  # PROX_CFG: ALP on, PS1 wakes on approach
    assert img[0x2A:0x2C] == bytes([0x34, 0x12])  # PROX_TOUCH_TH0, little endian
    assert img[0x2E] == 2  # PROX_RESOLUTION0: 14 bit
    assert img[0x4C] == 0x04  # SPO_CFG: SPO1 off, SPO0 host interrupt
    assert img[0x4F] == 0x88  # DEVICE_CFG2: proximity auto-reset 20 s, ATH on, shield off
    assert img[0x41:0x49] == bytes([0x0F] * 8)  # GPO PWM untouched
    assert img[0x40] == 0x00  # GPO_CFG: open drain, active low (never strong drive)
    crc = c.crc16_ccitt(img[:126])
    assert img[0x7E] == crc & 0xFF and img[0x7F] == crc >> 8


def test_shield_sets_shield_en():
    img = c.build_image(hub_config(spo1="shield", spo0="host_interrupt", channels=[button(0)]))
    assert img[0x4C] == 0x24 and img[0x4F] & 0x01


def test_proximity_filter():
    chans = [proximity(0, wake_on_approach=True)]
    medium = c.build_image(hub_config(channels=chans))
    assert medium[0x27] == 0x81 and medium[0x28] == 5  # ALP on, K medium, wake on CS0
    low = c.build_image(hub_config(channels=chans, proximity_filter="low"))
    assert low[0x27] == 0x81 and low[0x28] == 4
    high = c.build_image(hub_config(channels=chans, proximity_filter="high"))
    assert high[0x28] == 6
    off = c.build_image(hub_config(channels=chans, proximity_filter="off"))
    assert off[0x27] == 0x01  # ALP off, wake on approach kept
    assert c.crc16_ccitt(off[:126]) == off[0x7E] | (off[0x7F] << 8)


if __name__ == "__main__":
    tests = [v for k, v in sorted(globals().items()) if k.startswith("test_")]
    for t in tests:
        t()
        print(f"ok  {t.__name__}")
    print(f"{len(tests)} passed")


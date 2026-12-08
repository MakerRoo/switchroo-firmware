# SwitchRoo firmware

The [ESPHome](https://esphome.io/) firmware for **SwitchRoo**, MakerRoo's
smart-switch logic board: three touch buttons, up to four relays, RGBW
backlights, sounds and haptics, and an optional mmWave radar.

- **Docs:** [docs.makerroo.com.au](https://docs.makerroo.com.au/): setup,
  every setting, Home Assistant, updates and recovery.
- **Updates:** a SwitchRoo checks
  `https://firmware.makerroo.com.au/switch/<board>/manifest.json` and offers
  new versions in Home Assistant and on its own web page.

> **Pre-production.** The only hardware so far is the v0.6.0 board lent to
> reviewers. It isn't for sale and hasn't been compliance tested. Its
> firmware is here because it's built from ESPHome, which is GPLv3.

## What's here

| Path | What it is |
|---|---|
| `packages/` | The SwitchRoo behaviour as ESPHome packages. `switch.yaml` is the core (buttons, relays, backlights); the others add to it: sounds, haptics, backlight modes, alerts, the radar, provisioning, updates and the branded web page |
| `boards/README.md` | The board contract: the component ids every board file provides, so no package names a pin |
| `review/v0.6.0/` | The v0.6.0 review units: their board file and factory firmware, without radar (`switchroo-v0-6-0.yaml`) and with it (`switchroo-v0-6-0-mw.yaml`) |
| `components/switchroo/` | Helpers the packages' lambdas use: LED effects, the colour table and the tunes |
| `components/cy8cmbr3xxx/` | Driver for the Infineon CY8CMBR3xxx capacitive touch controllers (the board's CY8CMBR3116) |
| `components/vl53l4cd/` | Driver for ST's VL53L4CD time-of-flight sensor |
| `tests/` | Build tests for the components, and unit tests |

Each release is a tag, `vX.Y.Z` (release candidates `vX.Y.Z-rcN`). Use a tag,
never `main`.

## Take control

The factory firmware has no secrets and no passwords, and follows the
[Made for ESPHome](https://esphome.io/guides/made_for_esphome/) rules. To
build your own, open the ESPHome Device Builder: the switch shows up as
discovered, and **Take control** writes a config like this one, which
builds the release your switch runs:

```yaml
substitutions:
  name: switchroo-xxxxxx
  friendly_name: SwitchRoo

packages:
  switchroo: github://MakerRoo/switchroo-firmware/review/v0.6.0/switchroo-v0-6-0-mw.yaml@v0.1.0-rc3

esphome:
  name: ${name}
  name_add_mac_suffix: false
  friendly_name: ${friendly_name}

api:
  encryption:
    key: <your key>

wifi:
  ssid: !secret wifi_ssid
  password: !secret wifi_password
```

(`switchroo-v0-6-0.yaml` for a switch without the radar.) Change anything
below the `packages:` line with ESPHome's `!extend` and `!remove`, or copy
the packages you want into your own config.

Your build keeps the **Firmware** update entity, so the switch still offers
MakerRoo's releases, and installing one replaces your build with the
factory firmware. To keep your own build, remove it and the interval that
quiets its errors:

```yaml
update:
  - id: !remove firmware_update
interval:
  - id: !remove firmware_update_quiet
```

and move to a new release by changing the tag in the `packages:` line.

## Licence

ESPHome's split: the C++ is GPLv3, everything else MIT, and the VL53L4CD
driver keeps ST's BSD-3-Clause. See [LICENSE](LICENSE).

The names SwitchRoo and MakerRoo and the MakerRoo logo aren't licensed: a
fork mustn't use them as its own name. Details in [LICENSE](LICENSE).

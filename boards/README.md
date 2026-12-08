# Board files

One file per SwitchRoo board revision, named for its hardware version
(`board_v1_0_0.yaml`). A board file holds only what differs between
revisions: the pin map, the chip, the serial console, the I2C bus, and the
driver for any part that changed. It declares the hardware under the fixed
ids below. Everything else (the packages in `../packages/`, the factory
configs, your own config) uses those ids and never names a pin, so a new
revision is one new board file and nothing else changes.

## The contract

Every board file provides these. The components are `internal: true`, so a
board file on its own shows nothing in Home Assistant or on the web page. A
package or config names and exposes what it uses with `!extend`:

```yaml
switch:
  - id: !extend relay_1
    name: "Relay 1"
    internal: false
```

| Interface | Ids | Notes |
|---|---|---|
| Identity | substitutions `board_id`, `board_version`, `board_slug` | `board_slug` builds the update manifest URL |
| Counts | substitutions `num_buttons`, `num_backlights` | strings, e.g. `"3"` |
| Relays | `relay_1` … `relay_4` (GPIO switches) | no restore mode set: the config chooses |
| Relay enable | `relay_outputs_enable` (switch) | turns the relay outputs on at boot, after the relays have their restored state. A do-nothing switch on boards without a relay buffer |
| Buttons | `touch_1` … `touch_N` (binary sensors, N = `num_buttons`) | the raw touch outputs, pressed = on |
| Hand wave | `prox_loop` (binary sensor) | on while a hand is near the board's edge loop. Never on for a board without one |
| Backlights | `backlight_strip` (addressable light), `button_1_led` … `button_N_led` (one partition per button) | SK6812 RGBW. Driving the strip paints every button and overrides the partitions |
| Status LED | `status_led_green`, `status_led_blue` (outputs); red is ESPHome's `status_led:` | common anode, already inverted: 100% is fully lit. Nothing else may write the red pin or blue: blue is Improv's setup indicator (`provisioning.yaml`). v0.4.0 and v0.5.0 also have a `status_led_red` output, for the demo |
| Sound | `buzzer_out` (output), `buzzer` (rtttl), scripts `buzzer_click`, `buzzer_edge_down`, `buzzer_edge_up`, `buzzer_set_volume`, `play_button_tone`; number `buzzer_volume` | the driver for this board's buzzer part |
| I2C | `bus_a` | the haptic driver (`drv2605`) and the other I2C parts sit on it |
| Radar | `radar_uart` (UART, 256000 baud), substitution `pin_mmwave_binary` | declared on every board; only `packages/radar.yaml` uses them, so a unit without the radar has no radar entities |
| Settings category | substitution `settings_category` | the entity category the packages give their settings (`config`) |

The `pin_*` substitutions are each board file's pin map, with the KiCad net
and the ESP32-C6 module pin beside each row. They are documentation: only
the board file itself uses them, apart from `pin_mmwave_binary`.

## Adding a board revision

1. Copy the latest board file and name it for the new hardware version.
2. Change what the hardware changed: pins, and the driver behind an id if a
   part changed. Keep every id in the table.
3. Check each pin against the schematic's netlist.
4. Build the factory configs against it.

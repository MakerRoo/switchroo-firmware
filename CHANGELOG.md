# Changelog

Firmware releases, newest first. Each is a tag in this repo and a build on [firmware.makerroo.com.au](https://firmware.makerroo.com.au/).

## 0.1.2 (2026-12-10)

- **Your own alert tunes:** paste up to three tunes (RTTTL, up to 255 characters each) into **Alert Tune Custom 1–3**, then pick **Custom 1–3** in **Alert Tune** or play them with `play_tune`. They're kept on the switch through power cuts and firmware updates, so you can add tunes without new firmware.
- **Station Chime**, a new alert tune: a short rising and falling chime, like a train station's.
- Eleven more alert tunes, all public domain: **Shave and a Haircut**, **Twinkle Twinkle**, **Happy Birthday**, **Mountain King**, **Brahms' Lullaby**, **Eine kleine Nachtmusik**, **Pop Goes the Weasel**, **Auld Lang Syne**, **Amazing Grace**, **London Bridge** and **Frère Jacques**.

## 0.1.1 (2026-12-08)

- **Identify** in an Improv app (the bell button on improv-wifi.com) now sounds the buzzer as well as flashing the blue LED: two pips after each triple flash, for 10 seconds, so you can find the switch you're setting up.

## 0.1.0 (2026-12-08)

The first release, for the v0.6.0 review units: rc3 with these changes.

- The web page's header links to the source code and the firmware files on GitHub, and its MakerRoo logo goes to makerroo.com.au.

## 0.1.0-rc3 (2026-12-08)

For the v0.6.0 review units.

- The source is public, in this repo, and the switch offers **Take control** in the ESPHome Device Builder (`dashboard_import`).
- The switch's web page has a MakerRoo header with links to the docs.

## 0.1.0-rc2 (2026-12-08)

- **Backlight Night Mode** (on with the radar): a lit button shows only while someone is at the switch, then fades out; the light stays on.
- **Backlight Approach Glow** (on with the radar): the unlit buttons glow dimly as you walk up. Colour, brightness, fade and hold are settings.
- **Approach** sensor and **Approach Distance** (radar): someone right at the switch, down to 10 cm at the radar's 0.2 m resolution.
- **Presence Drives Relay 1–4** (radar): relays that follow Presence.
- **Alert Tune** and **Alert Haptic**, with doorbell and chime tunes, and the Home Assistant actions `play_tune`, `play_rtttl`, `play_haptic` and `stop_tune`.
- **Button Sounds** turns every press sound off at once.
- The web page groups the settings into sections.

## 0.1.0-rc1 (2026-12-08)

The first factory firmware for the v0.6.0 review units: buttons, relays, backlights, sounds and haptics, the radar, Wi-Fi setup by Improv or the setup hotspot, and updates from the firmware site.

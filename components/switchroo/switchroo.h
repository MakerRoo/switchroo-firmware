#pragma once
// SwitchRoo helpers for lambdas: the named backlight colours, the buzzer tune
// table and the addressable LED effects. Loading the component (`switchroo:`)
// puts this header in esphome.h, so every lambda can call switchroo::...

#include <algorithm>
#include <cmath>
#include <string>

#include "esphome/components/light/addressable_light.h"
#include "esphome/components/light/esp_hsv_color.h"
#include "esphome/components/light/light_state.h"
#include "esphome/core/color.h"
#include "esphome/core/helpers.h"

namespace esphome {
namespace switchroo {

// ── Named backlight colours ───────────────────────────────────────────────────
// The options of the backlight colour selects (packages/backlight_colours.yaml)
// as RGBW in 0-1.
// RGB values are pre-compensated for gamma_correct: 2.8, i.e. written as
// linear^(1/2.8). Without this, mid channels collapse (0.55 -> 0.20) and
// anything warm reads as crimson. "White (W)" is the W die alone.
struct RGBW {
  float r, g, b, w;
};

inline RGBW named_colour(const std::string &name) {
  if (name == "White (RGB)") return {1.00f, 1.00f, 1.00f, 0.00f};
  if (name == "Warm White")  return {1.00f, 0.76f, 0.51f, 0.00f};
  if (name == "Red")         return {1.00f, 0.00f, 0.00f, 0.00f};
  if (name == "Amber")       return {1.00f, 0.72f, 0.00f, 0.00f};
  if (name == "Green")       return {0.00f, 1.00f, 0.00f, 0.00f};
  if (name == "Cyan")        return {0.00f, 1.00f, 1.00f, 0.00f};
  if (name == "Blue")        return {0.00f, 0.00f, 1.00f, 0.00f};
  if (name == "Purple")      return {0.81f, 0.00f, 1.00f, 0.00f};
  if (name == "Pink")        return {1.00f, 0.56f, 0.75f, 0.00f};
  return {0.00f, 0.00f, 0.00f, 1.00f};  // White (W)
}

// For writing pixels straight into an addressable light, which applies the
// same gamma table on the way out.
inline esphome::Color to_color(const RGBW &c) {
  auto u8 = [](float v) { return (uint8_t) (v * 255.0f + 0.5f); };
  return esphome::Color(u8(c.r), u8(c.g), u8(c.b), u8(c.w));
}

// Sets a light to a named colour, keeping its on/off state and brightness.
// Output RGB is color_brightness * rgb, so color_brightness 0 gives the W die
// alone: set_rgb(0, 0, 0) would not work, because the light normalises an
// all-zero RGB triple to (1, 1, 1).
inline void apply_named_colour(light::LightState *lt, const std::string &name) {
  const RGBW c = named_colour(name);
  const bool w_only = c.r == 0 && c.g == 0 && c.b == 0;
  auto call = lt->make_call();
  call.set_rgb(w_only ? 1.0f : c.r, w_only ? 1.0f : c.g, w_only ? 1.0f : c.b);
  call.set_color_brightness(w_only ? 0.0f : 1.0f);
  call.set_white(c.w);
  call.set_transition_length(0);
  call.perform();
}

// ── Buzzer tunes ──────────────────────────────────────────────────────────────
// RTTTL by tune name. Each select that plays tunes lists the names it offers.
// rtttl covers octaves 4-7; the MLT-8530 buzzer is loudest near its 2700 Hz
// resonance (octave 7). Octaves 4 and 5 are softer but loud enough (bench,
// 2026-12-10), so tunes stay at the pitch they're written in.
struct Tune {
  const char *name;
  const char *rtttl;
};

// clang-format off
inline const Tune TUNES[] = {
  // Short cues, then a few classics.
  {"Click",          "click:d=4,o=5,b=200:16e6"},
  {"Confirm",        "confirm:d=4,o=5,b=200:16e6,16a6"},
  {"Error",          "error:d=4,o=5,b=160:8a5,8e5"},
  {"Alert",          "alert:d=4,o=5,b=200:16c7,16p,16c7,16p,16c7"},
  {"Power Up",       "powerup:d=4,o=5,b=200:16c6,16e6,16g6,16c7"},
  {"Power Down",     "powerdown:d=4,o=5,b=200:16c7,16g6,16e6,16c6"},
  {"Scale",          "scale:d=8,o=5,b=180:c,d,e,f,g,a,b,c6"},
  {"Beethoven 5th",  "beethoven:d=8,o=5,b=125:g,g,g,2d#,p,f,f,f,2d"},
  {"Star Wars",      "starwars:d=4,o=5,b=45:32p,32f#,32f#,32f#,8b.,8f#6.,32e6,32d#6,32c#6,8b6.,16f#6.,32e6,32d#6,32c#6,8b6.,16f#6.,32e6,32d#6,32e6,8c#6."},
  {"Mario",          "mario:d=4,o=5,b=100:16e6,16e6,32p,8e6,16c6,8e6,8g6,8p,8g,8p"},
  {"Tetris",         "tetris:d=4,o=5,b=160:e6,8b,8c6,d6,8c6,8b,a,8a,8c6,e6,8d6,8c6,8b,8b,8c6,d6,e6,c6,a,2a"},
  {"Imperial March", "imperial:d=4,o=5,b=100:e,e,e,8c,16p,16g,e,8c,16p,16g,e,p,b,b,b,8c6,16p,16g,d#,8c,16p,16g,e,8p"},
  {"Nokia",          "nokia:d=4,o=5,b=225:8e6,8d6,f#,g#,8c#6,8b,d,e,8b,8a,c#,e,2a"},
  // Public domain or made up, in octaves 6-7.
  {"Doorbell",           "doorbell:d=2,o=7,b=90:e,c"},
  {"Doorbell Twice",     "doorbell2:d=2,o=7,b=90:e,c,4p,e,c"},
  {"Three-Tone Chime",   "chime3:d=4,o=7,b=100:g,e,2c"},
  {"Four-Tone Chime",    "chime4:d=4,o=6,b=100:g,b,d7,2g7"},
  {"Knock",              "knock:d=16,o=7,b=140:c,8p,c,4p,c,8p,c"},
  {"Westminster Chimes", "westminster:d=4,o=7,b=110:c,e,d,2g6,c,d,e,2c,e,c,d,2g6,g6,d,e,2c"},
  {"Ode to Joy",         "odetojoy:d=4,o=7,b=140:e,e,f,g,g,f,e,d,c,c,d,e,e.,8d,2d,e,e,f,g,g,f,e,d,c,c,d,e,d.,8c,2c"},
  {"Für Elise",          "furelise:d=16,o=6,b=90:e7,d#7,e7,d#7,e7,b,d7,c7,8a,p,c,e,a,8b,p,e,g#,b,8c7,p,e,e7,d#7,e7,d#7,e7,b,d7,c7,8a,p,c,e,a,8b,p,e,c7,b,4a"},
  {"Fanfare",            "fanfare:d=8,o=6,b=140:g,c7,e7,4g7,e7,2g7"},
  {"Scale (high)",       "scalehigh:d=8,o=6,b=180:c,d,e,f,g,a,b,c7,d7,e7,f7,g7,a7,b7"},
  // Octave 5 as found: loud enough on the MLT-8530 (bench, 2026-12-10).
  {"Station Chime",      "station:d=16,o=5,b=106:d,f,p,a,p,f,4d"},
  // Public domain, converted note for note from the score on each tune's
  // English Wikipedia page, at the score's octave (Mountain King up two, into
  // rtttl's range). The tempo is the score's where it gives one.
  {"Shave and a Haircut",    "shave:d=4,o=5,b=180:c,8g4,8g4,g#4,g4,p,b4,c"},
  {"Twinkle Twinkle",        "twinkle:d=4,o=5,b=120:c4,c4,g4,g4,a4,a4,2g4,f4,f4,e4,e4,d4,d4,2c4"},
  {"Happy Birthday",         "birthday:d=4,o=5,b=90:8d4.,16d4,e4,d4,g4,2f#4,8d4.,16d4,e4,d4,a4,2g4"},
  {"Mountain King",          "mtnking:d=4,o=5,b=138:8b4,8c#,8d,8e,8f#,8d,f#,8f,8c#,f,8e,8c,e,8b4,8c#,8d,8e,8f#,8d,8f#,8b,8a,8f#,8d,8f#,a"},
  {"Brahms' Lullaby",        "lullaby:d=4,o=5,b=100:8g4,8g4,a#4.,8g4,g4,a#4,p,8g4,8a#4,d#,d.,8c,c,a#4"},
  {"Eine kleine Nachtmusik", "nachtmus:d=4,o=5,b=148:g,8p,8d,g,8p,8d,8g,8d,8g,8b,d6"},
  {"Pop Goes the Weasel",    "weasel:d=4,o=5,b=126:c4,8c4,d4,8d4,8e4,8g4,8e4,c4.,c4,8c4,d4,8d4,e4.,8c4,8p,8p,c4,8c4,d4,8d4,8e4,8g4,8e4,c4.,8a4,8p,8p,d4,8f4,e4.,8c4"},
  {"Auld Lang Syne",         "auldlang:d=4,o=5,b=100:c4,f4.,8f4,f4,a4,g4.,8f4,g4,a4,f4.,8f4,a4,c,2d."},
  {"Amazing Grace",          "amazing:d=4,o=5,b=63:d4,2g4,8b4,8g4,2b4,a4,2g4,e4,2d4"},
  {"London Bridge",          "london:d=4,o=5,b=110:8c.,16d,8c,8a#4,8a4,8a#4,c,8g4,8a4,a#4,8a4,8a#4,c,8c.,16d,8c,8a#4,8a4,8a#4,c,g4,c,8a4,f4."},
  {"Frère Jacques",          "frere:d=4,o=5,b=120:f4,g4,a4,f4,f4,g4,a4,f4,a4,a#4,2c,a4,a#4,2c"},
};
// clang-format on

// The RTTTL for a tune name, or nullptr if there's no such tune.
inline const char *tune_rtttl(const std::string &name) {
  for (const auto &t : TUNES)
    if (name == t.name)
      return t.rtttl;
  return nullptr;
}


// ── Masked LED effects ────────────────────────────────────────────────────────
// Each struct holds effect state between frames. Declare
// `static switchroo::RainbowEffect fx;` inside an addressable_lambda (the
// static persists across calls) and call fx.apply(it, n): the effect only
// touches the first n LEDs.

struct RainbowEffect {
  uint8_t hue{0};
  void apply(esphome::light::AddressableLight &it, int n) {
    int sz = it.size();
    for (int i = 0; i < sz; i++)
      it[i] = (i < n) ? light::ESPHSVColor(hue + (uint8_t)(i * 255 / std::max(n, 1)), 255, 200).to_rgb()
                       : esphome::Color(0, 0, 0);
    hue++;
  }
};

struct ScanEffect {
  int pos{0}, dir{1};
  void apply(esphome::light::AddressableLight &it, int n) {
    if (n < 1) n = 1;
    if (pos >= n) pos = n - 1;
    int sz = it.size();
    for (int i = 0; i < sz; i++)
      it[i] = (i == pos) ? esphome::Color(0, 0, 0, 255) : esphome::Color(0, 0, 0, 0);
    if (n <= 1) return;
    pos += dir;
    if (pos >= n) { pos = n - 2; dir = -1; }
    if (pos <  0) { pos = 1;     dir =  1; }
  }
};

struct ColorWipeEffect {
  int pos{0};
  uint8_t hue{0};
  void apply(esphome::light::AddressableLight &it, int n) {
    int sz = it.size();
    for (int i = 0; i < sz; i++)
      it[i] = (i < pos && i < n) ? light::ESPHSVColor(hue, 255, 200).to_rgb() : esphome::Color(0, 0, 0);
    if (++pos > n) { pos = 0; hue += 85; }
  }
};

struct TwinkleEffect {
  uint8_t brightness[4]{};
  uint8_t hue[4]{};
  void apply(esphome::light::AddressableLight &it, int n) {
    for (int i = 0; i < it.size(); i++) {
      if (i >= n) { it[i] = esphome::Color(0, 0, 0); continue; }
      if (brightness[i] == 0 && (random_uint32() % 10) == 0) {
        hue[i]        = (uint8_t)random_uint32();
        brightness[i] = 255;
      }
      it[i] = light::ESPHSVColor(hue[i], 255, brightness[i]).to_rgb();
      brightness[i] = brightness[i] > 12 ? brightness[i] - 12 : 0;
    }
  }
};

struct FireworksEffect {
  uint8_t spark[4]{};
  void apply(esphome::light::AddressableLight &it, int n) {
    for (int i = 0; i < it.size(); i++) {
      if (i >= n) { it[i] = esphome::Color(0, 0, 0); continue; }
      if (spark[i] == 0 && (random_uint32() % 8) == 0) spark[i] = 255;
      uint8_t b = spark[i];
      it[i] = esphome::Color(b, b > 150 ? b - 150 : 0, 0);
      spark[i] = b > 18 ? b - 18 : 0;
    }
  }
};

struct FlickerEffect {
  void apply(esphome::light::AddressableLight &it, int n) {
    for (int i = 0; i < it.size(); i++) {
      if (i >= n) { it[i] = esphome::Color(0, 0, 0); continue; }
      uint8_t v = 160 + (random_uint32() % 96);
      it[i] = esphome::Color(v, (uint8_t)((uint16_t)v * 60 / 255), 0);
    }
  }
};

struct ColourChaseEffect {
  // One pixel running round the active LEDs with a fading tail; the hue moves
  // on a little each lap.
  int pos{0};
  uint8_t hue{0};
  uint8_t level[4]{};
  void apply(esphome::light::AddressableLight &it, int n) {
    n = std::max(1, std::min(n, 4));
    if (pos >= n) pos = 0;
    for (int i = 0; i < n; i++)
      level[i] = level[i] > 110 ? level[i] - 110 : 0;
    level[pos] = 255;
    for (int i = 0; i < it.size(); i++)
      it[i] = (i < n) ? light::ESPHSVColor(hue, 255, level[i]).to_rgb() : esphome::Color(0, 0, 0, 0);
    if (++pos >= n) { pos = 0; hue += 40; }
  }
};

struct BreatheEffect {
  // All active LEDs breathe together; each breath is a new hue.
  uint8_t phase{0};
  uint8_t hue{0};
  void apply(esphome::light::AddressableLight &it, int n) {
    const float s = 0.5f - 0.5f * cosf(phase * (2.0f * (float) M_PI / 256.0f));
    const uint8_t v = (uint8_t) (12.0f + s * 243.0f);
    for (int i = 0; i < it.size(); i++)
      it[i] = (i < n) ? light::ESPHSVColor(hue, 255, v).to_rgb() : esphome::Color(0, 0, 0, 0);
    if (++phase == 0) hue += 48;
  }
};

}  // namespace switchroo
}  // namespace esphome

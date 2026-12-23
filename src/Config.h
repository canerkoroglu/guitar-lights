/*
 * Config.h — central settings model + persistence (NVS) + JSON.
 *
 * All user-tunable state lives in one Settings struct so the web portal,
 * the effect engine, and persistence agree on a single source of truth.
 */
#pragma once
#include <Arduino.h>

// Effect modes. Saved settings store the number, so append new modes at the
// end. Keep in sync with MODES, DESC, USES and GROUPS in WebPortal.cpp and the switch() in
// EffectEngine.cpp.
enum EffectMode : uint8_t {
  // Ambient: no audio needed
  MODE_STATIC = 0,
  MODE_RAINBOW,
  MODE_BREATHING,
  // Audio: whole strip changes together
  MODE_VU,
  MODE_PITCH_COLOR,
  // Audio: light moves along the strip
  MODE_PITCH_POSITION,
  MODE_PITCH_DIRECTION,
  MODE_NOTE_FLOW,
  MODE_RIPPLE,
  // Added later, so numbers stay stable. Groups in the web UI:
  MODE_TWINKLE,        //  9 ambient
  MODE_SCANNER,        // 10 ambient
  MODE_OCEAN,          // 11 ambient
  MODE_LAVA,           // 12 ambient
  MODE_PEAK_FLASH,     // 13 whole strip (readme Effect 2)
  MODE_SUSTAIN,        // 14 whole strip (readme Effect 7)
  MODE_CENTER_VU,      // 15 whole strip
  MODE_FIRE,           // 16 whole strip
  MODE_SPARKLE,        // 17 moving
  MODE_COMET,          // 18 moving
  MODE_STEP_CHASE,     // 19 moving (readme "rhythm response")
  MODE_POLICE,         // 20 ambient
  MODE_AURORA,         // 21 ambient
  MODE_PULSE,          // 22 whole strip
  MODE_PEAK_HOLD_VU,   // 23 whole strip
  MODE_CENTER_BURST,   // 24 moving
  MODE_NOTE_RAIN,      // 25 moving
  MODE_BANDS,          // 26 whole strip (readme Effect 6)
  MODE_TONE_COLOR,     // 27 whole strip
  MODE_BEAT,           // 28 whole strip, in time with the picks (TempoTracker)
  MODE_WIPE,           // 29 ambient
  MODE_THEATER,        // 30 ambient
  MODE_BALLS,          // 31 ambient
  MODE_METEOR,         // 32 ambient
  MODE_JUGGLE,         // 33 ambient
  MODE_PLASMA,         // 34 ambient
  MODE_CONFETTI,       // 35 ambient
  MODE_CANDLE,         // 36 ambient
  MODE_FIREWORK_SHOW,  // 37 ambient: fireworks by themselves
  MODE_FIREWORKS,      // 38 a firework per pick
  MODE_LIGHTNING,      // 39 per pick
  MODE_PAINT,          // 40 per pick
  MODE_SOUND_WAVE,     // 41 loudness
  MODE_LOUD_RAINBOW,   // 42 loudness
  MODE_COUNT
};

// Effects that need no audio: the ones offered as the silence effect.
constexpr bool isAmbient(uint8_t mode) {
  return mode <= MODE_BREATHING || (mode >= MODE_TWINKLE && mode <= MODE_LAVA) ||
         mode == MODE_POLICE || mode == MODE_AURORA ||
         (mode >= MODE_WIPE && mode <= MODE_FIREWORK_SHOW);
}

struct RGBColor { uint8_t r, g, b; };

// LED buffer size. The strip length in use is Settings::ledCount (1..this);
// the web page offers 8, 10 and 16.
constexpr uint8_t MAX_LED_COUNT = 16;

// Range of Settings::ledMaxMa. 16 LEDs at full white are ~710 mA in FastLED's
// estimate, so the top of the range never limits.
constexpr uint16_t LED_MA_MIN = 100;
constexpr uint16_t LED_MA_MAX = 1000;

struct Settings {
  uint8_t  ledCount;           // LEDs on the strip, 1..MAX_LED_COUNT
  bool     power;              // master on/off
  uint8_t  brightness;         // 0..255
  uint16_t ledMaxMa;           // LED supply limit (estimated mA at 5 V); dims frames that would exceed it
  uint8_t  mode;               // EffectMode
  uint8_t  speed;              // 1..100 animation / movement speed
  uint8_t  trail;              // 1..100 trail length for moving effects
  RGBColor staticColor;        // Static / Breathing base color
  RGBColor noteColors[12];     // pitch-class C..B -> color

  // Pitch -> strip position (Pitch position, Ripple)
  uint8_t  pitchLow;           // MIDI note at the first LED (default E2 = 40)
  uint8_t  pitchHigh;          // MIDI note at the last LED  (default E5 = 76)
  bool     reverse;            // mirror moving effects to match how the strip is mounted

  // Audio analysis (Phase 2 VU level, Phase 3 attacks)
  bool     autoGate;           // gate follows the measured noise floor (lib/dsp NoiseFloor)
  int8_t   gateDb;             // manual gate: quieter than this (dB re full scale) = silence, level 0
  int8_t   fullDb;             // this loud lights every LED (dB re full scale)
  uint16_t releaseMs;          // how fast the level falls after playing stops
  uint8_t  attackDb;           // attack threshold: level rise within 12 ms (dB)
  uint8_t  pitchConf;          // Phase 4: minimum pitch confidence, % (YIN threshold = 1 - this)

  // Silence and power saving
  uint16_t idleSec;            // seconds without playing until the silence effect, 0 = never
  uint8_t  idleMode;           // ambient effect shown then (isAmbient)
  uint8_t  wifiOffMin;         // minutes without a connected device until Wi-Fi goes off, 0 = never
};

namespace ConfigStore {
  void      begin();                               // load from NVS (or defaults)
  void      save();                                // persist current settings now
  void      requestSave();                         // persist once changes stop for 2 s
  void      loop();                                // call from loop(): runs the deferred save
  void      setDefaults();                         // reset in-memory to defaults
  Settings  snapshot();                            // consistent copy safe across tasks
  uint32_t  revision();                            // goes up with every change, from any source
  String    toJson();                              // serialize current settings
  bool      fromJson(const String& body, String& err); // merge-update from JSON
}

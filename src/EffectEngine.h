/*
 * EffectEngine.h — renders LED frames from Settings + AudioFeatures.
 *
 * The engine never reads the ADC. It consumes AudioFeatures from AudioDsp.
 */
#pragma once
#include <FastLED.h>
#include "Config.h"
#include "AudioFeatures.h"

class EffectEngine {
public:
  void begin(CRGB* leds, uint16_t n) { leds_ = leds; n_ = n; }
  void render(const Settings& s, uint32_t now, const AudioFeatures& a);
  void renderTuner(const Settings& s, uint32_t now, const AudioFeatures& a);

private:
  struct Ripple {
    float center, radius, strength;
    CRGB  color;
    bool  active;
  };
  struct Comet {
    float pos, speed;
    CRGB  color;
    bool  active;
  };
  struct Drop {
    float pos, vel, k;   // k = brightness
    CRGB  color;
    bool  active;
  };
  struct Shell {           // one firework
    enum Stage : uint8_t { IDLE, CLIMBING, BURST } stage;
    float pos, top;        // rocket position and where it bursts
    float age, reach, k;   // burst: seconds since, spread in LEDs, brightness
    CRGB  color;
  };
  struct Ball { float h, v, v0; };   // height 0..1, speed, speed at the last bounce
  static constexpr int MAX_SHELLS  = 3;
  static constexpr int MAX_BALLS   = 3;
  static constexpr int MAX_RIPPLES = 6;
  static constexpr int MAX_COMETS  = 4;
  static constexpr int MAX_DROPS   = 6;
  static constexpr int MAX_LEDS    = 64;   // Fire heat buffer

  uint16_t idx(const Settings& s, int i) const;               // logical -> physical (reverse)
  float    pitchPos(const Settings& s, float midi) const;     // 0..n-1
  void     dotAt(const Settings& s, float pos, const CRGB& c);
  void     drawVu(const Settings& s, float level);            // VU meter and Peak flash
  void     recolorRecent(const Settings& s, const AudioFeatures& a);

  void renderPitchPosition(const Settings& s, const AudioFeatures& a);
  void renderPitchDirection(const Settings& s, const AudioFeatures& a, float dt);
  void renderNoteFlow(const Settings& s, const AudioFeatures& a, float dt);
  void renderRipple(const Settings& s, const AudioFeatures& a, float dt);
  void renderTwinkle(const Settings& s, float dt);
  void renderScanner(const Settings& s, float dt);
  void renderPalette(const Settings& s, const TProgmemRGBPalette16& pal, uint32_t now, float dt);
  void renderPeakFlash(const Settings& s, const AudioFeatures& a, uint32_t now);
  void renderSustain(const Settings& s, const AudioFeatures& a, float dt);
  void renderCenterVu(const AudioFeatures& a);
  void renderFire(const Settings& s, const AudioFeatures& a);
  void renderSparkle(const Settings& s, const AudioFeatures& a);
  void renderComet(const Settings& s, const AudioFeatures& a, float dt);
  void renderStepChase(const Settings& s, const AudioFeatures& a, uint32_t now);
  void renderPolice(const Settings& s, uint32_t now);
  void renderPulse(const Settings& s, const AudioFeatures& a, uint32_t now);
  void renderPeakHoldVu(const Settings& s, const AudioFeatures& a, uint32_t now, float dt);
  void renderCenterBurst(const Settings& s, const AudioFeatures& a, float dt);
  void renderNoteRain(const Settings& s, const AudioFeatures& a, float dt);
  void renderBands(const Settings& s, const AudioFeatures& a);
  void renderToneColor(const AudioFeatures& a, float dt);
  void renderBeat(const Settings& s, const AudioFeatures& a, float dt);
  void renderWipe(const Settings& s, float dt);
  void renderTheater(const Settings& s, float dt);
  void renderBalls(const Settings& s, float dt);
  void renderMeteor(const Settings& s, float dt);
  void renderJuggle(const Settings& s, float dt);
  void renderPlasma(const Settings& s, float dt);
  void renderConfetti(const Settings& s, float dt);
  void renderCandle(const Settings& s, float dt);
  int  launch(const CRGB& color, float strength);
  void drawFireworks(const Settings& s, float dt);
  void renderLightning(const Settings& s, const AudioFeatures& a, float dt);
  void renderPaint(const Settings& s, const AudioFeatures& a, float dt);
  void renderSoundWave(const Settings& s, const AudioFeatures& a, float dt);
  void renderLoudRainbow(const Settings& s, const AudioFeatures& a, float dt);

  CRGB*    leds_    = nullptr;
  uint16_t n_       = 0;
  uint32_t lastNow_ = 0;

  // Moving effects keep state between frames.
  float    phase_   = 0.0f;   // Pitch direction wave offset, in LEDs
  float    flowAcc_ = 0.0f;   // Note flow fractional step accumulator
  Ripple   ripples_[MAX_RIPPLES] = {};
  float    twinkleAcc_ = 0.0f, scanPhase_ = 0.0f, paletteOffset_ = 0.0f;
  float    flashPeak_ = 0.0f;
  uint32_t flashStart_ = 0;
  CRGB     flashColor_ = CRGB::White;
  float    sustain_ = 0.0f;
  CRGB     sustainColor_ = CRGB::Black;
  uint8_t  heat_[MAX_LEDS] = {};
  Comet    comets_[MAX_COMETS] = {};
  float    stepFrom_ = 0.0f, stepTarget_ = 0.0f;
  uint32_t stepStart_ = 0;
  uint32_t pulseAt_ = 0;                  // Pulse: last beat
  float    pulseK_  = 0.0f;
  CRGB     pulseColor_ = CRGB::Black;
  float    peak_ = 0.0f;                    // Peak hold VU: peak in lit LEDs
  uint32_t peakHoldUntil_ = 0;
  float    burstR_ = 0.0f, burstMax_ = 0.0f, burstK_ = 0.0f;   // Center burst
  CRGB     burstColor_ = CRGB::Black;
  bool     burstActive_ = false;
  Drop     drops_[MAX_DROPS] = {};          // Note rain
  float    rainAcc_ = 0.0f;
  float    tone_[3] = {};                   // Tone color: smoothed low / mid / high
  float    beatK_ = 0.0f;                   // On the beat: brightness of the current flash
  uint32_t beat_  = 0;
  bool     hadTempo_ = false;
  CRGB     beatColor_ = CRGB::Black;
  float    move_ = 0.0f;                    // position or phase of the effects from Wipe on
  uint8_t  colorStep_ = 0;                  // which note color they are at
  Ball     balls_[MAX_BALLS] = {};
  Shell    shells_[MAX_SHELLS] = {};        // Fireworks
  float    showWait_ = 0.0f;                // Firework show: seconds to the next launch
  float    boltK_ = 0.0f, boltWait_ = 0.0f, boltPower_ = 0.0f;   // Lightning
  int      boltLeft_ = 0, boltFrom_ = 0, boltTo_ = 0;
  CRGB     boltColor_ = CRGB::White;
  float    paintPos_ = 0.0f;                // Paint: how far the new color has got
  float    paintK_ = 0.0f;                  // its brightness
  CRGB     paintColor_ = CRGB::Black, paintOld_ = CRGB::Black;
  float    tunerCents_ = 0.0f;
  int      tunerNote_  = -1;
  uint32_t tunerLastNow_ = 0;

  // Late note: pitch is confirmed a little after the attack that starts it.
  int      youngestRipple_ = -1, youngestComet_ = -1, youngestDrop_ = -1, youngestShell_ = -1, lastNote_ = -1;
  uint32_t attackAt_ = 0;
};

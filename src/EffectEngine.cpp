#include "EffectEngine.h"
#include <math.h>
#include "TunerScale.h"

static inline CRGB toCRGB(const RGBColor& c) { return CRGB(c.r, c.g, c.b); }

static inline CRGB scaled(CRGB c, float k) {
  c.nscale8_video((uint8_t)(constrain(k, 0.0f, 1.0f) * 255.0f));
  return c;
}

// Color of the steady note (the pitch tracker's note with hysteresis), so a
// note sitting between two names does not flicker between two colors.
static inline CRGB noteColor(const Settings& s, const AudioFeatures& a) {
  const int note = a.note >= 0 ? a.note : (int)lroundf(a.midiNote);
  return toCRGB(s.noteColors[(note % 12 + 12) % 12]);
}

// Note color while a pitch is known, otherwise the static color.
static inline CRGB noteOrStatic(const Settings& s, const AudioFeatures& a) {
  return a.pitchValid ? noteColor(s, a) : toCRGB(s.staticColor);
}

// Aurora: greens, teals and violets with dark gaps, like the northern lights.
static const TProgmemRGBPalette16 AuroraColors_p = {
  0x00ff40, 0x00c060, 0x008070, 0x003040, 0x000000, 0x2000a0, 0x6000c0, 0x9000a0,
  0x300060, 0x000000, 0x004030, 0x00a050, 0x00ff80, 0x40ffa0, 0x00c070, 0x006030
};

// Frequency bands: low, mid, high.
static const CRGB BAND_COLOR[3] = {CRGB(255, 20, 0), CRGB(0, 255, 40), CRGB(0, 60, 255)};

// Trail 1..100 -> per-frame fade amount (long trail = gentle fade).
static inline uint8_t trailFade(const Settings& s) {
  return (uint8_t)map(s.trail, 1, 100, 90, 3);
}

uint16_t EffectEngine::idx(const Settings& s, int i) const {
  return s.reverse ? (uint16_t)(n_ - 1 - i) : (uint16_t)i;
}

float EffectEngine::pitchPos(const Settings& s, float midi) const {
  float t = (midi - s.pitchLow) / (float)(s.pitchHigh - s.pitchLow);
  return constrain(t, 0.0f, 1.0f) * (n_ - 1);
}

// Dot at a fractional position, split across the two nearest LEDs so
// movement looks smooth. Per-channel max (|=) rather than add, so a dot
// redrawn every frame over its own trail does not saturate toward white.
void EffectEngine::dotAt(const Settings& s, float pos, const CRGB& c) {
  if (pos < 0.0f || pos > (float)(n_ - 1)) return;
  int   i0   = (int)floorf(pos);
  float frac = pos - i0;
  leds_[idx(s, i0)] |= scaled(c, 1.0f - frac);
  if (i0 + 1 < n_) leds_[idx(s, i0 + 1)] |= scaled(c, frac);
}

void EffectEngine::recolorRecent(const Settings& s, const AudioFeatures& a) {
  const CRGB c = noteColor(s, a);
  if (youngestRipple_ >= 0 && ripples_[youngestRipple_].active) {
    ripples_[youngestRipple_].color  = c;
    ripples_[youngestRipple_].center = pitchPos(s, a.midiNote);
  }
  if (youngestComet_ >= 0 && comets_[youngestComet_].active) comets_[youngestComet_].color = c;
  if (youngestDrop_ >= 0 && drops_[youngestDrop_].active) drops_[youngestDrop_].color = c;
  if (youngestShell_ >= 0) shells_[youngestShell_].color = c;
  flashColor_ = blend(CRGB(CRGB::White), c, 64);
  boltColor_  = c;
  paintColor_ = c;
  burstColor_ = c;
  pulseColor_ = c;
  beatColor_  = c;
}

// VU bar: lit LED count follows level; green at the start -> red at the end.
void EffectEngine::drawVu(const Settings& s, float level) {
  int lit = (int)roundf(constrain(level, 0.0f, 1.0f) * n_);
  long top = (n_ > 1) ? n_ - 1 : 1;
  for (uint16_t i = 0; i < n_; i++) {
    if ((int)i < lit) leds_[idx(s, i)] = CHSV((uint8_t)map(i, 0, top, 96, 0), 255, 255);
    else              leds_[idx(s, i)] = CRGB::Black;
  }
}

void EffectEngine::render(const Settings& s, uint32_t now, const AudioFeatures& a) {
  if (!leds_ || !n_) return;

  float dt = lastNow_ ? (now - lastNow_) / 1000.0f : 0.016f;
  if (dt <= 0.0f || dt > 0.25f) dt = 0.016f;
  lastNow_ = now;

  if (!s.power) {
    fill_solid(leds_, n_, CRGB::Black);
    return;
  }

  // Pitch detection confirms a note ~30-60 ms after the pick that starts it.
  // When a new note arrives right after an attack, recolor what that attack
  // spawned, so ripples, comets and flashes carry the new note, not the old.
  static constexpr uint32_t RECOLOR_MS = 150;
  if (a.attackDetected) attackAt_ = now;
  if (a.pitchValid && a.note >= 0 && a.note != lastNote_ && now - attackAt_ < RECOLOR_MS) {
    recolorRecent(s, a);
  }
  if (a.pitchValid) lastNote_ = a.note;

  const uint32_t spd = s.speed;   // 1..100

  switch (s.mode) {
    case MODE_STATIC:
      fill_solid(leds_, n_, toCRGB(s.staticColor));
      break;

    case MODE_RAINBOW: {
      uint8_t hue = (uint8_t)((now * (spd + 1)) / 40);
      fill_rainbow(leds_, n_, hue, max(1, 255 / n_));
      break;
    }

    case MODE_BREATHING: {
      uint8_t b = sin8((uint8_t)((now * (spd + 1)) / 30));
      CRGB c = toCRGB(s.staticColor);
      c.nscale8_video(b);
      fill_solid(leds_, n_, c);
      break;
    }

    case MODE_VU:
      drawVu(s, a.level);
      break;

    case MODE_PITCH_COLOR:
      if (a.pitchValid) fill_solid(leds_, n_, noteColor(s, a));
      else              fill_solid(leds_, n_, CRGB(8, 8, 8));  // idle glow: no note
      break;

    case MODE_PITCH_POSITION:  renderPitchPosition(s, a);      break;
    case MODE_PITCH_DIRECTION: renderPitchDirection(s, a, dt); break;
    case MODE_NOTE_FLOW:       renderNoteFlow(s, a, dt);       break;
    case MODE_RIPPLE:          renderRipple(s, a, dt);         break;

    case MODE_TWINKLE:         renderTwinkle(s, dt);                     break;
    case MODE_SCANNER:         renderScanner(s, dt);                     break;
    case MODE_OCEAN:           renderPalette(s, OceanColors_p, now, dt); break;
    case MODE_LAVA:            renderPalette(s, LavaColors_p, now, dt);  break;
    case MODE_PEAK_FLASH:      renderPeakFlash(s, a, now);               break;
    case MODE_SUSTAIN:         renderSustain(s, a, dt);                  break;
    case MODE_CENTER_VU:       renderCenterVu(a);                        break;
    case MODE_FIRE:            renderFire(s, a);                         break;
    case MODE_SPARKLE:         renderSparkle(s, a);                      break;
    case MODE_COMET:           renderComet(s, a, dt);                    break;
    case MODE_STEP_CHASE:      renderStepChase(s, a, now);               break;
    case MODE_POLICE:          renderPolice(s, now);                     break;
    case MODE_AURORA:          renderPalette(s, AuroraColors_p, now, dt); break;
    case MODE_PULSE:           renderPulse(s, a, now);                   break;
    case MODE_PEAK_HOLD_VU:    renderPeakHoldVu(s, a, now, dt);          break;
    case MODE_CENTER_BURST:    renderCenterBurst(s, a, dt);              break;
    case MODE_NOTE_RAIN:       renderNoteRain(s, a, dt);                 break;
    case MODE_BANDS:           renderBands(s, a);                        break;
    case MODE_TONE_COLOR:      renderToneColor(a, dt);                   break;
    case MODE_BEAT:            renderBeat(s, a, dt);                     break;
    case MODE_WIPE:            renderWipe(s, dt);                        break;
    case MODE_THEATER:         renderTheater(s, dt);                     break;
    case MODE_BALLS:           renderBalls(s, dt);                       break;
    case MODE_METEOR:          renderMeteor(s, dt);                      break;
    case MODE_JUGGLE:          renderJuggle(s, dt);                      break;
    case MODE_PLASMA:          renderPlasma(s, dt);                      break;
    case MODE_CONFETTI:        renderConfetti(s, dt);                    break;
    case MODE_CANDLE:          renderCandle(s, dt);                      break;

    case MODE_FIREWORK_SHOW:   // a new one every 0.2-2.1 s
      showWait_ -= dt;
      if (showWait_ <= 0.0f) {
        launch(toCRGB(s.noteColors[random8(12)]), 0.4f + random8() / 425.0f);
        showWait_ = (0.35f + random8() / 260.0f) * (1.6f - s.speed * 0.01f);
      }
      drawFireworks(s, dt);
      break;

    case MODE_FIREWORKS:       // one per pick
      if (a.attackDetected) youngestShell_ = launch(noteOrStatic(s, a), a.attackStrength);
      drawFireworks(s, dt);
      break;

    case MODE_LIGHTNING:       renderLightning(s, a, dt);                break;
    case MODE_PAINT:           renderPaint(s, a, dt);                    break;
    case MODE_SOUND_WAVE:      renderSoundWave(s, a, dt);                break;
    case MODE_LOUD_RAINBOW:    renderLoudRainbow(s, a, dt);              break;

    default:
      fill_solid(leds_, n_, CRGB::Black);
      break;
  }
}

void EffectEngine::renderTuner(const Settings& s, uint32_t now, const AudioFeatures& a) {
  if (!leds_ || !n_) return;
  const float dt = tunerLastNow_ ? (now - tunerLastNow_) / 1000.0f : 0.016f;
  tunerLastNow_ = now;
  fill_solid(leds_, n_, CRGB::Black);

  const int lowCenter = (n_ - 1) / 2;
  const int highCenter = n_ / 2;
  leds_[idx(s, lowCenter)] = CRGB(14, 14, 14);
  leds_[idx(s, highCenter)] = CRGB(14, 14, 14);

  if (!a.pitchValid || a.note < 0) {
    tunerNote_ = -1;
    return;
  }

  if (a.note != tunerNote_) {
    tunerNote_ = a.note;
    tunerCents_ = a.cents;
  }
  tunerCents_ += (a.cents - tunerCents_) * fminf(1.0f, dt / 0.12f);

  const CRGB note = scaled(noteColor(s, a), 0.35f);
  leds_[idx(s, 0)] = note;
  leds_[idx(s, n_ - 1)] = note;
  const float pos = n_ > 2
      ? constrain(tuner::position(tunerCents_, n_), 1.0f, (float)(n_ - 2))
      : tuner::position(tunerCents_, n_);

  switch (tuner::zone(tunerCents_)) {
    case tuner::Zone::InTune:
      leds_[idx(s, lowCenter)] = CRGB(0, 255, 40);
      leds_[idx(s, highCenter)] = CRGB(0, 255, 40);
      break;
    case tuner::Zone::Close:
      dotAt(s, pos, CRGB(255, 150, 0));
      break;
    case tuner::Zone::Off:
      dotAt(s, pos, CRGB::Red);
      break;
  }
}

// Pitch position (readme.md Effect 4): a dot sits where the note falls
// between pitchLow and pitchHigh, in the note's color, leaving a fading
// trail as the pitch moves.
void EffectEngine::renderPitchPosition(const Settings& s, const AudioFeatures& a) {
  fadeToBlackBy(leds_, n_, trailFade(s));
  if (!a.pitchValid) return;
  dotAt(s, pitchPos(s, a.midiNote), scaled(noteColor(s, a), 0.25f + 0.75f * a.level));
}

// Pitch direction (readme.md Effect 5): bands in the note's color travel
// up the strip while pitch rises and down while it falls. A deadband keeps
// the bands still on a steady note, so vibrato does not read as movement.
void EffectEngine::renderPitchDirection(const Settings& s, const AudioFeatures& a, float dt) {
  static constexpr float DEADBAND = 1.5f;   // semitones/s treated as "steady"
  static constexpr float WAVELEN  = 6.0f;   // LEDs per band

  if (!a.pitchValid) {
    fadeToBlackBy(leds_, n_, trailFade(s));
    return;
  }

  float v = a.pitchVelocity;
  if (fabsf(v) < DEADBAND) v = 0.0f;

  // Band speed follows pitch velocity (speed 50 -> 2 LEDs per semitone) but
  // is capped. A note jump reads as hundreds of semitones/s; uncapped, the
  // bands would move several LEDs per frame and appear to run backwards
  // (wagon-wheel aliasing). Cap stays well under WAVELEN/2 per frame.
  const float maxSpeed  = 6.0f + s.speed * 0.3f;   // LEDs/s
  const float bandSpeed = constrain(v * (s.speed / 25.0f), -maxSpeed, maxSpeed);
  phase_ += bandSpeed * dt;
  phase_  = fmodf(phase_, WAVELEN * 1000.0f);      // bound it, stay a whole number of bands

  CRGB  base = noteColor(s, a);
  float k    = 0.15f + 0.85f * a.level;
  for (uint16_t i = 0; i < n_; i++) {
    int32_t theta = (int32_t)lroundf((i - phase_) / WAVELEN * 256.0f);
    float   w     = sin8((uint8_t)(theta & 0xFF)) / 255.0f;
    leds_[idx(s, i)] = scaled(base, k * w * w);   // squared: sharper bands
  }
}

// Note flow: the current note's color is fed in at the first LED and
// scrolls along the strip, so it shows a running history of what was
// played. Brightness follows the envelope, so each pick is a bright band
// that dims as the note decays. Trail sets how far the history survives.
void EffectEngine::renderNoteFlow(const Settings& s, const AudioFeatures& a, float dt) {
  fadeToBlackBy(leds_, n_, trailFade(s) / 6);

  CRGB in = a.pitchValid ? scaled(noteColor(s, a), a.level) : CRGB::Black;

  flowAcc_ += dt * (2.0f + s.speed * 0.38f);   // speed 1..100 -> ~2..40 LEDs/s
  while (flowAcc_ >= 1.0f) {
    for (int i = n_ - 1; i > 0; i--) leds_[idx(s, i)] = leds_[idx(s, i - 1)];
    flowAcc_ -= 1.0f;
  }
  leds_[idx(s, 0)] = in;   // entry LED is always live, so attacks show at once
}

// Ripple: every pick launches a pair of pulses from the note's position,
// moving outward in the note's color and fading as they spread.
void EffectEngine::renderRipple(const Settings& s, const AudioFeatures& a, float dt) {
  fadeToBlackBy(leds_, n_, trailFade(s));

  if (a.attackDetected) {
    int slot = 0;   // first free slot, otherwise the oldest (largest) ripple
    for (int r = 0; r < MAX_RIPPLES; r++) {
      if (!ripples_[r].active) { slot = r; break; }
      if (ripples_[r].radius > ripples_[slot].radius) slot = r;
    }
    float center = a.pitchValid ? pitchPos(s, a.midiNote) : (n_ - 1) / 2.0f;
    CRGB  color  = a.pitchValid ? noteColor(s, a) : CRGB::White;
    ripples_[slot]  = {center, 0.0f, fmaxf(0.3f, a.attackStrength), color, true};
    youngestRipple_ = slot;
  }

  const float maxR  = (float)n_;
  const float speed = 4.0f + s.speed * 0.3f;   // LEDs per second
  for (Ripple& r : ripples_) {
    if (!r.active) continue;
    r.radius += speed * dt;
    float k = r.strength * (1.0f - r.radius / maxR);
    if (k <= 0.0f) { r.active = false; continue; }
    CRGB c = scaled(r.color, k);
    dotAt(s, r.center + r.radius, c);
    dotAt(s, r.center - r.radius, c);
  }
}

// Twinkle: random LEDs light in the static color, randomly blended toward
// white, and fade. Speed = stars per second (~1-21), Trail = glow time.
void EffectEngine::renderTwinkle(const Settings& s, float dt) {
  fadeToBlackBy(leds_, n_, (uint8_t)max(1, trailFade(s) / 3));
  twinkleAcc_ += dt * (1.0f + s.speed * 0.2f);
  const CRGB base = toCRGB(s.staticColor);
  while (twinkleAcc_ >= 1.0f) {
    twinkleAcc_ -= 1.0f;
    leds_[random16(n_)] = blend(base, CRGB::White, random8(160));
  }
}

// Scanner: one smooth dot in the static color bounces end to end, easing
// at the ends, with a fading tail. Speed = sweep rate, Trail = tail length.
void EffectEngine::renderScanner(const Settings& s, float dt) {
  fadeToBlackBy(leds_, n_, trailFade(s));
  scanPhase_ = fmodf(scanPhase_ + dt * (0.2f + s.speed * 0.03f), 2.0f);   // sweeps per second
  const float p   = scanPhase_ < 1.0f ? scanPhase_ : 2.0f - scanPhase_;    // 0 -> 1 -> 0
  const float pos = (1.0f - cosf((float)M_PI * p)) * 0.5f * (n_ - 1);
  dotAt(s, pos, toCRGB(s.staticColor));
}

// Ocean / Lava: a palette gradient drifting along the strip with a slow
// brightness shimmer. Speed = drift rate.
void EffectEngine::renderPalette(const Settings& s, const TProgmemRGBPalette16& pal,
                                 uint32_t now, float dt) {
  paletteOffset_ = fmodf(paletteOffset_ + dt * (2.0f + s.speed * 0.6f), 256.0f);
  for (uint16_t i = 0; i < n_; i++) {
    const uint8_t index   = (uint8_t)((int)paletteOffset_ + i * 160 / n_);
    const uint8_t shimmer = inoise8(i * 60, (uint16_t)(now / 6));
    leds_[idx(s, i)] = ColorFromPalette(pal, index, 150 + scale8(shimmer, 105), LINEARBLEND);
  }
}

// Peak flash (readme.md Effect 2): the VU meter, plus a mostly white flash,
// slightly tinted by the note color, on each attack. Strength =
// max(0.35, attack strength), fading out over ~120 ms.
void EffectEngine::renderPeakFlash(const Settings& s, const AudioFeatures& a, uint32_t now) {
  static constexpr uint32_t FLASH_MS = 120;
  drawVu(s, a.level);
  if (a.attackDetected) {
    flashPeak_  = fmaxf(0.35f, a.attackStrength);
    flashStart_ = now;
    flashColor_ = a.pitchValid ? blend(CRGB(CRGB::White), noteColor(s, a), 64) : CRGB(CRGB::White);
  }
  const uint32_t age = now - flashStart_;
  if (flashPeak_ > 0.0f && age < FLASH_MS) {
    const uint8_t k = (uint8_t)(255.0f * flashPeak_ * (1.0f - age / (float)FLASH_MS));
    for (uint16_t i = 0; i < n_; i++) nblend(leds_[i], flashColor_, k);
  }
}

// Sustain (readme.md Effect 7): the whole strip in the note color. Full
// brightness on a pick, a steady level-following brightness while the
// note rings, then a fade out. Trail = fade time (~0.1-2 s). The last note
// color is kept through the fade, so the strip does not jump to the static
// color the moment the note stops.
void EffectEngine::renderSustain(const Settings& s, const AudioFeatures& a, float dt) {
  if (a.pitchValid)                               sustainColor_ = noteColor(s, a);
  else if (a.attackDetected || sustain_ <= 0.01f) sustainColor_ = toCRGB(s.staticColor);

  if (a.attackDetected)    sustain_ = 1.0f;
  else if (a.level > 0.0f) sustain_ += (a.level - sustain_) * fminf(1.0f, dt / 0.15f);
  else                     sustain_ = fmaxf(0.0f, sustain_ - dt / (0.1f + s.trail * 0.019f));

  fill_solid(leds_, n_, scaled(sustainColor_, sustain_));
}

// Center VU: the level bar grows from the middle out to both ends with a
// soft edge, green at the centre to red at the ends.
void EffectEngine::renderCenterVu(const AudioFeatures& a) {
  const float center = (n_ - 1) / 2.0f;
  const float reach  = constrain(a.level, 0.0f, 1.0f) * (center + 1.0f);   // LEDs from the centre
  for (uint16_t i = 0; i < n_; i++) {
    const float   d   = fabsf(i - center);
    const float   k   = constrain(reach - d, 0.0f, 1.0f);                    // soft edge
    const uint8_t hue = (uint8_t)(96.0f * (1.0f - d / fmaxf(center, 1.0f)));
    leds_[i] = scaled(CRGB(CHSV(hue, 255, 255)), k);
  }
}

// Fire: Fire2012-style flames rising from LED 0. Sparking grows with the
// level, each attack adds heat at the base, and the fire smoulders (embers
// on the bottom LEDs) when silent. Trail = flame height (less cooling).
// Cooling and sparking ranges were tuned for 16 LEDs by simulating the heat
// model: Fire2012's 30-LED defaults flood a short strip at high level.
void EffectEngine::renderFire(const Settings& s, const AudioFeatures& a) {
  const int     n        = min((int)n_, MAX_LEDS);
  const int     cooling  = map(s.trail, 1, 100, 160, 60);
  const uint8_t coolMax  = (uint8_t)min(255, cooling * 10 / max(1, n) + 2);
  const bool    playing  = a.level > 0.0f;
  const uint8_t sparking = playing ? (uint8_t)(50 + a.level * 110) : 25;

  for (int i = 0; i < n; i++) heat_[i] = qsub8(heat_[i], random8(0, coolMax));             // cool
  for (int k = n - 1; k >= 2; k--) heat_[k] = (heat_[k - 1] + heat_[k - 2] + heat_[k - 2]) / 3;   // rise
  if (random8() < sparking) {                                                               // ignite
    const uint8_t y = random8(3);
    heat_[y] = qadd8(heat_[y], playing ? random8(160, 255) : random8(60, 120));
  }
  if (!playing) {                                                                           // embers
    for (int y = 0; y < min(2, n); y++) heat_[y] = max(heat_[y], random8(40, 90));
  }
  if (a.attackDetected) {                                                                   // pick: heat burst
    const uint8_t boost = (uint8_t)(120 + 135 * fmaxf(0.3f, a.attackStrength));
    heat_[0] = qadd8(heat_[0], boost);
    if (n > 1) heat_[1] = qadd8(heat_[1], boost);
  }
  for (int i = 0; i < n; i++) leds_[idx(s, i)] = HeatColor(heat_[i]);
}

// Sparkle: each attack lights 2-10 random LEDs (more for harder picks) in
// the note color blended toward white; a ringing note keeps adding the
// odd dimmer spark. Trail = fade.
void EffectEngine::renderSparkle(const Settings& s, const AudioFeatures& a) {
  fadeToBlackBy(leds_, n_, trailFade(s));
  const CRGB base = noteOrStatic(s, a);
  if (a.attackDetected) {
    const int count = 2 + (int)lroundf(8.0f * constrain(a.attackStrength, 0.0f, 1.0f));
    for (int k = 0; k < count; k++) leds_[random16(n_)] = blend(base, CRGB(CRGB::White), random8(64, 160));
  }
  if (a.level > 0.0f && random8() < (uint8_t)(a.level * 40)) {   // up to ~9 sparks/s
    leds_[random16(n_)] |= scaled(blend(base, CRGB(CRGB::White), random8(32, 96)), 0.35f + 0.25f * a.level);
  }
}

// Comet: each attack launches a comet from LED 0 in the note color, up to
// four at once. Speed setting x pick strength = comet speed. Trail = tail.
void EffectEngine::renderComet(const Settings& s, const AudioFeatures& a, float dt) {
  fadeToBlackBy(leds_, n_, trailFade(s));
  if (a.attackDetected) {
    int slot = 0;   // free slot, otherwise the comet furthest along
    for (int c = 0; c < MAX_COMETS; c++) {
      if (!comets_[c].active) { slot = c; break; }
      if (comets_[c].pos > comets_[slot].pos) slot = c;
    }
    const float speed = (5.0f + s.speed * 0.4f) * fmaxf(0.3f, a.attackStrength);   // LEDs/s
    comets_[slot]  = {0.0f, speed, noteOrStatic(s, a), true};
    youngestComet_ = slot;
  }
  for (Comet& c : comets_) {
    if (!c.active) continue;
    c.pos += c.speed * dt;
    if (c.pos > n_ - 1) { c.active = false; continue; }
    dotAt(s, c.pos, c.color);
  }
}

// Step chase (readme.md "rhythm response"): each attack moves a 4-LED block
// one block along the strip with a quick ~60 ms glide, wrapping around.
// Brightness follows the level. Trail = fade behind it.
void EffectEngine::renderStepChase(const Settings& s, const AudioFeatures& a, uint32_t now) {
  static constexpr int      BLOCK    = 4;
  static constexpr uint32_t GLIDE_MS = 60;

  const float t   = (now - stepStart_) / (float)GLIDE_MS;
  const float e   = t >= 1.0f ? 1.0f : t * (2.0f - t);   // ease out
  const float pos = stepFrom_ + (stepTarget_ - stepFrom_) * e;
  if (a.attackDetected) {
    stepFrom_   = pos;
    stepTarget_ = stepTarget_ + BLOCK;
    if (stepTarget_ >= n_) { stepTarget_ -= n_; stepFrom_ -= n_; }   // wrap, glide continues across the end
    stepStart_  = now;
  }

  fadeToBlackBy(leds_, n_, trailFade(s));
  const CRGB  c    = scaled(noteOrStatic(s, a), a.level);
  const int   base = (int)floorf(pos);
  const float frac = pos - base;
  for (int k = 0; k <= BLOCK; k++) {   // block with soft leading/trailing edges
    const float w = k == 0 ? 1.0f - frac : (k == BLOCK ? frac : 1.0f);
    const int   i = ((base + k) % n_ + n_) % n_;
    leds_[idx(s, i)] |= scaled(c, w);
  }
}

// Police: the two halves of the strip flash red and blue in turn, two quick
// flashes per side. Speed = flash rate (one red + blue cycle 1.6-0.4 s).
void EffectEngine::renderPolice(const Settings& s, uint32_t now) {
  const uint32_t period  = 1600 - s.speed * 12;          // ms
  const uint32_t half    = period / 2;
  const uint32_t t       = now % period;
  const bool     redTurn = t < half;
  const uint32_t u       = (t % half) * 100 / half;      // 0..99 within one side's turn
  const bool     on      = u < 18 || (u >= 30 && u < 48);   // double flash
  const uint16_t mid     = n_ / 2;
  for (uint16_t i = 0; i < n_; i++) {
    const bool left = i < mid;
    leds_[idx(s, i)] = (on && left == redTurn) ? (left ? CRGB(255, 0, 0) : CRGB(0, 40, 255))
                                               : CRGB(CRGB::Black);
  }
}

// Pulse: each pick makes the whole strip beat like a heart, a strong pulse
// and a softer second one 180 ms later, in the note color. With nothing
// played for 2 s it keeps a slow, dim heartbeat in the static color.
// Speed = idle heart rate (40-120 BPM), Trail = how long each beat glows.
void EffectEngine::renderPulse(const Settings& s, const AudioFeatures& a, uint32_t now) {
  static constexpr uint32_t DUB_MS  = 180;
  static constexpr uint32_t IDLE_MS = 2000;

  if (a.attackDetected) {
    pulseAt_    = now;
    pulseK_     = fmaxf(0.35f, a.attackStrength);
    pulseColor_ = noteOrStatic(s, a);
  } else if (a.level <= 0.0f && now - attackAt_ >= IDLE_MS &&
             now - pulseAt_ >= 60000u / (40u + s.speed * 8u / 10u)) {
    pulseAt_    = now;
    pulseK_     = 0.3f;
    pulseColor_ = toCRGB(s.staticColor);
  }

  const float tau = 40.0f + s.trail * 2.0f;              // ms, 42-240
  const float age = (float)(now - pulseAt_);
  float env = expf(-age / tau);
  if (age >= DUB_MS) env += 0.6f * expf(-(age - DUB_MS) / tau);
  fill_solid(leds_, n_, scaled(pulseColor_, pulseK_ * fminf(env, 1.0f)));
}

// Peak hold VU: a level bar in the note color (static color with no note),
// brighter toward its tip, and a white dot that holds the recent peak for
// 0.6 s, then falls back. Speed = how fast the peak dot falls.
void EffectEngine::renderPeakHoldVu(const Settings& s, const AudioFeatures& a, uint32_t now, float dt) {
  static constexpr uint32_t HOLD_MS = 600;
  const float top = constrain(a.level, 0.0f, 1.0f) * n_;   // lit LEDs, fractional
  if (top >= peak_) {
    peak_          = top;
    peakHoldUntil_ = now + HOLD_MS;
  } else if ((int32_t)(now - peakHoldUntil_) >= 0) {
    peak_ = fmaxf(top, peak_ - dt * (2.0f + s.speed * 0.3f));   // LEDs/s
  }

  const CRGB c = noteOrStatic(s, a);
  for (uint16_t i = 0; i < n_; i++) {
    const float edge = constrain(top - i, 0.0f, 1.0f);           // soft tip
    const float ramp = fminf(1.0f, 0.3f + 0.7f * (i + 1) / fmaxf(top, 1.0f));
    leds_[idx(s, i)] = scaled(c, edge * ramp);
  }
  if (peak_ > 0.5f) leds_[idx(s, min((int)ceilf(peak_) - 1, n_ - 1))] = CRGB::White;
}

// Center burst: each pick bursts out from the middle of the strip, a filled
// glow growing toward both ends (further for harder picks), whiter at the
// core and in the note color at the edge, leaving an afterglow.
// Speed = how fast it grows, Trail = afterglow.
void EffectEngine::renderCenterBurst(const Settings& s, const AudioFeatures& a, float dt) {
  fadeToBlackBy(leds_, n_, trailFade(s));
  const float center = (n_ - 1) / 2.0f;
  if (a.attackDetected) {
    burstK_      = fmaxf(0.3f, a.attackStrength);
    burstR_      = 0.0f;
    burstMax_    = (center + 1.0f) * (0.4f + 0.6f * burstK_);
    burstColor_  = noteOrStatic(s, a);
    burstActive_ = true;
  }
  if (!burstActive_) return;

  burstR_ += dt * (10.0f + s.speed * 0.5f);              // LEDs/s
  if (burstR_ >= burstMax_) { burstR_ = burstMax_; burstActive_ = false; }
  for (uint16_t i = 0; i < n_; i++) {                    // symmetric: no idx() needed
    const float d = fabsf(i - center);
    const float w = constrain(burstR_ + 0.5f - d, 0.0f, 1.0f);   // soft edge
    if (w <= 0.0f) continue;
    const uint8_t white = (uint8_t)(160.0f * fmaxf(0.0f, 1.0f - d / fmaxf(burstR_, 1.0f)));
    leds_[i] |= scaled(blend(burstColor_, CRGB(CRGB::White), white), w * (0.5f + 0.5f * burstK_));
  }
}

// Note rain: each pick drops a raindrop in the note color from the far end
// of the strip; it falls toward LED 0, speeding up, and splashes there. A
// ringing note adds smaller drops (up to ~3 per second at full level).
// Speed = gravity, Trail = tail.
void EffectEngine::renderNoteRain(const Settings& s, const AudioFeatures& a, float dt) {
  fadeToBlackBy(leds_, n_, trailFade(s));

  auto spawn = [&](float k) {
    int slot = 0;   // free slot, otherwise the lowest drop (about to splash)
    for (int d = 0; d < MAX_DROPS; d++) {
      if (!drops_[d].active) { slot = d; break; }
      if (drops_[d].pos < drops_[slot].pos) slot = d;
    }
    drops_[slot] = {(float)(n_ - 1), 0.0f, k, noteOrStatic(s, a), true};
    return slot;
  };
  if (a.attackDetected) youngestDrop_ = spawn(fmaxf(0.4f, a.attackStrength));
  if (a.level > 0.0f) {
    rainAcc_ += dt * a.level * 3.0f;
    if (rainAcc_ >= 1.0f) { rainAcc_ -= 1.0f; spawn(0.25f + 0.25f * a.level); }
  } else {
    rainAcc_ = 0.0f;
  }

  const float g = 20.0f + s.speed * 1.2f;                // LEDs/s^2
  for (Drop& d : drops_) {
    if (!d.active) continue;
    d.vel += g * dt;
    d.pos -= d.vel * dt;
    const CRGB c = scaled(d.color, d.k);
    if (d.pos <= 0.0f) {                                 // splash at LED 0
      leds_[idx(s, 0)] |= c;
      if (n_ > 1) leds_[idx(s, 1)] |= scaled(c, 0.5f);
      d.active = false;
      continue;
    }
    dotAt(s, d.pos, c);
  }
}

// Frequency bands (readme.md Effect 6): the strip is split into low (red),
// mid (green) and high (blue) parts, 5 + 6 + 5 LEDs of 16. In each part a bar
// grows from its middle with that band's level. Trail = fall-back.
void EffectEngine::renderBands(const Settings& s, const AudioFeatures& a) {
  fadeToBlackBy(leds_, n_, trailFade(s));
  const int   edge[4]  = {0, (n_ * 5 + 8) / 16, (n_ * 11 + 8) / 16, (int)n_};
  const float level[3] = {a.low, a.mid, a.high};
  for (int b = 0; b < 3; b++) {
    const int len = edge[b + 1] - edge[b];
    if (len <= 0 || level[b] <= 0.0f) continue;
    const float center = (len - 1) / 2.0f;
    const float reach  = level[b] * (center + 1.0f);
    const CRGB  c      = scaled(BAND_COLOR[b], 0.25f + 0.75f * level[b]);
    for (int i = 0; i < len; i++) {
      const float w = constrain(reach - fabsf(i - center), 0.0f, 1.0f);   // soft edge
      if (w > 0.0f) leds_[idx(s, edge[b] + i)] |= scaled(c, w);
    }
  }
}

// Tone color: the whole strip in one color mixed from the bands, red for low,
// green for mid, blue for high, as bright as the playing. A dark tone reads
// red to amber, a bright one cyan to blue.
void EffectEngine::renderToneColor(const AudioFeatures& a, float dt) {
  const float in[3] = {a.low, a.mid, a.high};
  float top = 0.0f;
  for (int b = 0; b < 3; b++) {
    tone_[b] += (in[b] - tone_[b]) * fminf(1.0f, dt / (in[b] > tone_[b] ? 0.03f : 0.12f));
    top = fmaxf(top, tone_[b]);
  }
  CRGB c = CRGB::Black;
  if (top > 0.02f) {
    for (int b = 0; b < 3; b++) {
      const float share = tone_[b] / top;   // squared: purer colors
      c += scaled(BAND_COLOR[b], share * share);
    }
    c = scaled(c, fminf(1.0f, top * 1.2f));
  }
  fill_solid(leds_, n_, c);
}

// On the beat: the two halves of the strip flash in turn on every beat of the
// tempo picked up from the playing, in the note color, and keep going between
// picks. Until there is a tempo each pick flashes the whole strip instead.
// Trail = how long a flash glows.
void EffectEngine::renderBeat(const Settings& s, const AudioFeatures& a, float dt) {
  const bool newBeat = a.tempoValid && a.beat != beat_;
  // hadTempo_: the pick that completes a tempo is a beat, but not counted yet.
  if (newBeat || (a.attackDetected && !hadTempo_)) {
    beatK_     = a.tempoValid ? 1.0f : fmaxf(0.35f, a.attackStrength);
    beatColor_ = noteOrStatic(s, a);
  }
  beat_     = a.beat;
  hadTempo_ = a.tempoValid;
  beatK_ *= expf(-dt / (0.05f + s.trail * 0.004f));   // 54-450 ms

  const CRGB on  = scaled(beatColor_, beatK_);
  const CRGB off = a.tempoValid ? scaled(beatColor_, beatK_ * 0.12f) : on;
  for (uint16_t i = 0; i < n_; i++) {
    const bool secondHalf = i >= (n_ + 1) / 2;
    leds_[idx(s, i)] = secondHalf == (bool)(a.beat & 1) ? on : off;
  }
}

// Color wipe: a new color sweeps over the previous one, end to end, going
// through the note colors in steps of 5 so neighbors differ. Speed = sweep.
void EffectEngine::renderWipe(const Settings& s, float dt) {
  move_ += dt * (0.15f + s.speed * 0.015f) * n_;       // LEDs, 0.15-1.65 sweeps/s
  if (move_ < 0.0f || move_ >= n_ + 1.0f) { move_ = 0.0f; colorStep_ = (colorStep_ + 5) % 12; }
  const CRGB now = toCRGB(s.noteColors[colorStep_ % 12]);
  const CRGB old = toCRGB(s.noteColors[(colorStep_ + 7) % 12]);
  for (uint16_t i = 0; i < n_; i++) {
    leds_[idx(s, i)] = blend(old, now, (uint8_t)(255.0f * constrain(move_ - i, 0.0f, 1.0f)));
  }
}

// Theater chase: every third LED lit, stepping along like the bulbs around a
// theater sign, over a dim glow of the same color. Speed = steps.
void EffectEngine::renderTheater(const Settings& s, float dt) {
  move_ = fmodf(fabsf(move_) + dt * (1.0f + s.speed * 0.14f), 3.0f);   // 1-15 steps/s
  const CRGB c = toCRGB(s.staticColor);
  for (uint16_t i = 0; i < n_; i++) leds_[idx(s, i)] = i % 3 == (int)move_ % 3 ? c : scaled(c, 0.06f);
}

// Bouncing balls: three balls in three note colors dropped at LED 0's end,
// each losing a little height per bounce and thrown up again once it lies
// still. Speed = how fast time runs, Trail = tail.
void EffectEngine::renderBalls(const Settings& s, float dt) {
  static constexpr float G = 2.0f;                     // strip lengths/s^2
  fadeToBlackBy(leds_, n_, trailFade(s));
  dt *= 0.4f + s.speed * 0.016f;
  for (int b = 0; b < MAX_BALLS; b++) {
    Ball& ball = balls_[b];
    ball.v -= G * dt;
    ball.h += ball.v * dt;
    if (ball.h <= 0.0f) {
      ball.h  = 0.0f;
      ball.v0 = ball.v0 * (0.90f - 0.05f * b);
      if (ball.v0 < 0.35f) ball.v0 = 1.95f - 0.15f * b;   // 1.95: up to 95 % of the strip
      ball.v = ball.v0;
    }
    dotAt(s, fminf(ball.h, 1.0f) * (n_ - 1), toCRGB(s.noteColors[(b * 4) % 12]));
  }
}

// Meteor: a bright head falls along the strip and its tail burns out
// unevenly; the next one has the next color. Speed = fall, Trail = tail.
void EffectEngine::renderMeteor(const Settings& s, float dt) {
  const uint8_t fade = trailFade(s);
  for (uint16_t i = 0; i < n_; i++) if (random8() < 110) leds_[i].fadeToBlackBy(min(255, fade * 2));
  move_ += dt * (4.0f + s.speed * 0.3f);               // LEDs/s
  if (move_ < 0.0f || move_ > n_ * 1.8f + 3.0f) { move_ = 0.0f; colorStep_ = (colorStep_ + 1) % 12; }
  const float pos  = n_ - 1 - move_;                   // from the far end toward LED 0
  const CRGB  c    = toCRGB(s.noteColors[colorStep_ % 12]);
  dotAt(s, pos + 1.0f, c);
  dotAt(s, pos, blend(c, CRGB(CRGB::White), 110));
}

// Juggle: dots in different note colors swinging end to end at different
// rates, weaving through each other. Speed = swing, Trail = tail.
void EffectEngine::renderJuggle(const Settings& s, float dt) {
  fadeToBlackBy(leds_, n_, trailFade(s));
  move_ = fmodf(fabsf(move_) + dt * (0.3f + s.speed * 0.022f), 2.0f * (float)M_PI * 20.0f);
  const int dots = n_ < 12 ? 3 : 4;
  for (int d = 0; d < dots; d++) {
    // Rates in steps of 0.35 = 7/20: all of them line up when move_ wraps.
    const float p = 0.5f + 0.5f * sinf(move_ * (1.0f + 0.35f * d) + d);
    dotAt(s, p * (n_ - 1), toCRGB(s.noteColors[(d * 12 / dots) % 12]));
  }
}

// Plasma: colors from three slow waves flowing through each other. Speed.
void EffectEngine::renderPlasma(const Settings& s, float dt) {
  move_ = fmodf(fabsf(move_) + dt * (4.0f + s.speed * 0.9f), 65536.0f);
  const uint16_t t = (uint16_t)move_;
  for (uint16_t i = 0; i < n_; i++) {
    const uint8_t x   = (uint8_t)(i * 200 / n_);
    const uint8_t hue = (sin8(x + t) + sin8(x / 2 + 80 - t * 2) + sin8(t / 2 - x)) / 3 + t / 4;
    leds_[idx(s, i)] = CHSV(hue, 235, 130 + scale8(sin8(x * 2 - t * 2), 125));
  }
}

// Confetti: specks in random note colors pop up and fade. Speed = how many
// (~2-28 per second), Trail = how long they last.
void EffectEngine::renderConfetti(const Settings& s, float dt) {
  fadeToBlackBy(leds_, n_, (uint8_t)max(1, trailFade(s) / 3));
  twinkleAcc_ += dt * (2.0f + s.speed * 0.26f);
  while (twinkleAcc_ >= 1.0f) {
    twinkleAcc_ -= 1.0f;
    leds_[random16(n_)] = toCRGB(s.noteColors[random8(12)]);
  }
}

// Candle: the static color flickering like a flame, all LEDs together with
// small differences between them. Speed = how restless it is.
void EffectEngine::renderCandle(const Settings& s, float dt) {
  move_ = fmodf(fabsf(move_) + dt * (100.0f + s.speed * 8.0f), 65536.0f);
  const uint16_t t = (uint16_t)move_;
  const CRGB     c = toCRGB(s.staticColor);
  const int  flame = inoise8(t) + inoise8(t * 3u, 900) / 2;             // slow sway + quick flicker
  for (uint16_t i = 0; i < n_; i++) {
    const int own = inoise8(i * 90, t) / 2;
    // In integers: a float constrain() here crashes the ESP32 compiler (GCC 8.4).
    CRGB led = c;
    led.nscale8_video((uint8_t)constrain((flame + own - 100) * 255 / 200, 31, 255));
    leds_[idx(s, i)] = led;
  }
}

// Starts a firework: a harder pick flies higher and bursts wider. Returns its
// slot: a free one, otherwise the one that burst longest ago.
int EffectEngine::launch(const CRGB& color, float strength) {
  int slot = 0;
  for (int i = 0; i < MAX_SHELLS; i++) {
    if (shells_[i].stage == Shell::IDLE) { slot = i; break; }
    if (shells_[i].age > shells_[slot].age) slot = i;
  }
  const float k = constrain(strength, 0.3f, 1.0f);
  Shell& f = shells_[slot];
  f.stage = Shell::CLIMBING;
  f.pos   = 0.0f;
  f.top   = (n_ - 1) * (0.35f + 0.35f * k + random8() / 1700.0f);       // 0.46-0.85 of the strip
  f.reach = n_ * (0.18f + 0.22f * k);
  f.age   = 0.0f;
  f.k     = 0.65f + 0.35f * k;
  f.color = color;
  return slot;
}

// Fireworks: a small warm rocket climbs, slowing down, and bursts with a
// white flash into sparks of its color that spread, crackle and go out.
// Speed = how fast it climbs, Trail = glow.
void EffectEngine::drawFireworks(const Settings& s, float dt) {
  static const float SPARK[] = {-1.0f, -0.62f, -0.28f, 0.28f, 0.62f, 1.0f};
  fadeToBlackBy(leds_, n_, trailFade(s));
  for (Shell& f : shells_) {
    if (f.stage == Shell::CLIMBING) {
      // Fast at first, slower near the top. The +1 makes it arrive.
      f.pos += dt * (2.0f + s.speed * 0.06f) * (f.top - f.pos + 1.0f + n_ * 0.1f);
      if (f.pos < f.top) { dotAt(s, f.pos, CRGB(210, 115, 35)); continue; }
      f.pos   = f.top;
      f.stage = Shell::BURST;
    }
    if (f.stage != Shell::BURST) continue;
    f.age += dt;
    const float glow = f.k * expf(-f.age * 1.9f);
    if (glow < 0.04f) { f.stage = Shell::IDLE; continue; }
    const float r     = f.reach * (1.0f - expf(-f.age * 5.0f));
    const float white = fmaxf(0.0f, 1.0f - f.age * 6.0f);               // flash, ~160 ms
    const CRGB  c     = blend(f.color, CRGB(CRGB::White), (uint8_t)(white * 220.0f));
    for (float d : SPARK) {
      if (f.age > 0.35f && random8() < 90) continue;                    // crackle
      dotAt(s, f.pos + d * r, scaled(c, glow));
    }
    if (white > 0.0f) dotAt(s, f.pos, scaled(c, f.k));
  }
}

// Lightning: each pick strikes 2-4 quick, nearly white flashes, each on its
// own part of the strip; a harder pick strikes wider and more often. The sky
// glows faintly in the note color while the sound rings.
void EffectEngine::renderLightning(const Settings& s, const AudioFeatures& a, float dt) {
  if (a.attackDetected) {
    boltPower_ = constrain(a.attackStrength, 0.3f, 1.0f);
    boltLeft_  = 2 + (int)lroundf(boltPower_ * 2.0f);
    boltWait_  = 0.0f;
    boltColor_ = noteOrStatic(s, a);
  }
  boltK_ *= expf(-dt / 0.045f);
  boltWait_ -= dt;
  if (boltLeft_ > 0 && boltWait_ <= 0.0f) {
    const int len = max(1, (int)lroundf(n_ * (0.3f + 0.7f * boltPower_) * (0.6f + random8() / 640.0f)));
    boltFrom_ = random16(max(1, n_ - len + 1));
    boltTo_   = boltFrom_ + len;
    boltK_    = (0.5f + 0.5f * boltPower_) * (0.7f + random8() / 850.0f);
    boltWait_ = 0.05f + random8() / 2800.0f;            // 50-140 ms between strikes
    boltLeft_--;
  }
  const CRGB sky  = scaled(noteOrStatic(s, a), 0.12f * a.level);
  const CRGB bolt = scaled(blend(boltColor_, CRGB(CRGB::White), 190), boltK_);
  for (int i = 0; i < n_; i++) leds_[i] = sky | (i >= boltFrom_ && i < boltTo_ ? bolt : scaled(bolt, 0.15f));
}

// Paint: each pick sweeps its note color over the previous one, and the color
// stays until the next pick, slowly drying out. Speed = sweep, Trail = how
// long the color lasts (time constant 0.3-6 s).
void EffectEngine::renderPaint(const Settings& s, const AudioFeatures& a, float dt) {
  if (a.attackDetected) {
    paintOld_   = scaled(paintColor_, paintK_);
    paintColor_ = noteOrStatic(s, a);
    paintK_     = 0.5f + 0.5f * constrain(a.attackStrength, 0.0f, 1.0f);
    paintPos_   = 0.0f;
  }
  paintK_ *= expf(-dt / (0.3f + s.trail * 0.057f));
  if (paintPos_ < n_) paintPos_ += dt * (1.0f + s.speed * 0.07f) * n_;   // 1-8 sweeps/s
  const CRGB c = scaled(paintColor_, paintK_ < 0.02f ? 0.0f : paintK_);
  for (int i = 0; i < n_; i++) {
    leds_[idx(s, i)] = blend(paintOld_, c, (uint8_t)(255.0f * constrain(paintPos_ - i, 0.0f, 1.0f)));
  }
}

// Sound wave: the loudness starts in the middle and travels out to both ends
// in the note color, so the strip shows the last moments of the playing.
// Speed = how fast it travels.
void EffectEngine::renderSoundWave(const Settings& s, const AudioFeatures& a, float dt) {
  const int mid = n_ / 2;                              // symmetric: no idx() needed
  const CRGB c  = scaled(noteOrStatic(s, a), a.level * a.level);   // squared: stronger contrast
  flowAcc_ += dt * (4.0f + s.speed * 0.36f);           // LEDs/s
  while (flowAcc_ >= 1.0f) {
    flowAcc_ -= 1.0f;
    for (int i = n_ - 1; i > mid; i--) leds_[i] = leds_[i - 1];
    leds_[mid] = c;
  }
  for (int i = 0; i < mid; i++) leds_[i] = leds_[n_ - 1 - i];
}

// Loud rainbow: a rainbow that wakes up with the playing: brighter and faster
// the louder it is, with a white glitter on each pick. Speed.
void EffectEngine::renderLoudRainbow(const Settings& s, const AudioFeatures& a, float dt) {
  move_ = fmodf(fabsf(move_) + dt * (8.0f + s.speed * 2.5f) * (0.15f + a.level), 256.0f);
  const uint8_t v = (uint8_t)(12.0f + 243.0f * constrain(a.level, 0.0f, 1.0f));
  for (uint16_t i = 0; i < n_; i++) leds_[idx(s, i)] = CHSV((uint8_t)((int)move_ + i * 256 / n_), 240, v);
  if (a.attackDetected) { boltK_ = fmaxf(0.4f, a.attackStrength); boltFrom_ = random8(3); }
  boltK_ *= expf(-dt / 0.08f);
  if (boltK_ > 0.03f) {
    const CRGB white = scaled(CRGB(CRGB::White), boltK_);
    for (int i = boltFrom_; i < n_; i += 3) leds_[i] |= white;
  }
}

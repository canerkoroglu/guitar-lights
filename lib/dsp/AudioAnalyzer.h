/*
 * AudioAnalyzer — the whole analysis chain for DC-free guitar samples:
 *
 *   2 kHz low-pass   -> level and pitch paths only (ADC hiss)
 *   EnvelopeDetector -> dB -> 0..1 level           Phase 2
 *   NoiseFloor       -> automatic noise gate
 *   AttackDetector   -> attack events              Phase 3
 *   BandAnalyzer     -> low / mid / high levels       Phase 6
 *   PitchDetector    -> YIN estimate every 16 ms   Phase 4
 *   PitchTracker     -> steady note, cents, hold   Phase 4
 *
 * Plain C++: the firmware (src/AudioDsp) and the host unit tests run
 * exactly the same code.
 */
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>
#include "Biquad.h"
#include "EnvelopeDetector.h"
#include "NoiseFloor.h"
#include "AttackDetector.h"
#include "BandAnalyzer.h"
#include "PitchDetector.h"
#include "PitchTracker.h"

struct AnalyzerParams {
  bool  autoGate  = false;    // gate follows the measured noise (NoiseFloor) instead of gateDb
  float gateDb    = -45.0f;   // manual gate: quieter = silence (level 0, no attacks, no pitch)
  float fullDb    = -6.0f;    // this loud = level 1
  float releaseMs = 120.0f;   // level fall time
  float attackDb  = 6.0f;     // attack threshold: rise within 12 ms
  float pitchConf = 0.85f;    // minimum periodicity for a pitch (1 - YIN threshold)
};

struct AnalyzerOutput {
  float      level = 0.0f, db = -120.0f, rise = 0.0f;
  float      gateDb  = -45.0f;     // gate in use (manual, or automatic)
  float      noiseDb = 0.0f;       // NoiseFloor estimate, kept up to date in both modes
  uint32_t   attacks = 0;          // increments once per attack
  float      attackStrength = 0.0f;
  float      band[BandAnalyzer::BANDS] = {};   // low, mid, high: 0..1
  PitchState pitch;
  float      velocity = 0.0f;      // semitones per second of pitch.midi
};

class AudioAnalyzer {
public:
  static constexpr size_t PITCH_HOP    = 256;    // YIN every 16 ms
  static constexpr size_t PITCH_WINDOW = 384;    // YIN integration window (24 ms)
  static constexpr float  MIN_HZ       = 70.0f;  // below low E, covers drop D (73.4 Hz)
  static constexpr float  MAX_HZ       = 1400.0f;// above E6, 24th fret on high E
  // Level/pitch low-pass. Most of the ESP32 ADC's noise is above 2 kHz
  // (measured on the XIAO: ~80% of it), while the guitar's fundamentals end
  // at 1319 Hz (E6): this removes ~7 dB of noise and ~0.75 dB of E6. The
  // attack detector still gets the full band, for the pick click.
  static constexpr float  LEVEL_LP_HZ  = 2000.0f;

  void configure(float sampleRate, float fullScaleLsb);
  void process(const float* ac, size_t n, const AnalyzerParams& p);
  const AnalyzerOutput& output() const { return out_; }

private:
  void analyzePitch(const AnalyzerParams& p);

  float            fs_ = 16000.0f, fullScale_ = 900.0f, releaseMs_ = -1.0f;
  Biquad           lp_;
  EnvelopeDetector env_;
  NoiseFloor       noise_;
  uint32_t         hopsSinceAttack_ = 0;
  AttackDetector   att_;
  BandAnalyzer     bands_;
  PitchDetector    yin_;
  PitchTracker     tracker_;

  float              hop_[AttackDetector::HOP] = {};     // full band, for attacks
  float              hopLp_[AttackDetector::HOP] = {};   // low-passed, for the level
  size_t             hopFill_ = 0;
  std::vector<float> ring_, frame_;   // latest samples for YIN
  size_t             ringPos_ = 0, filled_ = 0, sincePitch_ = 0;
  float              prevMidi_ = 0.0f;
  bool               prevValid_ = false;
  AnalyzerOutput     out_;
};

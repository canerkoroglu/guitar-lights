/*
 * BandAnalyzer — Phase 6 (readme.md): how much low, mid and high there is in
 * the guitar signal, each as a 0..1 level.
 *
 *   low    below 250 Hz      fundamentals of the wound strings
 *   mid    250-1000 Hz       fundamentals of the high strings, first overtones
 *   high   above 1000 Hz     upper overtones, pick click, scrapes
 *
 * IIR crossovers (24 dB per octave) instead of an FFT: cheap, and no block
 * latency. Each band covers the loudest RANGE_DB below its full level. A
 * string has much less energy in its overtones than in its fundamental, so
 * mid and high reach full level earlier (TILT_DB); otherwise they would
 * hardly ever light up. Each band has its own noise estimate, learnt while
 * the overall gate is closed: most ADC noise sits in the high band.
 *
 * Plain C++ (no Arduino), so it also runs in host unit tests.
 */
#pragma once
#include <cstddef>
#include "Biquad.h"
#include "EnvelopeDetector.h"

class BandAnalyzer {
public:
  enum Band { LOW_BAND = 0, MID_BAND, HIGH_BAND, BANDS };
  static constexpr float SPLIT_LO_HZ = 250.0f;
  static constexpr float SPLIT_HI_HZ = 1000.0f;

  void  configure(float sampleRate, float fullScaleLsb);
  // One hop of full-band AC samples. gateOpen: the overall level is above the
  // noise gate. fullDb: overall full scale (level 1).
  void  processHop(const float* x, size_t n, bool gateOpen, float fullDb, float releaseMs);
  float level(int band) const { return level_[band]; }
  float db(int band) const { return db_[band]; }
  float noiseDb(int band) const { return noise_[band]; }

private:
  float            fs_ = 16000.0f, fullScale_ = 900.0f, releaseMs_ = -1.0f;
  Biquad           lowLp_[2], midHp_[2], midLp_[2], highHp_[2];   // two sections each
  EnvelopeDetector env_[BANDS];
  float            db_[BANDS]    = {-120.0f, -120.0f, -120.0f};
  float            noise_[BANDS] = {-30.0f, -30.0f, -30.0f};
  float            level_[BANDS] = {};
};

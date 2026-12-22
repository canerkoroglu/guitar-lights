#include "BandAnalyzer.h"
#include <cmath>

static constexpr float ATTACK_MS      = 3.0f;
static constexpr float NOISE_DOWN_S   = 0.3f;    // noise estimate follows a drop quickly,
static constexpr float NOISE_UP_S     = 3.0f;    // and a rise slowly (a note's tail is not noise)
static constexpr float NOISE_MARGIN   = 5.0f;    // band level starts this far above its noise
static constexpr float MIN_RANGE_DB   = 6.0f;
static constexpr float RANGE_DB       = 30.0f;   // narrower than the VU, so the bands stand apart
static constexpr float CLOSE_MS       = 40.0f;   // fade when the gate closes
static constexpr float TILT_DB[BandAnalyzer::BANDS] = {0.0f, 4.0f, 10.0f};

void BandAnalyzer::configure(float fs, float fullScaleLsb) {
  fs_        = fs;
  fullScale_ = fullScaleLsb;
  for (int k = 0; k < 2; k++) {
    lowLp_[k].lowPass(fs, SPLIT_LO_HZ);
    midHp_[k].highPass(fs, SPLIT_LO_HZ);
    midLp_[k].lowPass(fs, SPLIT_HI_HZ);
    highHp_[k].highPass(fs, SPLIT_HI_HZ);
  }
}

void BandAnalyzer::processHop(const float* x, size_t n, bool gateOpen, float fullDb, float releaseMs) {
  if (releaseMs != releaseMs_) {
    releaseMs_ = releaseMs;
    for (EnvelopeDetector& e : env_) e.configure(fs_, ATTACK_MS, releaseMs);
  }
  for (size_t i = 0; i < n; i++) {
    const float mid      = midHp_[1].process(midHp_[0].process(x[i]));
    const float y[BANDS] = {lowLp_[1].process(lowLp_[0].process(x[i])),
                            midLp_[1].process(midLp_[0].process(mid)),
                            highHp_[1].process(highHp_[0].process(x[i]))};
    for (int b = 0; b < BANDS; b++) env_[b].process(&y[b], 1);
  }

  const float dt = n / fs_;
  for (int b = 0; b < BANDS; b++) {
    db_[b] = EnvelopeDetector::toDb(env_[b].envelope(), fullScale_);
    if (!gateOpen) {
      noise_[b] += (db_[b] - noise_[b]) * (1.0f - std::exp(-dt / (db_[b] < noise_[b] ? NOISE_DOWN_S : NOISE_UP_S)));
      level_[b] *= std::exp(-dt * 1000.0f / CLOSE_MS);
      if (level_[b] < 0.01f) level_[b] = 0.0f;
      continue;
    }
    const float full  = fullDb - TILT_DB[b];
    const float floor = std::fmin(std::fmax(noise_[b] + NOISE_MARGIN, full - RANGE_DB), full - MIN_RANGE_DB);
    level_[b] = EnvelopeDetector::normalize(db_[b], floor, full);
  }
}

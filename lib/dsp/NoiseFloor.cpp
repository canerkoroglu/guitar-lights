#include "NoiseFloor.h"
#include <cmath>

static constexpr float WINDOW_S   = 1.0f;
static constexpr float DOWN_S     = 0.3f;    // time constant when the noise drops
static constexpr float RISE_NEAR  = 3.0f;    // dB/s when within 10 dB above
static constexpr float RISE_FAR   = 1.0f;    // dB/s when further above

void NoiseFloor::configure(float hopSeconds) {
  dt_    = hopSeconds;
  aDown_ = 1.0f - std::exp(-dt_ / DOWN_S);
  len_   = (size_t)std::lround(WINDOW_S / dt_);
  if (len_ < 2) len_ = 2;
  if (len_ > MAX_HOPS) len_ = MAX_HOPS;
  pos_ = filled_ = 0;
  floor_ = FLOOR_MAX;
}

void NoiseFloor::update(float db, bool quiet) {
  hist_[pos_] = db;
  pos_ = (pos_ + 1) % len_;
  if (filled_ < len_) filled_++;

  float lo = hist_[0], hi = hist_[0];
  for (size_t i = 1; i < filled_; i++) {
    if (hist_[i] < lo) lo = hist_[i];
    if (hist_[i] > hi) hi = hist_[i];
  }

  if (hi < floor_) {
    floor_ += (hi - floor_) * aDown_;
    return clamp();
  }
  if (!quiet || filled_ < len_ || hi - lo >= STEADY_DB) return clamp();

  // Trend: mean of the older half against the newer half (pos_ = oldest).
  const size_t half = len_ / 2;
  float older = 0.0f, newer = 0.0f;
  for (size_t i = 0; i < half; i++) {
    older += hist_[(pos_ + i) % len_];
    newer += hist_[(pos_ + half + i) % len_];
  }
  if (std::fabs(older - newer) / half < TREND_DB) {
    const float rate = (hi - floor_ > 10.0f) ? RISE_FAR : RISE_NEAR;
    floor_ = std::fmin(hi, floor_ + rate * dt_);
  }
  clamp();
}

void NoiseFloor::clamp() {
  if (floor_ < FLOOR_MIN) floor_ = FLOOR_MIN;
  if (floor_ > FLOOR_MAX) floor_ = FLOOR_MAX;
}

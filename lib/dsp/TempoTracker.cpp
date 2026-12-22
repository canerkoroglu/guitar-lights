#include "TempoTracker.h"
#include <cmath>
#include <initializer_list>

static constexpr float    PI_F       = 3.14159265f;
static constexpr float    MIN_PERIOD = 60000.0f / 180.0f;
static constexpr float    MAX_PERIOD = 60000.0f / 60.0f;
static constexpr float    STEP       = 1.01f;     // tempo grid, 1 %
static constexpr uint32_t WINDOW_MS  = 7000;      // picks older than this are forgotten
static constexpr int      MIN_ONSETS = 6;
static constexpr float    ACCEPT     = 0.90f;     // how closely picks must line up for a new tempo
static constexpr float    SAME       = 0.06f;     // relative change still treated as the same tempo
static constexpr float    EIGHTHS    = 0.97f;     // beat preferred over its eighth notes when both fit

// Mean phase vector of the picks against a beat of this period, and against
// its eighth notes (twice the angle). offset = ms from a beat to `now`.
TempoTracker::Fit TempoTracker::fit(float period, uint32_t now) const {
  float c1 = 0, s1 = 0, c2 = 0, s2 = 0, sum = 0;
  for (int i = 0; i < n_; i++) {
    const float age = (float)(now - t_[i]);
    const float w   = 1.0f - 0.5f * age / WINDOW_MS;     // recent picks count more
    const float a   = 2.0f * PI_F * std::fmod(age, period) / period;
    const float c = std::cos(a), s = std::sin(a);
    c1 += w * c;                s1 += w * s;
    c2 += w * (c * c - s * s);  s2 += w * (2.0f * s * c);
    sum += w;
  }
  const float r1 = std::sqrt(c1 * c1 + s1 * s1) / sum;
  const float r2 = EIGHTHS * std::sqrt(c2 * c2 + s2 * s2) / sum;
  float turn = r1 >= r2 ? std::atan2(s1, c1) / (2.0f * PI_F) : std::atan2(s2, c2) / (4.0f * PI_F);
  turn -= std::floor(turn);
  return {std::fmax(r1, r2), period, turn * period, r2 > r1};
}

float TempoTracker::clockPhase(uint32_t ms) const {
  const float p = ((float)(int32_t)(ms - refMs_) - refFrac_) / period_;
  return p - std::floor(p);
}

void TempoTracker::onset(uint32_t ms) {
  for (int i = MAX_ONSETS - 1; i > 0; i--) t_[i] = t_[i - 1];
  t_[0] = ms;
  if (n_ < MAX_ONSETS) n_++;
  while (n_ > 0 && ms - t_[n_ - 1] > WINDOW_MS) n_--;
  if (n_ < MIN_ONSETS) return;

  Fit   best = {0, 0, 0, false};
  float bestRank = 0.0f;
  for (float p = MIN_PERIOD; p <= MAX_PERIOD; p *= STEP) {
    const Fit   f    = fit(p, ms);
    const float oct  = std::log2(p / (60000.0f / 110.0f));
    const float rank = f.score * std::exp(-0.10f * oct * oct);
    if (rank > bestRank) { bestRank = rank; best = f; }
  }
  if (!best.period) return;
  for (float d : {-0.005f, -0.0025f, 0.0025f, 0.005f}) {   // refine between grid points
    const Fit f = fit(best.period * (1.0f + d), ms);
    if (f.score > best.score) best = f;
  }
  if (best.score < ACCEPT) { pendingPeriod_ = 0.0f; return; }

  const bool same = valid_ && std::fabs(best.period / period_ - 1.0f) < SAME;
  if (!same) {
    // A new tempo has to win twice in a row.
    if (pendingPeriod_ == 0.0f || std::fabs(best.period / pendingPeriod_ - 1.0f) >= SAME) {
      pendingPeriod_ = best.period;
      return;
    }
  }
  pendingPeriod_ = 0.0f;

  float offset = best.offset;
  if (same && best.eighths) {
    // Eighth notes fit two beat positions half a beat apart: keep the clock's.
    float d = offset / best.period - clockPhase(ms);
    d -= std::floor(d);
    if (d > 0.25f && d < 0.75f) offset += 0.5f * best.period;
  }
  if (same) {   // nudge the clock instead of jumping
    float d = offset / best.period - clockPhase(ms);
    d -= std::floor(d + 0.5f);
    offset = (clockPhase(ms) + 0.5f * d) * best.period;
    period_ += 0.5f * (best.period - period_);
    offset *= period_ / best.period;
  } else {
    period_ = best.period;
  }
  valid_   = true;
  refMs_   = ms;
  refFrac_ = -offset;
}

void TempoTracker::update(uint32_t ms) {
  if (!valid_) return;
  const float hold = std::fmax(4000.0f, 8.0f * period_);
  if (n_ == 0 || (float)(ms - t_[0]) > hold) {   // playing stopped
    valid_ = false;
    n_ = 0;
    pendingPeriod_ = 0.0f;
    phase_ = 0.0f;
    return;
  }
  const float p = clockPhase(ms);
  if (p < phase_ - 0.5f) beats_++;   // wrapped (a small backwards nudge does not count)
  phase_ = p;
}

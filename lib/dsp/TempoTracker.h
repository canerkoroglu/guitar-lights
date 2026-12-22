/*
 * TempoTracker — estimates the tempo from the times of the picks, and keeps a
 * beat clock running in time with them.
 *
 * For every tempo from 60 to 180 BPM it checks how well the recent picks line
 * up with that beat (the length of the mean phase vector: 1 = all on the
 * beat, near 0 = scattered) or with its eighth notes. The best tempo is
 * accepted only when the picks line up closely, so free playing gives no
 * tempo rather than a wrong one. A mild preference for ~110 BPM settles which
 * of two equally good multiples is "the" beat.
 *
 * Works on millisecond timestamps and has no Arduino code, so it also runs in
 * host unit tests.
 */
#pragma once
#include <cstdint>

class TempoTracker {
public:
  void     onset(uint32_t ms);           // call once per pick
  void     update(uint32_t ms);          // call every frame: drops a stale tempo, counts beats
  bool     valid() const { return valid_; }
  float    bpm() const { return valid_ ? 60000.0f / period_ : 0.0f; }
  float    phase() const { return phase_; }   // 0 = on the beat ... 1 = next beat
  uint32_t beats() const { return beats_; }   // increments on every beat

private:
  static constexpr int MAX_ONSETS = 14;

  struct Fit { float score, period, offset; bool eighths; };
  Fit   fit(float period, uint32_t now) const;
  float clockPhase(uint32_t ms) const;

  uint32_t t_[MAX_ONSETS] = {};   // newest first
  int      n_ = 0;
  bool     valid_ = false;
  float    period_ = 500.0f;      // ms per beat
  float    pendingPeriod_ = 0.0f;
  uint32_t refMs_ = 0;            // a beat, with refFrac_ ms added
  float    refFrac_ = 0.0f;
  float    phase_ = 0.0f;
  uint32_t beats_ = 0;
};

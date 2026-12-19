/*
 * NoiseFloor — automatic noise gate. Learns how loud the input is when
 * nothing is played, so the gate sits just above the noise without a
 * manual calibration, and follows it when the noise changes (another
 * cable, USB vs battery power, Wi-Fi load, a hand on the strings).
 *
 * The noise level is the peak of the VU envelope (dB) over the last
 * second. Once per hop:
 *
 *   window peak below the estimate -> follow it down quickly (0.3 s)
 *   window peak above the estimate -> rise slowly toward it (3 dB/s, or
 *     1 dB/s when more than 10 dB above), but only while the input looks
 *     like noise: steady (the envelope stayed within STEADY_DB over the
 *     window, with no trend: the two halves of the window differ by less
 *     than TREND_DB), no attack for a second and no pitch. A ringing note,
 *     the tail of a note fading into the noise, a decaying chord or picking
 *     never qualifies, so playing does not raise the gate.
 *
 * gate = estimate + MARGIN_DB. The estimate starts at FLOOR_MAX, so the
 * gate is closed at boot and settles onto the noise within about a second.
 *
 * Plain C++ (no Arduino), so it also runs in host unit tests.
 */
#pragma once
#include <cstddef>

class NoiseFloor {
public:
  static constexpr float MARGIN_DB = 5.0f;     // gate above the noise peaks
  static constexpr float FLOOR_MIN = -90.0f;
  static constexpr float FLOOR_MAX = -25.0f;   // gate at most -20 dB
  static constexpr float STEADY_DB = 3.0f;     // envelope range that still counts as noise
  static constexpr float TREND_DB  = 0.8f;     // max difference between the window's halves
  static constexpr size_t MAX_HOPS = 512;      // window ring size (1 s at 4 ms hops = 250)

  void  configure(float hopSeconds);
  // db: VU envelope in dB. quiet: no recent attack and no pitch.
  void  update(float db, bool quiet);
  float noiseDb() const { return floor_; }
  float gateDb() const { return floor_ + MARGIN_DB; }

private:
  void   clamp();

  float  dt_ = 0.004f, aDown_ = 0.0f;
  float  floor_ = FLOOR_MAX;
  float  hist_[MAX_HOPS] = {};
  size_t len_ = 250, pos_ = 0, filled_ = 0;
};

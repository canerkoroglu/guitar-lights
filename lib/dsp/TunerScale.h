#pragma once

namespace tuner {

constexpr float IN_TUNE_CENTS = 3.0f;
constexpr float CLOSE_CENTS   = 15.0f;
constexpr float RANGE_CENTS   = 50.0f;

enum class Zone { InTune, Close, Off };

inline Zone zone(float cents) {
  const float magnitude = cents < 0.0f ? -cents : cents;
  return magnitude <= IN_TUNE_CENTS ? Zone::InTune
       : magnitude <= CLOSE_CENTS ? Zone::Close
                                  : Zone::Off;
}

inline float position(float cents, int ledCount) {
  const float half = (ledCount - 1) * 0.5f;
  if (cents > RANGE_CENTS) cents = RANGE_CENTS;
  if (cents < -RANGE_CENTS) cents = -RANGE_CENTS;
  return half + cents / RANGE_CENTS * half;
}

}  // namespace tuner

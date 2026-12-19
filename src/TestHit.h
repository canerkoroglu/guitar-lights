/*
 * TestHit.h — a synthetic hard pick that rings for 1 s, mixed into the
 * audio features, so audio effects can be tried without a guitar
 * (serial "hit", web page "Test pick"). Called from loop() only.
 */
#pragma once
#include <Arduino.h>
#include "AudioFeatures.h"

namespace TestHit {
  void trigger(int midi);                        // MIDI note, clamped to 24..108
  void apply(AudioFeatures& a, uint32_t now);    // once per frame, after the real features
}

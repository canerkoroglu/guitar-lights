/*
 * AudioDsp.h — firmware wrapper around lib/dsp AudioAnalyzer:
 *
 *   Phase 2  VU level        Phase 3  attacks
 *   Phase 4  pitch (YIN + tracker: steady note, cents, confidence)
 *
 * process() runs in the audio task; snapshot() is safe from any task.
 */
#pragma once
#include <Arduino.h>
#include "Config.h"

namespace AudioDsp {
  void begin(float sampleRate, float fullScaleLsb);
  void process(const float* ac, size_t n, const Settings& s);

  struct Snapshot {
    float    level;           // 0..1 VU level
    float    db;              // envelope, dB re full scale
    float    gateDb;          // noise gate in use (manual or automatic)
    float    noiseDb;         // measured noise floor (NoiseFloor estimate)
    float    rise;            // last onset value (dB in 12 ms), for tuning
    uint32_t attacks;         // increments once per detected attack
    float    attackStrength;  // level at the last attack
    bool     pitchValid;
    float    midi;            // continuous MIDI pitch
    int      note;            // steady note with hysteresis, -1 if none
    float    cents;           // pitch relative to note
    float    confidence;      // 0..1 periodicity of the last accepted estimate
    float    velocity;        // semitones per second
    float    cpu;             // % of real time spent in process()
  };
  Snapshot snapshot();
}

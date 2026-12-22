/*
 * AudioFeatures.h — what the audio layer tells the effect engine each frame.
 *
 * Subset of the AudioFeatures model in readme.md, filled each frame from
 * AudioDsp. Effects consume the features without depending on the input
 * hardware details.
 */
#pragma once

struct AudioFeatures {
  float level;           // 0..1 normalized amplitude (envelope)
  bool  attackDetected;  // true for exactly one frame per pick attack
  float attackStrength;  // 0..1
  bool  pitchValid;      // a single note is currently detected
  float midiNote;        // continuous MIDI pitch: 45.0 = A2, 45.5 = A2 + 50 cents
  int   note;            // steady note with hysteresis (use for colors), -1 if none
  float cents;           // measured pitch offset from the steady note
  float pitchVelocity;   // semitones per second, + rising / - falling
  float low, mid, high;  // 0..1 level per frequency band (lib/dsp BandAnalyzer)
  bool  tempoValid;      // the picks follow a steady beat (lib/dsp TempoTracker)
  uint32_t beat;         // increments on every beat
};

/*
 * Host unit tests for the automatic noise gate (NoiseFloor), through the
 * same AudioAnalyzer the firmware runs, with XIAO ESP32S3 numbers.
 *
 *   pio test -e native
 */
#include <unity.h>
#include <cmath>
#include <cstdio>
#include <vector>
#include "AudioAnalyzer.h"
#include "PluckSynth.h"
#include "EnvelopeDetector.h"

static constexpr float  FS    = 16025.6f;   // actual rate on the XIAO ESP32S3
static constexpr float  FULL  = 1900.0f;    // LSB swing from 1.65 V bias to ~3.1 V
static constexpr size_t BLOCK = AudioAnalyzer::PITCH_HOP;   // firmware block size

struct Pluck { double t; float midi, peak; int string = 0; };
struct Noise { double t; float amp, hum; };   // from time t on: uniform +-amp LSB, 50 Hz hum

struct Step {
  double   t;
  float    level, gate, db;
  uint32_t attacks;
};

static float hz(float midi) { return 440.0f * std::pow(2.0f, (midi - 69.0f) / 12.0f); }

static std::vector<Step> run(const std::vector<Pluck>& plucks, const std::vector<Noise>& noise,
                             double seconds, bool autoGate = true) {
  PluckSynth     strings[2];
  AudioAnalyzer  an;
  AnalyzerParams p;
  p.autoGate = autoGate;
  strings[0].configure(FS);
  strings[1].configure(FS);
  an.configure(FS, FULL);

  std::vector<Step> steps;
  float    a[BLOCK], b[BLOCK];
  size_t   nextPluck = 0, nextNoise = 0;
  float    amp = 0.0f, hum = 0.0f;
  uint32_t rng = 5;
  for (size_t k = 0;; k++) {
    const double t = k * BLOCK / FS;
    if (t >= seconds) break;
    while (nextPluck < plucks.size() && plucks[nextPluck].t <= t) {
      const Pluck& e = plucks[nextPluck++];
      strings[e.string].pluck(hz(e.midi), e.peak);
    }
    while (nextNoise < noise.size() && noise[nextNoise].t <= t) {
      amp = noise[nextNoise].amp;
      hum = noise[nextNoise].hum;
      nextNoise++;
    }
    strings[0].render(a, BLOCK);
    strings[1].render(b, BLOCK);
    for (size_t i = 0; i < BLOCK; i++) {
      rng = rng * 1664525u + 1013904223u;
      const double ts = t + i / FS;
      a[i] += b[i] + amp * ((int32_t)rng / 2147483648.0f) + hum * (float)std::sin(2.0 * M_PI * 50.0 * ts);
    }
    an.process(a, BLOCK, p);
    const AnalyzerOutput& o = an.output();
    steps.push_back({t, o.level, o.gateDb, o.db, o.attacks});
  }
  return steps;
}

static const Step& at(const std::vector<Step>& s, double t) {
  size_t i = (size_t)(t * FS / BLOCK);
  if (i >= s.size()) i = s.size() - 1;
  return s[i];
}

static float maxOf(const std::vector<Step>& s, double from, double to, float Step::*f) {
  float m = -1e9f;
  for (const Step& x : s) if (x.t >= from && x.t < to && x.*f > m) m = x.*f;
  return m;
}

static uint32_t attacksBetween(const std::vector<Step>& s, double from, double to) {
  return at(s, to).attacks - at(s, from).attacks;
}

static const std::vector<Noise> BOARD_NOISE = {{0.0, 12.0f, 2.0f}};   // ~-43 dB envelope, as on the XIAO

void test_gate_starts_closed_and_settles_above_noise() {
  const auto s = run({}, BOARD_NOISE, 4.0);
  TEST_ASSERT_EQUAL_UINT32_MESSAGE(0, s.back().attacks, "noise gave attacks");
  TEST_ASSERT_EQUAL_FLOAT_MESSAGE(0.0f, maxOf(s, 0.0, 4.0, &Step::level), "noise gave a level");

  const float noisePeak = maxOf(s, 2.0, 4.0, &Step::db);
  const float gate      = at(s, 4.0).gate;
  char msg[96];
  snprintf(msg, sizeof(msg), "gate %.1f dB, noise peak %.1f dB", gate, noisePeak);
  TEST_ASSERT_TRUE_MESSAGE(gate > noisePeak + 2.0f && gate < noisePeak + 8.0f, msg);
}

void test_gate_follows_louder_noise() {
  const auto s = run({}, {{0.0, 12.0f, 2.0f}, {3.0, 24.0f, 4.0f}}, 9.0);   // +6 dB at 3 s
  TEST_ASSERT_EQUAL_UINT32_MESSAGE(0, attacksBetween(s, 6.0, 9.0), "attacks 3 s after the noise rose");
  TEST_ASSERT_EQUAL_FLOAT_MESSAGE(0.0f, maxOf(s, 6.0, 9.0, &Step::level), "level 3 s after the noise rose");
}

void test_gate_follows_quieter_noise_quickly() {
  const auto s = run({}, {{0.0, 24.0f, 4.0f}, {3.0, 6.0f, 1.0f}}, 5.0);    // -12 dB at 3 s
  char msg[96];
  snprintf(msg, sizeof(msg), "gate %.1f dB at 3 s, %.1f dB at 5 s", at(s, 3.0).gate, at(s, 5.0).gate);
  TEST_ASSERT_TRUE_MESSAGE(at(s, 5.0).gate < at(s, 3.0).gate - 9.0f, msg);
}

void test_soft_melody_keeps_every_attack_and_the_gate() {
  std::vector<Pluck> melody;
  const float notes[] = {52, 55, 57, 59, 62, 64, 67};
  for (int i = 0; i < 14; i++) melody.push_back({2.0 + 0.7 * i, notes[i % 7], 70.0f});   // ~13 dB above noise
  const auto s = run(melody, BOARD_NOISE, 13.0);

  char msg[96];
  snprintf(msg, sizeof(msg), "expected 14 attacks, got %u", (unsigned)s.back().attacks);
  TEST_ASSERT_EQUAL_UINT32_MESSAGE(14, s.back().attacks, msg);
  snprintf(msg, sizeof(msg), "gate %.1f dB before, %.1f dB after the melody", at(s, 2.0).gate, at(s, 11.8).gate);
  TEST_ASSERT_TRUE_MESSAGE(at(s, 11.8).gate < at(s, 2.0).gate + 2.0f, msg);
}

void test_long_ringing_note_does_not_raise_the_gate() {
  const auto s = run({{2.0, 40, 500.0f}}, BOARD_NOISE, 10.0);   // low E left to ring
  char msg[96];
  snprintf(msg, sizeof(msg), "gate %.1f dB before, max %.1f dB while ringing",
           at(s, 2.0).gate, maxOf(s, 2.0, 10.0, &Step::gate));
  TEST_ASSERT_TRUE_MESSAGE(maxOf(s, 2.0, 10.0, &Step::gate) < at(s, 2.0).gate + 2.0f, msg);
}

void test_ringing_chord_does_not_raise_the_gate() {
  const auto s = run({{2.0, 40, 350.0f, 0}, {2.0, 47, 300.0f, 1}}, BOARD_NOISE, 9.0);   // E5 power chord
  char msg[96];
  snprintf(msg, sizeof(msg), "gate %.1f dB before, max %.1f dB while ringing",
           at(s, 2.0).gate, maxOf(s, 2.0, 9.0, &Step::gate));
  TEST_ASSERT_TRUE_MESSAGE(maxOf(s, 2.0, 9.0, &Step::gate) < at(s, 2.0).gate + 3.0f, msg);
}

void test_manual_gate_is_used_when_auto_is_off() {
  const auto s = run({}, BOARD_NOISE, 1.0, false);
  TEST_ASSERT_EQUAL_FLOAT(AnalyzerParams().gateDb, s.back().gate);
}

// ---- 2 kHz low-pass in the level path ------------------------------------

// One pluck (or none) plus uniform noise, as samples.
static std::vector<float> synth(float midi, float peak, float noiseAmp, double seconds) {
  PluckSynth s;
  s.configure(FS);
  if (peak > 0.0f) s.pluck(hz(midi), peak);
  std::vector<float> x((size_t)(seconds * FS));
  s.render(x.data(), x.size());
  uint32_t rng = 9;
  for (float& v : x) {
    rng = rng * 1664525u + 1013904223u;
    v += noiseAmp * ((int32_t)rng / 2147483648.0f);
  }
  return x;
}

// Envelope dB per 4 ms hop: through AudioAnalyzer, or straight from an
// unfiltered EnvelopeDetector (the level path before the low-pass).
static std::vector<float> levelDb(const std::vector<float>& x, bool filtered) {
  std::vector<float> out;
  AudioAnalyzer    an;
  AnalyzerParams   p;
  EnvelopeDetector env;
  an.configure(FS, FULL);
  env.configure(FS, 2.0f, p.releaseMs);
  for (size_t i = 0; i + AttackDetector::HOP <= x.size(); i += AttackDetector::HOP) {
    if (filtered) {
      an.process(&x[i], AttackDetector::HOP, p);
      out.push_back(an.output().db);
    } else {
      env.process(&x[i], AttackDetector::HOP);
      out.push_back(EnvelopeDetector::toDb(env.envelope(), FULL));
    }
  }
  return out;
}

static float meanFrom(const std::vector<float>& v, size_t from) {
  double sum = 0.0;
  for (size_t i = from; i < v.size(); i++) sum += v[i];
  return (float)(sum / (v.size() - from));
}

static float maxOf(const std::vector<float>& v) {
  float m = -1e9f;
  for (float x : v) m = std::fmax(m, x);
  return m;
}

void test_low_pass_removes_adc_hiss() {
  const auto x   = synth(0, 0.0f, 12.0f, 3.0);   // white noise, as from the ADC
  const float raw = meanFrom(levelDb(x, false), 250);
  const float lp  = meanFrom(levelDb(x, true), 250);
  char msg[96];
  snprintf(msg, sizeof(msg), "noise %.1f dB unfiltered, %.1f dB filtered", raw, lp);
  TEST_ASSERT_TRUE_MESSAGE(lp < raw - 4.0f, msg);
}

// The low-pass trims a little off high notes (their upper harmonics) but
// removes more noise, so every note stands further above the noise.
void test_low_pass_improves_signal_to_noise_for_every_note() {
  const auto  n        = synth(0, 0.0f, 12.0f, 3.0);
  const float noiseRaw = meanFrom(levelDb(n, false), 250);
  const float noiseLp  = meanFrom(levelDb(n, true), 250);
  const float notes[]  = {40, 52, 64, 76, 88};   // E2 .. E6 (24th fret, highest note)
  for (float m : notes) {
    const auto  x   = synth(m, 400.0f, 0.0f, 0.5);
    const float raw = maxOf(levelDb(x, false));
    const float lp  = maxOf(levelDb(x, true));
    char msg[128];
    snprintf(msg, sizeof(msg), "MIDI %.0f: peak %.1f -> %.1f dB, above noise %.1f -> %.1f dB",
             m, raw, lp, raw - noiseRaw, lp - noiseLp);
    TEST_ASSERT_TRUE_MESSAGE(lp - noiseLp > raw - noiseRaw, msg);
    TEST_ASSERT_TRUE_MESSAGE(lp > raw - (m <= 76 ? 2.0f : 4.0f), msg);   // up to the 12th fret: < 2 dB
  }
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_gate_starts_closed_and_settles_above_noise);
  RUN_TEST(test_gate_follows_louder_noise);
  RUN_TEST(test_gate_follows_quieter_noise_quickly);
  RUN_TEST(test_soft_melody_keeps_every_attack_and_the_gate);
  RUN_TEST(test_long_ringing_note_does_not_raise_the_gate);
  RUN_TEST(test_ringing_chord_does_not_raise_the_gate);
  RUN_TEST(test_manual_gate_is_used_when_auto_is_off);
  RUN_TEST(test_low_pass_removes_adc_hiss);
  RUN_TEST(test_low_pass_improves_signal_to_noise_for_every_note);
  return UNITY_END();
}

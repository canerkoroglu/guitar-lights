/*
 * Host unit tests for the low / mid / high bands (BandAnalyzer), through the
 * same AudioAnalyzer the firmware runs, with the XIAO's rate and noise.
 *
 *   pio test -e native
 */
#include <unity.h>
#include <cmath>
#include <cstdio>
#include <functional>
#include "AudioAnalyzer.h"
#include "PluckSynth.h"

static constexpr float  FS    = 16129.0f;
static constexpr float  FULL  = 1900.0f;
static constexpr size_t BLOCK = 256;

struct Bands { float v[3]; };

// Runs 2 s of noise, then `signal` for `seconds`; returns the largest level
// each band reached between t0 and t1 seconds into the signal.
static Bands run(const std::function<float(double)>& signal, double seconds, double t0, double t1) {
  AudioAnalyzer  an;
  AnalyzerParams p;
  p.autoGate = true;
  an.configure(FS, FULL);
  Bands    out = {};
  float    x[BLOCK];
  uint32_t rng = 9;
  for (size_t k = 0; k * BLOCK / FS < 2.0 + seconds; k++) {
    for (size_t i = 0; i < BLOCK; i++) {
      const double t = (k * BLOCK + i) / (double)FS - 2.0;
      rng  = rng * 1664525u + 1013904223u;
      x[i] = 8.0f * ((int32_t)rng / 2147483648.0f) + (t >= 0.0 ? signal(t) : 0.0f);
    }
    an.process(x, BLOCK, p);
    const double t = (k + 1) * BLOCK / FS - 2.0;
    if (t >= t0 && t < t1) {
      for (int b = 0; b < 3; b++) out.v[b] = std::fmax(out.v[b], an.output().band[b]);
    }
  }
  return out;
}

static Bands sine(float hz, float amp) {
  return run([=](double t) { return amp * (float)std::sin(2.0 * M_PI * hz * t); }, 0.6, 0.3, 0.6);
}

static Bands pluck(float midi, float peak, double t0, double t1) {
  PluckSynth s;
  s.configure(FS);
  s.pluck(440.0f * std::pow(2.0f, (midi - 69.0f) / 12.0f), peak);
  return run([&](double) { float y; s.render(&y, 1); return y; }, t1, t0, t1);
}

static void show(const char* what, const Bands& b) {
  char m[96];
  snprintf(m, sizeof(m), "%s: low %.2f mid %.2f high %.2f", what, b.v[0], b.v[1], b.v[2]);
  TEST_MESSAGE(m);
}

void setUp() {}
void tearDown() {}

void test_noise_lights_nothing() {
  const Bands b = run([](double) { return 0.0f; }, 3.0, 0.0, 3.0);
  show("noise", b);
  for (float v : b.v) TEST_ASSERT_LESS_THAN_FLOAT(0.05f, v);
}

void test_each_band_answers_its_own_frequencies() {
  const Bands lo = sine(110.0f, 200.0f), mi = sine(500.0f, 200.0f), hi = sine(2500.0f, 200.0f);
  show("110 Hz", lo); show("500 Hz", mi); show("2500 Hz", hi);
  TEST_ASSERT_GREATER_THAN_FLOAT(0.3f, lo.v[0]);
  TEST_ASSERT_GREATER_THAN_FLOAT(lo.v[1] + 0.2f, lo.v[0]);
  TEST_ASSERT_LESS_THAN_FLOAT(0.1f, lo.v[2]);
  TEST_ASSERT_GREATER_THAN_FLOAT(mi.v[0] + 0.2f, mi.v[1]);
  TEST_ASSERT_GREATER_THAN_FLOAT(mi.v[2] + 0.1f, mi.v[1]);
  TEST_ASSERT_LESS_THAN_FLOAT(0.1f, hi.v[0]);
  TEST_ASSERT_LESS_THAN_FLOAT(0.1f, hi.v[1]);
  TEST_ASSERT_GREATER_THAN_FLOAT(0.3f, hi.v[2]);
}

void test_low_string_against_high_string() {
  const Bands e2 = pluck(40, 600, 0.0, 0.5), e5 = pluck(76, 600, 0.0, 0.5);
  show("E2", e2); show("E5", e5);
  TEST_ASSERT_GREATER_THAN_FLOAT(0.5f, e2.v[0]);
  TEST_ASSERT_GREATER_THAN_FLOAT(e5.v[0] + 0.3f, e2.v[0]);
  TEST_ASSERT_GREATER_THAN_FLOAT(e5.v[0] + 0.2f, e5.v[1]);
}

void test_pick_is_brighter_than_the_ringing_note() {
  const Bands start = pluck(45, 700, 0.0, 0.15), later = pluck(45, 700, 1.5, 1.7);
  show("A2 pick", start); show("A2 ringing", later);
  TEST_ASSERT_GREATER_THAN_FLOAT(0.3f, start.v[2]);
  TEST_ASSERT_LESS_THAN_FLOAT(start.v[2] * 0.6f, later.v[2]);
}

void test_harder_pick_raises_every_band() {
  const Bands soft = pluck(52, 150, 0.0, 0.4), hard = pluck(52, 900, 0.0, 0.4);
  show("E3 soft", soft); show("E3 hard", hard);
  for (int b = 0; b < 3; b++) TEST_ASSERT_GREATER_THAN_FLOAT(soft.v[b], hard.v[b]);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_noise_lights_nothing);
  RUN_TEST(test_each_band_answers_its_own_frequencies);
  RUN_TEST(test_low_string_against_high_string);
  RUN_TEST(test_pick_is_brighter_than_the_ringing_note);
  RUN_TEST(test_harder_pick_raises_every_band);
  return UNITY_END();
}

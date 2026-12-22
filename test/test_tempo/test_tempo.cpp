/*
 * Host unit tests for the tempo estimate and beat clock (TempoTracker), at
 * the firmware's 16 ms frame rate and with uneven human timing.
 *
 *   pio test -e native
 */
#include <unity.h>
#include <cmath>
#include <random>
#include <vector>
#include "TempoTracker.h"

static constexpr uint32_t FRAME = 16;

// Picks every `step` ms from t0 to t1, each off by a random +-jitter (std dev), some left out.
static std::vector<uint32_t> grid(float step, float jitter, float drop, uint32_t t0, uint32_t t1, int seed) {
  std::mt19937 g(seed);
  std::normal_distribution<float>       d(0.0f, jitter);
  std::uniform_real_distribution<float> u(0.0f, 1.0f);
  std::vector<uint32_t> out;
  for (float t = (float)t0; t < t1; t += step) {
    if (u(g) >= drop) out.push_back((uint32_t)std::fmax(0.0f, t + d(g)));
  }
  return out;
}

static void play(TempoTracker& t, const std::vector<uint32_t>& on, uint32_t from, uint32_t to) {
  size_t j = 0;
  while (j < on.size() && on[j] < from) j++;
  for (uint32_t ms = from; ms < to; ms += FRAME) {
    while (j < on.size() && on[j] <= ms) { t.onset(ms); j++; }
    t.update(ms);
  }
}

void setUp() {}
void tearDown() {}

static void expectTempo(float step, float jitter, float drop, float bpm) {
  for (int seed = 1; seed <= 30; seed++) {
    TempoTracker t;
    play(t, grid(step, jitter, drop, 300, 9000, seed), 0, 9000);
    TEST_ASSERT_TRUE_MESSAGE(t.valid(), "no tempo found");
    TEST_ASSERT_FLOAT_WITHIN(bpm * 0.04f, bpm, t.bpm());
  }
}

void test_quarter_notes() {
  expectTempo(500.0f, 20.0f, 0.0f, 120.0f);
  expectTempo(750.0f, 20.0f, 0.0f, 80.0f);
  expectTempo(375.0f, 15.0f, 0.0f, 160.0f);
}
void test_eighth_notes_give_the_beat() { expectTempo(250.0f, 15.0f, 0.0f, 120.0f); }
void test_missing_notes() { expectTempo(500.0f, 15.0f, 0.2f, 120.0f); }

void test_free_playing_gives_no_tempo() {
  int locked = 0;
  for (int seed = 1; seed <= 100; seed++) {
    std::mt19937 g(seed);
    std::gamma_distribution<float> d(3.0f, 350.0f / 3.0f);
    std::vector<uint32_t> on;
    for (float t = 300.0f; t < 12000.0f; t += std::fmax(60.0f, d(g))) on.push_back((uint32_t)t);
    TempoTracker t;
    play(t, on, 0, 12000);
    if (t.beats() > 0) locked++;
  }
  TEST_ASSERT_LESS_OR_EQUAL_INT(5, locked);
}

void test_beat_clock_is_in_time_and_counts() {
  TempoTracker t;
  const auto on = grid(500.0f, 10.0f, 0.0f, 500, 12000, 4);
  play(t, on, 0, 8000);
  const uint32_t before = t.beats();
  play(t, on, 8000, 12000);
  TEST_ASSERT_INT_WITHIN(1, 8, t.beats() - before);
  // 12000 ms is a beat (picks fall on multiples of 500): phase near 0 or 1.
  t.update(12000);
  const float off = std::fmin(t.phase(), 1.0f - t.phase());
  TEST_ASSERT_LESS_THAN_FLOAT(0.10f, off);   // within 50 ms
}

void test_follows_a_tempo_change() {
  TempoTracker t;
  auto on = grid(600.0f, 10.0f, 0.0f, 300, 8000, 5);
  const auto b = grid(400.0f, 10.0f, 0.0f, 8200, 20000, 6);
  on.insert(on.end(), b.begin(), b.end());
  play(t, on, 0, 8000);
  TEST_ASSERT_FLOAT_WITHIN(4.0f, 100.0f, t.bpm());
  play(t, on, 8000, 20000);
  TEST_ASSERT_FLOAT_WITHIN(6.0f, 150.0f, t.bpm());
}

void test_forgets_after_playing_stops() {
  TempoTracker t;
  play(t, grid(500.0f, 10.0f, 0.0f, 300, 6000, 7), 0, 6000);
  TEST_ASSERT_TRUE(t.valid());
  play(t, {}, 6000, 12000);
  TEST_ASSERT_FALSE(t.valid());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, t.bpm());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_quarter_notes);
  RUN_TEST(test_eighth_notes_give_the_beat);
  RUN_TEST(test_missing_notes);
  RUN_TEST(test_free_playing_gives_no_tempo);
  RUN_TEST(test_beat_clock_is_in_time_and_counts);
  RUN_TEST(test_follows_a_tempo_change);
  RUN_TEST(test_forgets_after_playing_stops);
  return UNITY_END();
}

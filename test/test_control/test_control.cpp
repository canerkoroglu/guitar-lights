/*
 * Host unit tests for lib/control: the idle timer and the mode button's
 * preset order.
 *
 *   pio test -e native
 */
#include <unity.h>
#include "IdleTimer.h"
#include "PresetCycle.h"

void setUp() {}
void tearDown() {}

void test_idle_after_timeout_and_back() {
  IdleTimer t;
  TEST_ASSERT_FALSE(t.update(100, true, 1000));
  TEST_ASSERT_FALSE(t.update(1099, false, 1000));
  TEST_ASSERT_TRUE(t.update(1100, false, 1000));
  TEST_ASSERT_TRUE(t.update(5000, false, 1000));
  TEST_ASSERT_FALSE(t.update(5001, true, 1000));    // playing again: back at once
  TEST_ASSERT_FALSE(t.update(6000, false, 1000));
}
void test_counts_from_the_first_call() {
  IdleTimer t;
  TEST_ASSERT_FALSE(t.update(50000, false, 1000));
  TEST_ASSERT_TRUE(t.update(51000, false, 1000));
}
void test_zero_is_never() {
  IdleTimer t;
  t.update(0, true, 0);
  TEST_ASSERT_FALSE(t.update(4000000000u, false, 0));
  TEST_ASSERT_TRUE(t.update(4000000000u, false, 1000));
  TEST_ASSERT_FALSE(t.update(4000000001u, false, 0));   // switched off while idle
}
void test_survives_millis_wrap() {
  IdleTimer t;
  t.update(0xFFFFFF00u, true, 1000);
  TEST_ASSERT_FALSE(t.update(0x00000010u, false, 1000));
  TEST_ASSERT_TRUE(t.update(0x00000400u, false, 1000));
}
void test_restart_starts_over() {
  IdleTimer t;
  t.update(0, true, 1000);
  TEST_ASSERT_TRUE(t.update(1000, false, 1000));
  t.restart();
  TEST_ASSERT_FALSE(t.update(1001, false, 1000));
  TEST_ASSERT_TRUE(t.update(2001, false, 1000));
}
void test_preset_order() {
  const int ids[] = {2, 7, 100};
  TEST_ASSERT_EQUAL_INT(7, nextPreset(ids, 3, 2));
  TEST_ASSERT_EQUAL_INT(100, nextPreset(ids, 3, 7));
  TEST_ASSERT_EQUAL_INT(2, nextPreset(ids, 3, 100));
  TEST_ASSERT_EQUAL_INT(2, nextPreset(ids, 3, 5));    // current is not a favorite
  TEST_ASSERT_EQUAL_INT(2, nextPreset(ids, 3, -1));   // nothing applied yet
  TEST_ASSERT_EQUAL_INT(2, nextPreset(ids, 1, 2));
  TEST_ASSERT_EQUAL_INT(-1, nextPreset(ids, 0, 2));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_idle_after_timeout_and_back);
  RUN_TEST(test_counts_from_the_first_call);
  RUN_TEST(test_zero_is_never);
  RUN_TEST(test_survives_millis_wrap);
  RUN_TEST(test_restart_starts_over);
  RUN_TEST(test_preset_order);
  return UNITY_END();
}

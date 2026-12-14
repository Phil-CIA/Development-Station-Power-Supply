#include <unity.h>

#include "regulator_heartbeat.h"

using regulator_heartbeat::Action;
using regulator_heartbeat::State;
using regulator_heartbeat::nextAction;
using regulator_heartbeat::recordWrite;

void setUp() {}
void tearDown() {}

void test_heartbeat_requires_successful_communication_and_is_brief() {
  State state;
  TEST_ASSERT_EQUAL(Action::None, nextAction(state, false, 100, 80, 250));
  TEST_ASSERT_EQUAL(Action::SetHigh, nextAction(state, true, 100, 80, 250));
  recordWrite(state, Action::SetHigh, true, 100);
  TEST_ASSERT_EQUAL(Action::None, nextAction(state, true, 179, 80, 250));
  TEST_ASSERT_EQUAL(Action::SetLow, nextAction(state, false, 180, 80, 250));
  recordWrite(state, Action::SetLow, true, 180);
  TEST_ASSERT_EQUAL(Action::None, nextAction(state, false, 180, 80, 250));
}

void test_failed_writes_retry_low_until_led_state_is_confirmed() {
  State state;
  recordWrite(state, Action::SetHigh, false, 100);
  TEST_ASSERT_EQUAL(Action::SetLow, nextAction(state, false, 100, 80, 250));
  recordWrite(state, Action::SetLow, false, 100);
  TEST_ASSERT_EQUAL(Action::None, nextAction(state, false, 349, 80, 250));
  TEST_ASSERT_EQUAL(Action::SetLow, nextAction(state, false, 350, 80, 250));
  recordWrite(state, Action::SetLow, true, 350);
  TEST_ASSERT_EQUAL(Action::None, nextAction(state, false, 600, 80, 250));
}

void test_pulse_duration_uses_wrap_safe_elapsed_time() {
  State state;
  recordWrite(state, Action::SetHigh, true, 0xFFFFFFF0u);
  TEST_ASSERT_EQUAL(Action::SetLow, nextAction(state, false, 0x00000040u, 80, 250));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_heartbeat_requires_successful_communication_and_is_brief);
  RUN_TEST(test_failed_writes_retry_low_until_led_state_is_confirmed);
  RUN_TEST(test_pulse_duration_uses_wrap_safe_elapsed_time);
  return UNITY_END();
}

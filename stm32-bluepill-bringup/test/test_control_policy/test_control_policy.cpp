#include <unity.h>

#include "control_policy.h"

using control_policy::applyOutputRequest;
using control_policy::activeLowFaultSumActive;
using control_policy::bootOutputEnabled;
using control_policy::srCommitState;

void setUp() {}
void tearDown() {}

void test_active_low_fault_sum_all_input_combinations() {
  TEST_ASSERT_FALSE(activeLowFaultSumActive(0xC0, 0xC0));
  TEST_ASSERT_TRUE(activeLowFaultSumActive(0x80, 0xC0));  // Warning LOW.
  TEST_ASSERT_TRUE(activeLowFaultSumActive(0x40, 0xC0));  // Critical LOW.
  TEST_ASSERT_TRUE(activeLowFaultSumActive(0x00, 0xC0));
}

void test_active_low_fault_sum_ignores_non_fault_inputs() {
  TEST_ASSERT_FALSE(activeLowFaultSumActive(0xFF, 0xC0));
  TEST_ASSERT_TRUE(activeLowFaultSumActive(0xBF, 0xC0));
  TEST_ASSERT_TRUE(activeLowFaultSumActive(0x7F, 0xC0));
  TEST_ASSERT_TRUE(activeLowFaultSumActive(0x3F, 0xC0));
}

// F405 boot policy: saved ON is not restored.
void test_boot_forces_off_ignores_saved_on() {
  TEST_ASSERT_FALSE(bootOutputEnabled(true, true));
  TEST_ASSERT_FALSE(bootOutputEnabled(false, true));
}

// F103 boot policy: saved state restored unchanged.
void test_boot_without_force_restores_saved_state() {
  TEST_ASSERT_TRUE(bootOutputEnabled(true, false));
  TEST_ASSERT_FALSE(bootOutputEnabled(false, false));
}

void test_sr_commit_without_latch_fails_and_keeps_cache() {
  uint16_t cache = 0x1234;
  TEST_ASSERT_FALSE(srCommitState(-1, 0xFFFF, cache));
  TEST_ASSERT_EQUAL_HEX16(0x1234, cache);
}

void test_sr_commit_with_latch_updates_cache() {
  uint16_t cache = 0x0000;
  TEST_ASSERT_TRUE(srCommitState(4, 0xA5A5, cache));
  TEST_ASSERT_EQUAL_HEX16(0xA5A5, cache);
}

void test_output_on_backend_failure_reports_failure_and_keeps_off() {
  bool output = false;
  TEST_ASSERT_FALSE(applyOutputRequest(true, false, output));
  TEST_ASSERT_FALSE(output);
}

void test_output_on_backend_failure_keeps_existing_on() {
  bool output = true;
  TEST_ASSERT_FALSE(applyOutputRequest(true, false, output));
  TEST_ASSERT_TRUE(output);
}

void test_output_off_backend_failure_reports_failure_but_clears_state() {
  bool output = true;
  TEST_ASSERT_FALSE(applyOutputRequest(false, false, output));
  TEST_ASSERT_FALSE(output);
}

void test_output_backend_success_applies_request() {
  bool output = false;
  TEST_ASSERT_TRUE(applyOutputRequest(true, true, output));
  TEST_ASSERT_TRUE(output);
  TEST_ASSERT_TRUE(applyOutputRequest(false, true, output));
  TEST_ASSERT_FALSE(output);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_active_low_fault_sum_all_input_combinations);
  RUN_TEST(test_active_low_fault_sum_ignores_non_fault_inputs);
  RUN_TEST(test_boot_forces_off_ignores_saved_on);
  RUN_TEST(test_boot_without_force_restores_saved_state);
  RUN_TEST(test_sr_commit_without_latch_fails_and_keeps_cache);
  RUN_TEST(test_sr_commit_with_latch_updates_cache);
  RUN_TEST(test_output_on_backend_failure_reports_failure_and_keeps_off);
  RUN_TEST(test_output_on_backend_failure_keeps_existing_on);
  RUN_TEST(test_output_off_backend_failure_reports_failure_but_clears_state);
  RUN_TEST(test_output_backend_success_applies_request);
  return UNITY_END();
}

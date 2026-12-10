#include <unity.h>

#include "control_policy.h"
#include "fault_diagnostic.h"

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

void test_fault_diagnostic_reports_fresh_input_and_last_event() {
  char buf[128];
  fault_diagnostic::format(buf, sizeof(buf), true, 0x80, false, true, true, true);
  TEST_ASSERT_EQUAL_STRING("faultdiag sample=OK P0.6=LOW P0.7=HIGH INT_before=LOW INT_after=HIGH last_evt=TRIP", buf);
  fault_diagnostic::format(buf, sizeof(buf), true, 0xC0, true, true, true, false);
  TEST_ASSERT_EQUAL_STRING("faultdiag sample=OK P0.6=HIGH P0.7=HIGH INT_before=HIGH INT_after=HIGH last_evt=CLEAR", buf);
}

void test_fault_diagnostic_does_not_report_stale_input_after_failure() {
  char buf[128];
  fault_diagnostic::format(buf, sizeof(buf), false, 0xC0, true, false, false, false);
  TEST_ASSERT_EQUAL_STRING("faultdiag sample=ERR P0.6=NA P0.7=NA INT_before=HIGH INT_after=LOW last_evt=NA", buf);
  fault_diagnostic::format(buf, sizeof(buf), false, 0x00, false, false, true, true);
  TEST_ASSERT_EQUAL_STRING("faultdiag sample=ERR P0.6=NA P0.7=NA INT_before=LOW INT_after=LOW last_evt=TRIP", buf);
}

void test_interrupt_diagnostic_reads_only_enable_registers() {
  uint8_t seen[2] = {};
  unsigned count = 0;
  const auto regs = fault_diagnostic::readInterruptRegisters(
      [&](uint8_t reg, uint8_t& value) {
        if (count < 2) seen[count] = reg;
        ++count;
        value = reg == 0x06 ? 0xFF : 0x7F;
        return true;
      });
  TEST_ASSERT_EQUAL_UINT(2, count);
  TEST_ASSERT_EQUAL_HEX8(0x06, seen[0]);
  TEST_ASSERT_EQUAL_HEX8(0x07, seen[1]);
  char buf[96];
  fault_diagnostic::formatInterruptRegisters(buf, sizeof(buf), regs, false);
  TEST_ASSERT_EQUAL_STRING("intdiag INT=LOW int_p0=FF int_p1=7F (0=enabled)", buf);
}

void test_interrupt_diagnostic_reports_independent_read_failure() {
  const auto regs = fault_diagnostic::readInterruptRegisters(
      [](uint8_t reg, uint8_t& value) {
        value = 0xC0;
        return reg == 0x07;
      });
  char buf[96];
  fault_diagnostic::formatInterruptRegisters(buf, sizeof(buf), regs, true);
  TEST_ASSERT_EQUAL_STRING("intdiag INT=HIGH int_p0=ERR int_p1=C0 (0=enabled)", buf);
  const auto p1_failure = fault_diagnostic::readInterruptRegisters(
      [](uint8_t reg, uint8_t& value) {
        value = 0xFF;
        return reg == 0x06;
      });
  fault_diagnostic::formatInterruptRegisters(buf, sizeof(buf), p1_failure, false);
  TEST_ASSERT_EQUAL_STRING("intdiag INT=LOW int_p0=FF int_p1=ERR (0=enabled)", buf);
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
  RUN_TEST(test_fault_diagnostic_reports_fresh_input_and_last_event);
  RUN_TEST(test_fault_diagnostic_does_not_report_stale_input_after_failure);
  RUN_TEST(test_interrupt_diagnostic_reads_only_enable_registers);
  RUN_TEST(test_interrupt_diagnostic_reports_independent_read_failure);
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

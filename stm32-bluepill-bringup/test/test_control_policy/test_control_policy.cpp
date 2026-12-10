#include <unity.h>

#include "control_policy.h"
#include "fault_diagnostic.h"

using control_policy::activeLowFaultSumActive;
using control_policy::channelBitsMatch;
using control_policy::channelOnAllowed;
using control_policy::channelStateAfterWrite;
using control_policy::channelStateName;
using control_policy::ChannelState;
using control_policy::OutputCommand;
using control_policy::OutputCommandKind;
using control_policy::parseOutputCommand;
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

void test_parse_per_channel_output_commands() {
  OutputCommand c = parseOutputCommand("OUTPUT CH1 ON");
  TEST_ASSERT_EQUAL(OutputCommandKind::SetChannel, c.kind);
  TEST_ASSERT_EQUAL_UINT8(0, c.channel);
  TEST_ASSERT_TRUE(c.on);
  c = parseOutputCommand("OUTPUT CH2 OFF");
  TEST_ASSERT_EQUAL(OutputCommandKind::SetChannel, c.kind);
  TEST_ASSERT_EQUAL_UINT8(1, c.channel);
  TEST_ASSERT_FALSE(c.on);
}

void test_parse_stop_all_get_and_legacy_commands() {
  TEST_ASSERT_EQUAL(OutputCommandKind::StopAll, parseOutputCommand("STOP ALL").kind);
  TEST_ASSERT_EQUAL(OutputCommandKind::StopAll, parseOutputCommand("OUTPUT OFF").kind);
  TEST_ASSERT_EQUAL(OutputCommandKind::RejectedLegacyOn, parseOutputCommand("OUTPUT ON").kind);
  TEST_ASSERT_EQUAL(OutputCommandKind::Get, parseOutputCommand("GET OUTPUT").kind);
}

void test_parse_rejects_malformed_output_commands() {
  const char* bad[] = {"OUTPUT CH3 ON", "OUTPUT CH1", "OUTPUT CH1 ON EXTRA", "OUTPUT CH1ON",
                       "OUTPUT CH0 OFF", "STOP", "GET STATE", ""};
  for (const char* cmd : bad) {
    TEST_ASSERT_EQUAL_MESSAGE(OutputCommandKind::None, parseOutputCommand(cmd).kind, cmd);
  }
}

void test_failed_channel_write_is_unknown_never_off() {
  TEST_ASSERT_EQUAL(ChannelState::Unknown, channelStateAfterWrite(false, false));
  TEST_ASSERT_EQUAL(ChannelState::Unknown, channelStateAfterWrite(true, false));
  TEST_ASSERT_EQUAL(ChannelState::Off, channelStateAfterWrite(false, true));
  TEST_ASSERT_EQUAL(ChannelState::On, channelStateAfterWrite(true, true));
  TEST_ASSERT_EQUAL_STRING("UNKNOWN", channelStateName(ChannelState::Unknown));
}

void test_channel_readback_requires_high_only_for_on_and_both_clear_for_off() {
  // CH1: high P0.1 (0x02), low P0.2 (0x04); other bits ignored.
  TEST_ASSERT_TRUE(channelBitsMatch(0x02, 0x02, 0x04, true));
  TEST_ASSERT_TRUE(channelBitsMatch(0xFB, 0x02, 0x04, true));
  TEST_ASSERT_FALSE(channelBitsMatch(0x06, 0x02, 0x04, true));  // Low path also on.
  TEST_ASSERT_FALSE(channelBitsMatch(0x00, 0x02, 0x04, true));
  TEST_ASSERT_TRUE(channelBitsMatch(0xF9, 0x02, 0x04, false));
  TEST_ASSERT_FALSE(channelBitsMatch(0x04, 0x02, 0x04, false));
  TEST_ASSERT_FALSE(channelBitsMatch(0x02, 0x02, 0x04, false));
}

void test_channel_on_needs_readable_clear_fault_sample() {
  TEST_ASSERT_TRUE(channelOnAllowed(true, false));
  TEST_ASSERT_FALSE(channelOnAllowed(true, true));
  TEST_ASSERT_FALSE(channelOnAllowed(false, false));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_active_low_fault_sum_all_input_combinations);
  RUN_TEST(test_active_low_fault_sum_ignores_non_fault_inputs);
  RUN_TEST(test_fault_diagnostic_reports_fresh_input_and_last_event);
  RUN_TEST(test_fault_diagnostic_does_not_report_stale_input_after_failure);
  RUN_TEST(test_interrupt_diagnostic_reads_only_enable_registers);
  RUN_TEST(test_interrupt_diagnostic_reports_independent_read_failure);
  RUN_TEST(test_sr_commit_without_latch_fails_and_keeps_cache);
  RUN_TEST(test_sr_commit_with_latch_updates_cache);
  RUN_TEST(test_parse_per_channel_output_commands);
  RUN_TEST(test_parse_stop_all_get_and_legacy_commands);
  RUN_TEST(test_parse_rejects_malformed_output_commands);
  RUN_TEST(test_failed_channel_write_is_unknown_never_off);
  RUN_TEST(test_channel_readback_requires_high_only_for_on_and_both_clear_for_off);
  RUN_TEST(test_channel_on_needs_readable_clear_fault_sample);
  return UNITY_END();
}

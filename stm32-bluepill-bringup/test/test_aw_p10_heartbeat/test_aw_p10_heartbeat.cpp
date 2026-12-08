#include <string.h>
#include <unity.h>

#include "aw_p10_heartbeat.h"

// Fake AW9523 P1.0 backend: models the P1 output/config registers and fails on request.
struct FakeAwP10 {
  uint8_t cfg = 0xFF;
  uint8_t out = 0x00;
  uint8_t saved_cfg = 0;
  uint8_t saved_out = 0;

  bool fail_mode = false;
  int fail_write_at = -1;  // 0-based index of the write call that fails
  bool fail_restore = false;

  int writes = 0;
  int restores = 0;
  bool logged_complete = false;
  bool logged_restore_fail = false;
  bool logged_write_fail = false;
  bool logged_mode_fail = false;

  bool enterOutputMode() {
    if (fail_mode) return false;
    saved_cfg = cfg;
    saved_out = out;
    cfg = static_cast<uint8_t>(cfg & ~0x01);
    return true;
  }
  bool write(bool high) {
    const int idx = writes++;
    if (idx == fail_write_at) return false;
    out = static_cast<uint8_t>(high ? (out | 0x01) : (out & ~0x01));
    return true;
  }
  bool restore() {
    restores++;
    if (fail_restore) return false;
    out = saved_out;
    cfg = saved_cfg;
    return true;
  }
  void wait(uint16_t) {}
  void log(const char* msg) {
    if (strstr(msg, "heartbeat complete")) logged_complete = true;
    if (strstr(msg, "FAIL P1.0 restore")) logged_restore_fail = true;
    if (strstr(msg, "FAIL write")) logged_write_fail = true;
    if (strstr(msg, "FAIL set P1.0 output mode")) logged_mode_fail = true;
  }
};

void setUp() {}
void tearDown() {}

void test_success_restores_registers_and_reports_complete() {
  FakeAwP10 hw;
  hw.out = 0x40;
  TEST_ASSERT_TRUE(aw_p10::runHeartbeat(hw, 3, 1, 1));
  TEST_ASSERT_EQUAL_INT(6, hw.writes);
  TEST_ASSERT_EQUAL_HEX8(0xFF, hw.cfg);
  TEST_ASSERT_EQUAL_HEX8(0x40, hw.out);
  TEST_ASSERT_TRUE(hw.logged_complete);
}

void test_mode_setup_failure_fails_without_writes_or_complete() {
  FakeAwP10 hw;
  hw.fail_mode = true;
  TEST_ASSERT_FALSE(aw_p10::runHeartbeat(hw, 3, 1, 1));
  TEST_ASSERT_EQUAL_INT(0, hw.writes);
  TEST_ASSERT_EQUAL_INT(0, hw.restores);
  TEST_ASSERT_TRUE(hw.logged_mode_fail);
  TEST_ASSERT_FALSE(hw.logged_complete);
}

void test_write_failure_still_restores_but_fails_without_complete() {
  FakeAwP10 hw;
  hw.out = 0x40;
  hw.fail_write_at = 3;  // OFF write of the second blink
  TEST_ASSERT_FALSE(aw_p10::runHeartbeat(hw, 3, 1, 1));
  TEST_ASSERT_EQUAL_INT(4, hw.writes);
  TEST_ASSERT_EQUAL_INT(1, hw.restores);
  TEST_ASSERT_EQUAL_HEX8(0x40, hw.out);
  TEST_ASSERT_EQUAL_HEX8(0xFF, hw.cfg);
  TEST_ASSERT_TRUE(hw.logged_write_fail);
  TEST_ASSERT_FALSE(hw.logged_complete);
}

void test_restore_failure_is_reported_and_fails() {
  FakeAwP10 hw;
  hw.fail_restore = true;
  TEST_ASSERT_FALSE(aw_p10::runHeartbeat(hw, 2, 1, 1));
  TEST_ASSERT_EQUAL_INT(1, hw.restores);
  TEST_ASSERT_TRUE(hw.logged_restore_fail);
  TEST_ASSERT_FALSE(hw.logged_complete);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_success_restores_registers_and_reports_complete);
  RUN_TEST(test_mode_setup_failure_fails_without_writes_or_complete);
  RUN_TEST(test_write_failure_still_restores_but_fails_without_complete);
  RUN_TEST(test_restore_failure_is_reported_and_fails);
  return UNITY_END();
}

#include <string.h>
#include <unity.h>

#include "f405_loader_output.h"

struct FakeOutput {
  uint8_t regs[256];
  int calls;
  int fail_at;
  bool mismatch;

  FakeOutput() : calls(0), fail_at(-1), mismatch(false) { memset(regs, 0xFF, sizeof(regs)); }
  bool readReg(uint8_t reg, uint8_t& value) {
    if (calls++ == fail_at) return false;
    value = regs[reg];
    if (mismatch && calls > 6 && reg == 0x02) value |= 2;
    return true;
  }
  bool writeReg(uint8_t reg, uint8_t value) {
    if (calls++ == fail_at) return false;
    regs[reg] = value;
    return true;
  }
};

void setUp() {}
void tearDown() {}

void test_clears_only_channel_bits_and_verifies_mode() {
  FakeOutput output;
  output.regs[0x12] = 0x81;
  TEST_ASSERT_TRUE(f405_update::forceOutputsOff(output));
  TEST_ASSERT_EQUAL_HEX8(0xE1, output.regs[0x02]);
  TEST_ASSERT_EQUAL_HEX8(0x9F, output.regs[0x12]);
  TEST_ASSERT_EQUAL_HEX8(0xE1, output.regs[0x04]);
}

void test_each_failed_io_or_wrong_readback_is_unsafe() {
  for (int failure = 0; failure < 9; ++failure) {
    FakeOutput output;
    output.fail_at = failure;
    TEST_ASSERT_FALSE(f405_update::forceOutputsOff(output));
  }
  FakeOutput output;
  output.mismatch = true;
  TEST_ASSERT_FALSE(f405_update::forceOutputsOff(output));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_clears_only_channel_bits_and_verifies_mode);
  RUN_TEST(test_each_failed_io_or_wrong_readback_is_unsafe);
  return UNITY_END();
}

#include <unity.h>

#include "runtime_budget.h"

using runtime_budget::kStackPaint;
using runtime_budget::stackPeakBytes;

void setUp() {}
void tearDown() {}

void test_stack_counts_live_startup_frames_and_deepest_written_word() {
  uint32_t stack[] = {kStackPaint, kStackPaint, kStackPaint, kStackPaint, 0, 0};
  TEST_ASSERT_EQUAL_UINT(8, stackPeakBytes(stack, 4, sizeof(stack)));

  // A deeper frame can skip a word; count from its deepest changed word.
  stack[1] = 42;
  stack[3] = 17;
  TEST_ASSERT_EQUAL_UINT(20, stackPeakBytes(stack, 4, sizeof(stack)));

  stack[0] = 1;
  TEST_ASSERT_EQUAL_UINT(sizeof(stack), stackPeakBytes(stack, 4, sizeof(stack)));
}

void test_loop_max_and_average_include_zero_and_wrapped_samples() {
  runtime_budget::LoopTiming timing;
  timing.record(10, 10);
  timing.record(UINT32_MAX - 9, 20);
  timing.record(50, 59);
  TEST_ASSERT_EQUAL_UINT32(30, timing.max_us);
  TEST_ASSERT_EQUAL_UINT32(13, timing.averageUs());
}

void test_loop_average_handles_a_total_beyond_32_bits() {
  runtime_budget::LoopTiming timing;
  timing.record(0, 3000000000u);
  timing.record(0, 2000000000u);
  TEST_ASSERT_EQUAL_UINT32(3000000000u, timing.max_us);
  TEST_ASSERT_EQUAL_UINT32(2500000000u, timing.averageUs());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_stack_counts_live_startup_frames_and_deepest_written_word);
  RUN_TEST(test_loop_max_and_average_include_zero_and_wrapped_samples);
  RUN_TEST(test_loop_average_handles_a_total_beyond_32_bits);
  return UNITY_END();
}

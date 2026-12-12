#include <string.h>
#include <unity.h>

#include "link_line.h"

using link_line::Assembler;
using link_line::Result;

void setUp() {}
void tearDown() {}

template <size_t N>
static Result feedAll(Assembler<N>& a, const char* s) {
  Result last = Result::None;
  for (; *s; ++s) {
    const Result r = a.feed(*s);
    if (r != Result::None) last = r;
  }
  return last;
}

void test_crlf_and_lf_lines() {
  Assembler<16> a;
  TEST_ASSERT_TRUE(feedAll(a, "CMD:PING\r\n") == Result::Line);
  TEST_ASSERT_EQUAL_STRING("CMD:PING", a.line());
  TEST_ASSERT_TRUE(feedAll(a, "CMD:ECHO hi\n") == Result::Line);
  TEST_ASSERT_EQUAL_STRING("CMD:ECHO hi", a.line());
}

void test_empty_lines_are_dropped() {
  Assembler<16> a;
  TEST_ASSERT_TRUE(feedAll(a, "\r\n\n") == Result::None);
}

void test_non_printable_discards_partial_line() {
  Assembler<16> a;
  TEST_ASSERT_TRUE(feedAll(a, "junk\x01ok\n") == Result::Line);
  TEST_ASSERT_EQUAL_STRING("ok", a.line());
}

void test_overflow_reports_once_and_recovers() {
  Assembler<4> a;
  TEST_ASSERT_TRUE(feedAll(a, "abcd") == Result::None);
  TEST_ASSERT_TRUE(a.feed('e') == Result::Overflow);
  // The overflowing byte is discarded with the line; the tail starts fresh.
  TEST_ASSERT_TRUE(feedAll(a, "fg\n") == Result::Line);
  TEST_ASSERT_EQUAL_STRING("fg", a.line());
  TEST_ASSERT_TRUE(feedAll(a, "abcd\n") == Result::Line);
  TEST_ASSERT_EQUAL_STRING("abcd", a.line());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_crlf_and_lf_lines);
  RUN_TEST(test_empty_lines_are_dropped);
  RUN_TEST(test_non_printable_discards_partial_line);
  RUN_TEST(test_overflow_reports_once_and_recovers);
  return UNITY_END();
}

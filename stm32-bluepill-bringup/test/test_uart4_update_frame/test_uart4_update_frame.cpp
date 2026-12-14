#include <string.h>
#include <stdio.h>
#include <unity.h>

#include "uart4_update_frame.h"

using uart4_update::Frame;
using uart4_update::ParseResult;

void setUp() {}
void tearDown() {}

static ParseResult parseLine(const char* line, Frame& frame) {
  return uart4_update::parse(line, strlen(line), frame);
}

void test_known_crc_and_valid_frames() {
  const char* check = "123456789";
  TEST_ASSERT_EQUAL_HEX32(0xCBF43926u,
      uart4_update::crc32(reinterpret_cast<const uint8_t*>(check), strlen(check)));
  Frame frame = {};
  TEST_ASSERT_TRUE(parseLine("UPD1:00000001:02:0001FEFF:AF9F1260", frame) == ParseResult::Ok);
  TEST_ASSERT_EQUAL_UINT32(1, frame.sequence);
  TEST_ASSERT_EQUAL_UINT8(2, frame.opcode);
  TEST_ASSERT_EQUAL_UINT32(4, frame.payload_size);
  const uint8_t payload[] = {0, 1, 0xFE, 0xFF};
  TEST_ASSERT_EQUAL_UINT8_ARRAY(payload, frame.payload, sizeof(payload));
  TEST_ASSERT_TRUE(parseLine("UPD1:00000000:01::BDAF4CAA", frame) == ParseResult::Ok);
  TEST_ASSERT_EQUAL_UINT32(0, frame.payload_size);
}

void test_rejects_bad_crc_without_changing_output() {
  Frame frame = {};
  frame.sequence = 42;
  frame.payload_size = 7;
  TEST_ASSERT_TRUE(parseLine("UPD1:00000001:02:0001FEFF:AF9F1261", frame) ==
                   ParseResult::Checksum);
  TEST_ASSERT_EQUAL_UINT32(42, frame.sequence);
  TEST_ASSERT_EQUAL_UINT32(7, frame.payload_size);
}

void test_rejects_malformed_and_oversized_lines() {
  Frame frame = {};
  TEST_ASSERT_TRUE(uart4_update::parse(nullptr, 26, frame) == ParseResult::Format);
  TEST_ASSERT_TRUE(parseLine("UPD1:00000000:01::BDAF4CA", frame) == ParseResult::Format);
  TEST_ASSERT_TRUE(parseLine("UPD1:00000000:01:0:00000000", frame) == ParseResult::Format);
  TEST_ASSERT_TRUE(parseLine("UPD1:00000000:0a::00000000", frame) == ParseResult::Format);
  TEST_ASSERT_TRUE(parseLine("UPD1:00000000:01:0G:00000000", frame) == ParseResult::Format);
  TEST_ASSERT_TRUE(parseLine("UPD1:00000000:01::BDAF4CAA\n", frame) == ParseResult::Format);
  char oversized[uart4_update::kMaxLine + 2];
  memset(oversized, '0', sizeof(oversized));
  TEST_ASSERT_TRUE(uart4_update::parse(oversized, sizeof(oversized), frame) == ParseResult::TooLong);
}

void test_maximum_payload_fits_bridge_limit() {
  char line[uart4_update::kMaxLine + 1] = "UPD1:FFFFFFFF:FF:";
  memset(line + 17, 'A', 2 * uart4_update::kMaxPayload);
  const size_t prefix_size = 17 + 2 * uart4_update::kMaxPayload;
  const uint32_t crc = uart4_update::crc32(reinterpret_cast<const uint8_t*>(line), prefix_size);
  snprintf(line + prefix_size, sizeof(line) - prefix_size, ":%08lX",
           static_cast<unsigned long>(crc));
  TEST_ASSERT_EQUAL_UINT32(uart4_update::kMaxLine, strlen(line));
  TEST_ASSERT_LESS_OR_EQUAL_UINT32(120, strlen(line));
  Frame frame = {};
  TEST_ASSERT_TRUE(parseLine(line, frame) == ParseResult::Ok);
  TEST_ASSERT_EQUAL_UINT32(uart4_update::kMaxPayload, frame.payload_size);
  TEST_ASSERT_EQUAL_HEX8(0xAA, frame.payload[31]);
  TEST_ASSERT_EQUAL_HEX32(0xFFFFFFFFu, frame.sequence);
}

void test_encode_matches_known_vector_and_rejects_small_buffer() {
  Frame frame = {};
  frame.sequence = 1;
  frame.opcode = 2;
  frame.payload_size = 4;
  const uint8_t payload[] = {0, 1, 0xFE, 0xFF};
  memcpy(frame.payload, payload, sizeof(payload));
  char line[uart4_update::kMaxLine + 1];
  TEST_ASSERT_FALSE(uart4_update::encode(frame, line, 34));
  TEST_ASSERT_TRUE(uart4_update::encode(frame, line, sizeof(line)));
  TEST_ASSERT_EQUAL_STRING("UPD1:00000001:02:0001FEFF:AF9F1260", line);
  Frame decoded = {};
  TEST_ASSERT_TRUE(parseLine(line, decoded) == ParseResult::Ok);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(payload, decoded.payload, sizeof(payload));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_known_crc_and_valid_frames);
  RUN_TEST(test_rejects_bad_crc_without_changing_output);
  RUN_TEST(test_rejects_malformed_and_oversized_lines);
  RUN_TEST(test_maximum_payload_fits_bridge_limit);
  RUN_TEST(test_encode_matches_known_vector_and_rejects_small_buffer);
  return UNITY_END();
}

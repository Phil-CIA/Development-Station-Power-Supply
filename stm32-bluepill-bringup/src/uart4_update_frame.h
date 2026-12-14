#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace uart4_update {

// ASCII framing fits the existing C3 bridge's 120-character line limit.
static constexpr size_t kMaxPayload = 32;
static constexpr size_t kMaxLine = 26 + 2 * kMaxPayload;

struct Frame {
  uint32_t sequence;
  uint8_t opcode;
  uint8_t payload[kMaxPayload];
  size_t payload_size;
};

enum class ParseResult { Ok, Format, TooLong, Checksum };

inline uint32_t crc32(const uint8_t* data, size_t size) {
  uint32_t crc = 0xFFFFFFFFu;
  for (size_t i = 0; i < size; ++i) {
    crc ^= data[i];
    for (unsigned bit = 0; bit < 8; ++bit) {
      crc = (crc >> 1) ^ ((crc & 1u) ? 0xEDB88320u : 0u);
    }
  }
  return crc ^ 0xFFFFFFFFu;
}

inline int hexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

inline bool readHex(const char* input, size_t digits, uint32_t& value) {
  uint32_t result = 0;
  for (size_t i = 0; i < digits; ++i) {
    const int digit = hexDigit(input[i]);
    if (digit < 0) return false;
    result = (result << 4) | static_cast<uint32_t>(digit);
  }
  value = result;
  return true;
}

inline void writeHex(char* output, uint32_t value, size_t digits) {
  static const char hex[] = "0123456789ABCDEF";
  for (size_t i = 0; i < digits; ++i) {
    output[digits - i - 1] = hex[value & 15u];
    value >>= 4;
  }
}

// Output is NUL-terminated and excludes LF.
inline bool encode(const Frame& frame, char* output, size_t capacity) {
  if (!output || frame.payload_size > kMaxPayload) return false;
  const size_t length = 26 + frame.payload_size * 2;
  if (capacity <= length) return false;
  memcpy(output, "UPD1:", 5);
  writeHex(output + 5, frame.sequence, 8);
  output[13] = ':';
  writeHex(output + 14, frame.opcode, 2);
  output[16] = ':';
  for (size_t i = 0; i < frame.payload_size; ++i) {
    writeHex(output + 17 + 2 * i, frame.payload[i], 2);
  }
  const size_t crc_end = 17 + frame.payload_size * 2;
  const uint32_t crc = crc32(reinterpret_cast<const uint8_t*>(output), crc_end);
  output[crc_end] = ':';
  writeHex(output + crc_end + 1, crc, 8);
  output[length] = '\0';
  return true;
}

// The line excludes its LF; no output is committed on a parse failure.
inline ParseResult parse(const char* line, size_t length, Frame& output) {
  if (length > kMaxLine) return ParseResult::TooLong;
  if (!line || length < 26 || memcmp(line, "UPD1:", 5) != 0 ||
      line[13] != ':' || line[16] != ':' || line[length - 9] != ':') {
    return ParseResult::Format;
  }
  const size_t payload_digits = length - 26;
  if ((payload_digits & 1u) != 0) return ParseResult::Format;

  Frame frame = {};
  uint32_t opcode = 0;
  uint32_t expected_crc = 0;
  if (!readHex(line + 5, 8, frame.sequence) ||
      !readHex(line + 14, 2, opcode) ||
      !readHex(line + length - 8, 8, expected_crc)) {
    return ParseResult::Format;
  }
  frame.opcode = static_cast<uint8_t>(opcode);
  frame.payload_size = payload_digits / 2;
  for (size_t i = 0; i < frame.payload_size; ++i) {
    uint32_t byte = 0;
    if (!readHex(line + 17 + 2 * i, 2, byte)) return ParseResult::Format;
    frame.payload[i] = static_cast<uint8_t>(byte);
  }
  if (crc32(reinterpret_cast<const uint8_t*>(line), length - 9) != expected_crc) {
    return ParseResult::Checksum;
  }
  output = frame;
  return ParseResult::Ok;
}

}  // namespace uart4_update

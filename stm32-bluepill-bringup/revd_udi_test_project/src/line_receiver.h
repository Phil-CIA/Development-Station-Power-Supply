#pragma once

#include <stddef.h>
#include <stdint.h>

class LineReceiver {
 public:
  static constexpr size_t kMaxLength = 120;
  enum class Result { None, Line, Invalid };

  Result consume(uint8_t byte) {
    if (byte == '\n') {
      const Result result = invalid_ ? Result::Invalid
                            : length_ ? Result::Line
                                      : Result::None;
      line_[length_] = '\0';
      length_ = 0;
      invalid_ = false;
      return result;
    }
    if (byte == '\r') return Result::None;
    if (byte < 0x20 || byte > 0x7e || length_ == kMaxLength) {
      invalid_ = true;
    } else if (!invalid_) {
      line_[length_++] = static_cast<char>(byte);
    }
    return Result::None;
  }

  const char* line() const { return line_; }

 private:
  char line_[kMaxLength + 1] = {};
  size_t length_ = 0;
  bool invalid_ = false;
};

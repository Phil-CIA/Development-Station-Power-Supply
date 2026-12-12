#pragma once

// Arduino-free, non-blocking line assembler for the text links (#148).
// Matches pollUdiCommands(): CR ignored, LF ends a line, empty lines dropped,
// a non-printable byte discards the partial line, overflow discards and reports.

#include <stddef.h>

namespace link_line {

enum class Result { None, Line, Overflow };

template <size_t MaxLen>
class Assembler {
 public:
  Result feed(char ch) {
    if (ch == '\r') return Result::None;
    if (ch == '\n') {
      const bool have_line = len_ > 0;
      buf_[len_] = '\0';
      len_ = 0;
      return have_line ? Result::Line : Result::None;
    }
    if (ch < 0x20 || ch > 0x7E) {
      len_ = 0;
      return Result::None;
    }
    if (len_ < MaxLen) {
      buf_[len_++] = ch;
      return Result::None;
    }
    len_ = 0;
    return Result::Overflow;
  }

  // Valid after feed() returns Line, until the next feed().
  const char* line() const { return buf_; }

 private:
  char buf_[MaxLen + 1] = {};
  size_t len_ = 0;
};

}  // namespace link_line

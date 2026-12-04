#include <assert.h>
#include <string.h>

#include "../src/line_receiver.h"

using Result = LineReceiver::Result;

Result feed(LineReceiver& receiver, const char* text) {
  Result result = Result::None;
  while (*text) result = receiver.consume(static_cast<uint8_t>(*text++));
  return result;
}

int main() {
  LineReceiver receiver;
  assert(feed(receiver, "CMD:OUTPUT ON\r\n") == Result::Line);
  assert(strcmp(receiver.line(), "CMD:OUTPUT ON") == 0);
  assert(feed(receiver, "CMD:GET OUTPUT\n") == Result::Line);
  assert(strcmp(receiver.line(), "CMD:GET OUTPUT") == 0);
  assert(feed(receiver, "\r\n") == Result::None);

  for (size_t i = 0; i < LineReceiver::kMaxLength; ++i) {
    assert(receiver.consume('A') == Result::None);
  }
  assert(receiver.consume('\n') == Result::Line);
  assert(strlen(receiver.line()) == LineReceiver::kMaxLength);

  for (size_t i = 0; i < LineReceiver::kMaxLength + 1; ++i) {
    assert(receiver.consume('B') == Result::None);
  }
  assert(feed(receiver, "CMD:OUTPUT ON\n") == Result::Invalid);
  assert(feed(receiver, "next\n") == Result::Line);
  assert(strcmp(receiver.line(), "next") == 0);

  assert(feed(receiver, "CMD:") == Result::None);
  assert(receiver.consume(0) == Result::None);
  assert(feed(receiver, "OUTPUT ON\n") == Result::Invalid);
  assert(feed(receiver, "valid\n") == Result::Line);
  assert(strcmp(receiver.line(), "valid") == 0);
}

#pragma once

namespace f405_clock {

struct Status {
  const char* line;
  bool valid;
};

Status readStatus();

}  // namespace f405_clock

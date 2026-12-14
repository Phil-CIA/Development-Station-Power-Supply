#pragma once

#include <stdint.h>

namespace f405_update {

// Registers refer to the regulator AW9523 at 0x58. Preserve all unrelated bits.
template <typename Backend>
bool forceOutputsOff(Backend& backend) {
  constexpr uint8_t mask = 0x1E;
  uint8_t output, mode, config;
  if (!backend.readReg(0x02, output) || !backend.readReg(0x12, mode) ||
      !backend.readReg(0x04, config)) return false;
  if (!backend.writeReg(0x02, output & ~mask) ||
      !backend.writeReg(0x12, mode | mask) ||
      !backend.writeReg(0x04, config & ~mask)) return false;
  return backend.readReg(0x02, output) && backend.readReg(0x12, mode) &&
         backend.readReg(0x04, config) && (output & mask) == 0 &&
         (mode & mask) == mask && (config & mask) == 0;
}

}  // namespace f405_update

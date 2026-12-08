#pragma once

// AW9523 P1.0 blink sequence, written against a backend so firmware (real I2C)
// and native tests (fake backend) run the same logic.
//
// Backend must provide:
//   bool enterOutputMode();   // saves P1 cfg/output, makes P1.0 an output
//   bool write(bool high);    // drives P1.0 and confirms readback
//   bool restore();           // writes back the saved P1 output and cfg
//   void wait(uint16_t ms);
//   void log(const char* msg);

#include <stdint.h>

namespace aw_p10 {

template <typename Backend>
bool runHeartbeat(Backend& hw, uint8_t blinks, uint16_t on_ms, uint16_t off_ms) {
  if (!hw.enterOutputMode()) {
    hw.log("aw95xx: FAIL set P1.0 output mode; heartbeat not run");
    return false;
  }

  bool blink_ok = true;
  for (uint8_t i = 0; i < blinks; i++) {
    if (!hw.write(true)) {
      hw.log("aw95xx: FAIL write during heartbeat ON");
      blink_ok = false;
      break;
    }
    hw.wait(on_ms);
    if (!hw.write(false)) {
      hw.log("aw95xx: FAIL write during heartbeat OFF");
      blink_ok = false;
      break;
    }
    hw.wait(off_ms);
  }

  // Restore is attempted even after a blink failure.
  const bool restore_ok = hw.restore();
  if (!restore_ok) {
    hw.log("aw95xx: FAIL P1.0 restore; P1 cfg/output state unknown");
  }

  if (blink_ok && restore_ok) {
    hw.log("aw95xx: P1.0 heartbeat complete");
    return true;
  }
  return false;
}

}  // namespace aw_p10

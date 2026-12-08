#pragma once

// AW9523 P1.0 blink sequence, written against a backend so firmware (real I2C)
// and native tests (fake backend) run the same logic.
//
// Backend must provide:
//   bool present();           // AW9523 answers on I2C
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

// Body of firmware runAwP10Heartbeat() (console AWHB).
template <typename Backend>
bool runHeartbeatIfPresent(Backend& hw, uint8_t blinks, uint16_t on_ms, uint16_t off_ms) {
  if (!hw.present()) {
    hw.log("aw95xx: 0x58 not responding");
    return false;
  }
  return runHeartbeat(hw, blinks, on_ms, off_ms);
}

// Body of firmware flashD9Led(): AW9523 P1.0 path when the expander answers,
// otherwise the board fallback. An AW failure is returned, never replaced by
// the fallback or reported as success.
template <typename Backend, typename Fallback>
bool flashD9(Backend& hw, Fallback fallback, uint8_t blinks, uint16_t on_ms, uint16_t off_ms) {
  if (!hw.present()) {
    return fallback(blinks, on_ms, off_ms);
  }
  hw.log("d9: using aw95xx P1.0 backend");
  if (!runHeartbeat(hw, blinks, on_ms, off_ms)) {
    hw.log("d9: FAIL aw95xx P1.0 flash sequence");
    return false;
  }
  return true;
}

}  // namespace aw_p10

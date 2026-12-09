#pragma once

// Board-independent control policies, kept free of Arduino dependencies so the
// native unit tests in test/test_control_policy can exercise them on a host.

#include <stdint.h>

namespace control_policy {

// Open-collector fault inputs assert LOW; unrelated port bits are ignored.
constexpr bool activeLowFaultSumActive(uint8_t port_inputs, uint8_t fault_mask) {
  return (port_inputs & fault_mask) != fault_mask;
}

// Output state applied at boot. Boards that force outputs off at boot (Rev-D
// F405) ignore the saved flag; other boards (F103) restore it unchanged.
constexpr bool bootOutputEnabled(bool saved_enabled, bool boot_forces_off) {
  return boot_forces_off ? false : saved_enabled;
}

// Accepts a shift-register word only when a latch pin exists. Without one the
// cached state is left untouched so it never reflects a write that did not happen.
inline bool srCommitState(int8_t latch_pin, uint16_t value, uint16_t& cached_state) {
  if (latch_pin < 0) {
    return false;
  }
  cached_state = value;
  return true;
}

// Applies an output on/off request after the control backend reported its
// result. Returns true only when the backend succeeded. A failed ON request
// leaves the state unchanged; a failed OFF request still clears it so the
// software never claims ON after an OFF was requested.
inline bool applyOutputRequest(bool requested_on, bool backend_ok, bool& output_enabled) {
  if (backend_ok) {
    output_enabled = requested_on;
    return true;
  }
  if (!requested_on) {
    output_enabled = false;
  }
  return false;
}

}  // namespace control_policy

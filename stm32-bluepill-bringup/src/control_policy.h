#pragma once

// Board-independent control policies, kept free of Arduino dependencies so the
// native unit tests in test/test_control_policy can exercise them on a host.

#include <stdint.h>
#include <string.h>

namespace control_policy {

// Open-collector fault inputs assert LOW; unrelated port bits are ignored.
constexpr bool activeLowFaultSumActive(uint8_t port_inputs, uint8_t fault_mask) {
  return (port_inputs & fault_mask) != fault_mask;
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

// Per-channel output state (#128). Unknown is never reported as Off.
enum class ChannelState : uint8_t { Off, On, Unknown };

inline const char* channelStateName(ChannelState s) {
  return s == ChannelState::On ? "ON" : (s == ChannelState::Off ? "OFF" : "UNKNOWN");
}

// A channel write only confirms the requested state when it succeeded; any
// failure leaves the physical state unconfirmed.
constexpr ChannelState channelStateAfterWrite(bool requested_on, bool write_ok) {
  return write_ok ? (requested_on ? ChannelState::On : ChannelState::Off) : ChannelState::Unknown;
}

// Readback check for a channel's two range-path bits: ON drives the high path
// only; OFF clears both paths.
constexpr bool channelBitsMatch(uint8_t port_out, uint8_t high_mask, uint8_t low_mask, bool on) {
  return on ? ((port_out & high_mask) == high_mask && (port_out & low_mask) == 0)
            : (port_out & static_cast<uint8_t>(high_mask | low_mask)) == 0;
}

// ON needs a fresh fault sample that succeeded and reads clear.
constexpr bool channelOnAllowed(bool fault_sample_ok, bool fault_active) {
  return fault_sample_ok && !fault_active;
}

enum class OutputCommandKind : uint8_t { None, SetChannel, StopAll, Get, RejectedLegacyOn };

struct OutputCommand {
  OutputCommandKind kind;
  uint8_t channel;  // 0 = CH1, 1 = CH2 (SetChannel only)
  bool on;
};

// Parses a trimmed, upper-case command. OUTPUT OFF is a legacy alias for
// STOP ALL; OUTPUT ON is recognised only so it can be rejected.
inline OutputCommand parseOutputCommand(const char* cmd) {
  if (strcmp(cmd, "STOP ALL") == 0 || strcmp(cmd, "OUTPUT OFF") == 0) {
    return {OutputCommandKind::StopAll, 0, false};
  }
  if (strcmp(cmd, "OUTPUT ON") == 0) return {OutputCommandKind::RejectedLegacyOn, 0, false};
  if (strcmp(cmd, "GET OUTPUT") == 0) return {OutputCommandKind::Get, 0, false};
  if (strncmp(cmd, "OUTPUT CH", 9) == 0 && (cmd[9] == '1' || cmd[9] == '2') && cmd[10] == ' ') {
    const uint8_t ch = static_cast<uint8_t>(cmd[9] - '1');
    if (strcmp(cmd + 11, "ON") == 0) return {OutputCommandKind::SetChannel, ch, true};
    if (strcmp(cmd + 11, "OFF") == 0) return {OutputCommandKind::SetChannel, ch, false};
  }
  return {OutputCommandKind::None, 0, false};
}

}  // namespace control_policy

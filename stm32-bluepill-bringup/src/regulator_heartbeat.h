#pragma once

#include <stdint.h>

namespace regulator_heartbeat {

enum class Action : uint8_t { None, SetHigh, SetLow };

struct State {
  bool pulse_on = false;
  bool output_uncertain = false;
  bool off_attempted = false;
  uint32_t pulse_started_ms = 0;
  uint32_t last_off_attempt_ms = 0;
};

inline Action nextAction(const State& state, bool communication_succeeded, uint32_t now_ms,
                         uint32_t pulse_ms, uint32_t retry_ms) {
  if (state.pulse_on) {
    const bool pulse_elapsed =
        static_cast<uint32_t>(now_ms - state.pulse_started_ms) >= pulse_ms;
    const bool retry_ready =
        !state.off_attempted ||
        static_cast<uint32_t>(now_ms - state.last_off_attempt_ms) >= retry_ms;
    return pulse_elapsed && retry_ready ? Action::SetLow : Action::None;
  }
  if (state.output_uncertain) {
    const bool retry_ready =
        !state.off_attempted ||
        static_cast<uint32_t>(now_ms - state.last_off_attempt_ms) >= retry_ms;
    return retry_ready ? Action::SetLow : Action::None;
  }
  return communication_succeeded ? Action::SetHigh : Action::None;
}

inline void recordWrite(State& state, Action action, bool succeeded, uint32_t now_ms) {
  if (action == Action::SetHigh) {
    if (succeeded) {
      state.pulse_on = true;
      state.output_uncertain = false;
      state.off_attempted = false;
      state.pulse_started_ms = now_ms;
    } else {
      state.pulse_on = false;
      state.output_uncertain = true;
      state.off_attempted = false;
    }
    return;
  }

  if (action == Action::SetLow) {
    state.off_attempted = true;
    state.last_off_attempt_ms = now_ms;
    state.pulse_on = false;
    state.output_uncertain = !succeeded;
    if (succeeded) {
      state.off_attempted = false;
    }
  }
}

}  // namespace regulator_heartbeat

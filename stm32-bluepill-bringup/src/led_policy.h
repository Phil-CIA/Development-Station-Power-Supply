#pragma once

#include "control_policy.h"

namespace led_policy {

enum class FaultState : uint8_t { Clear, Active, Unknown };
enum class Color : uint8_t { Blue, Green, Amber, Red };

constexpr bool faultSampleFresh(bool valid, uint32_t sampled_at_ms, uint32_t now_ms,
                                uint32_t max_age_ms) {
  return valid && static_cast<uint32_t>(now_ms - sampled_at_ms) <= max_age_ms;
}

constexpr FaultState faultState(bool valid, bool active, uint32_t sampled_at_ms,
                                uint32_t now_ms, uint32_t max_age_ms) {
  return !faultSampleFresh(valid, sampled_at_ms, now_ms, max_age_ms)
             ? FaultState::Unknown
             : (active ? FaultState::Active : FaultState::Clear);
}

constexpr Color channelColor(control_policy::ChannelState channel, FaultState fault) {
  return fault == FaultState::Active
             ? Color::Red
             : (fault == FaultState::Unknown || channel == control_policy::ChannelState::Unknown
                    ? Color::Amber
                    : (channel == control_policy::ChannelState::On ? Color::Green : Color::Blue));
}

}  // namespace led_policy

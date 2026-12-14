#include <unity.h>

#include "led_policy.h"

using control_policy::ChannelState;
using led_policy::Color;
using led_policy::FaultState;
using led_policy::channelColor;
using led_policy::faultSampleFresh;
using led_policy::faultState;

void setUp() {}
void tearDown() {}

void test_channel_command_states_map_to_green_and_blue() {
  TEST_ASSERT_EQUAL(Color::Green, channelColor(ChannelState::On, FaultState::Clear));
  TEST_ASSERT_EQUAL(Color::Blue, channelColor(ChannelState::Off, FaultState::Clear));
}

void test_unknown_channel_or_fault_state_maps_to_amber() {
  TEST_ASSERT_EQUAL(Color::Amber, channelColor(ChannelState::Unknown, FaultState::Clear));
  TEST_ASSERT_EQUAL(Color::Amber, channelColor(ChannelState::On, FaultState::Unknown));
}

void test_confirmed_fault_takes_precedence() {
  TEST_ASSERT_EQUAL(Color::Red, channelColor(ChannelState::On, FaultState::Active));
  TEST_ASSERT_EQUAL(Color::Red, channelColor(ChannelState::Off, FaultState::Active));
  TEST_ASSERT_EQUAL(Color::Red, channelColor(ChannelState::Unknown, FaultState::Active));
}

void test_fault_sample_expires_and_handles_millis_wraparound() {
  TEST_ASSERT_TRUE(faultSampleFresh(true, 1000, 2500, 1500));
  TEST_ASSERT_FALSE(faultSampleFresh(true, 1000, 2501, 1500));
  TEST_ASSERT_TRUE(faultSampleFresh(true, 0xFFFFFF00u, 0x00000100u, 512));
  TEST_ASSERT_FALSE(faultSampleFresh(false, 1000, 1000, 1500));
}

void test_stale_fault_sample_is_unknown_and_cannot_show_red() {
  TEST_ASSERT_EQUAL(FaultState::Unknown, faultState(true, true, 1000, 2501, 1500));
  TEST_ASSERT_EQUAL(Color::Amber,
                    channelColor(ChannelState::On, faultState(true, true, 1000, 2501, 1500)));
  TEST_ASSERT_EQUAL(FaultState::Active, faultState(true, true, 1000, 2500, 1500));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_channel_command_states_map_to_green_and_blue);
  RUN_TEST(test_unknown_channel_or_fault_state_maps_to_amber);
  RUN_TEST(test_confirmed_fault_takes_precedence);
  RUN_TEST(test_fault_sample_expires_and_handles_millis_wraparound);
  RUN_TEST(test_stale_fault_sample_is_unknown_and_cannot_show_red);
  return UNITY_END();
}

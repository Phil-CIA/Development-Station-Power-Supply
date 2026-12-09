#include <unity.h>

#include "telemetry_encode.h"

using namespace telemetry_encode;

void setUp() {}
void tearDown() {}

// A failed INA3221 read must not publish a nominal-looking value.
void test_unavailable_rail_uses_sentinels() {
  TEST_ASSERT_EQUAL_HEX16(0xFFFF, encodeVoltageMv(false, 5.0f));
  TEST_ASSERT_EQUAL_INT16(-32768, encodeCurrentMa(false, 500.0f));
  TEST_ASSERT_FALSE(voltageAvailable(encodeVoltageMv(false, 5.0f)));
  TEST_ASSERT_FALSE(currentAvailable(encodeCurrentMa(false, 500.0f)));
}

void test_valid_readings_round_and_saturate_below_sentinel() {
  TEST_ASSERT_EQUAL_UINT16(5003, encodeVoltageMv(true, 5.0026f));
  TEST_ASSERT_EQUAL_UINT16(0, encodeVoltageMv(true, -0.004f));
  TEST_ASSERT_EQUAL_UINT16(0xFFFE, encodeVoltageMv(true, 70.0f));
  TEST_ASSERT_EQUAL_INT16(-12, encodeCurrentMa(true, -11.6f));
  TEST_ASSERT_EQUAL_INT16(32767, encodeCurrentMa(true, 32767.0f));
  TEST_ASSERT_EQUAL_INT16(-32767, encodeCurrentMa(true, -32767.0f));
}

void test_out_of_range_or_nan_reading_is_unavailable_not_substituted() {
  TEST_ASSERT_EQUAL_INT16(kCurrentUnavailable, encodeCurrentMa(true, 40000.0f));
  TEST_ASSERT_EQUAL_INT16(kCurrentUnavailable, encodeCurrentMa(true, -40000.0f));
  volatile float zero = 0.0f;
  const float nan_value = zero / zero;
  TEST_ASSERT_EQUAL_INT16(kCurrentUnavailable, encodeCurrentMa(true, nan_value));
  TEST_ASSERT_EQUAL_HEX16(kVoltageUnavailable, encodeVoltageMv(true, nan_value));
  TEST_ASSERT_EQUAL_HEX8(kTempUnavailable, encodeTempC(true, nan_value));
}

// Missing AHT20 used to report 31 C.
void test_missing_temperature_uses_sentinel() {
  TEST_ASSERT_EQUAL_HEX8(0xFF, encodeTempC(false, 31.0f));
  TEST_ASSERT_EQUAL_UINT8(31, encodeTempC(true, 30.6f));
  TEST_ASSERT_EQUAL_UINT8(0, encodeTempC(true, -5.0f));
  TEST_ASSERT_EQUAL_UINT8(125, encodeTempC(true, 200.0f));
}

void test_aht_sample_ages_out() {
  TEST_ASSERT_TRUE(sampleFresh(true, 1000, 1000 + kAhtMaxSampleAgeMs, kAhtMaxSampleAgeMs));
  TEST_ASSERT_FALSE(sampleFresh(true, 1000, 1001 + kAhtMaxSampleAgeMs, kAhtMaxSampleAgeMs));
  TEST_ASSERT_FALSE(sampleFresh(false, 1000, 1000, kAhtMaxSampleAgeMs));
  // millis() wrap
  TEST_ASSERT_TRUE(sampleFresh(true, 0xFFFFFF00u, 0x00000100u, kAhtMaxSampleAgeMs));
}

// The console health summary and telemetry share this policy: an expired sample is
// STALE (not PASS) and a successful read restores PASS.
void test_aht_health_expires_and_recovers() {
  uint32_t sample_ms = 5000;
  TEST_ASSERT_EQUAL_STRING("N/A", ahtHealthLabel(ahtHealth(false, 0, 1000)));
  TEST_ASSERT_TRUE(ahtHealth(true, sample_ms, sample_ms + kAhtMaxSampleAgeMs) == AhtHealth::Fresh);
  TEST_ASSERT_EQUAL_STRING("PASS", ahtHealthLabel(ahtHealth(true, sample_ms, sample_ms + 60000)));
  const uint32_t expired_ms = sample_ms + kAhtMaxSampleAgeMs + 1;
  TEST_ASSERT_TRUE(ahtHealth(true, sample_ms, expired_ms) == AhtHealth::Stale);
  TEST_ASSERT_EQUAL_STRING("STALE", ahtHealthLabel(ahtHealth(true, sample_ms, expired_ms)));
  sample_ms = expired_ms + 10;  // next periodic read succeeds
  TEST_ASSERT_EQUAL_STRING("PASS", ahtHealthLabel(ahtHealth(true, sample_ms, sample_ms + 500)));
}

// Derived status/protection bits must not come from missing readings.
void test_derived_flags_require_real_readings() {
  TEST_ASSERT_FALSE(cvMode(kCurrentUnavailable, 2500));
  TEST_ASSERT_TRUE(cvMode(-100, 2500));
  TEST_ASSERT_FALSE(cvMode(2500, 2500));
  TEST_ASSERT_FALSE(atOrAboveMv(kVoltageUnavailable, 5500));
  TEST_ASSERT_TRUE(atOrAboveMv(5500, 5500));
  TEST_ASSERT_FALSE(atOrAboveC(kTempUnavailable, 75));
  TEST_ASSERT_TRUE(atOrAboveC(75, 75));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_unavailable_rail_uses_sentinels);
  RUN_TEST(test_valid_readings_round_and_saturate_below_sentinel);
  RUN_TEST(test_out_of_range_or_nan_reading_is_unavailable_not_substituted);
  RUN_TEST(test_missing_temperature_uses_sentinel);
  RUN_TEST(test_aht_sample_ages_out);
  RUN_TEST(test_aht_health_expires_and_recovers);
  RUN_TEST(test_derived_flags_require_real_readings);
  return UNITY_END();
}

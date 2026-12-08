#pragma once

// Telemetry field encoding for the 17-byte 'T' frame sent to the CrowPanel.
// Kept free of Arduino dependencies so test/test_telemetry_encode can run on a host.
//
// Unavailable readings are sent as in-band sentinels in the existing fields, so the
// frame length, CRC and cadence are unchanged. The CrowPanel decodes the same values
// (crowpanel-43-bringup/src/telemetry_validity.h); the two definitions must match.

#include <stdint.h>

namespace telemetry_encode {

constexpr uint16_t kVoltageUnavailable = 0xFFFFu;
constexpr int16_t kCurrentUnavailable = static_cast<int16_t>(-32767 - 1);
constexpr uint8_t kTempUnavailable = 0xFFu;

constexpr uint16_t kVoltageMaxValid = 0xFFFEu;
constexpr uint8_t kTempMaxValid = 125u;

// The AHT20 is refreshed every 60 s; one missed refresh is tolerated before the
// cached sample is reported as unavailable.
constexpr uint32_t kAhtMaxSampleAgeMs = 125000u;

inline bool isFiniteValue(float value) {
  return value == value && value <= 3.4e38f && value >= -3.4e38f;
}

// Millivolts from a calibrated bus voltage in volts. Negative values (calibration
// offset near 0 V) read as 0 mV; large values saturate below the sentinel.
inline uint16_t encodeVoltageMv(bool valid, float volts) {
  if (!valid || !isFiniteValue(volts)) return kVoltageUnavailable;
  const float mv = volts * 1000.0f;
  if (mv <= 0.0f) return 0u;
  if (mv >= static_cast<float>(kVoltageMaxValid)) return kVoltageMaxValid;
  return static_cast<uint16_t>(mv + 0.5f);
}

// Milliamps; values outside the representable range are reported unavailable
// rather than substituted.
inline int16_t encodeCurrentMa(bool valid, float milliamps) {
  if (!valid || !isFiniteValue(milliamps)) return kCurrentUnavailable;
  if (milliamps <= -32767.5f || milliamps >= 32767.5f) return kCurrentUnavailable;
  // The cast truncates toward zero, so +/-0.5 gives round-half-away-from-zero.
  return static_cast<int16_t>(milliamps + (milliamps >= 0.0f ? 0.5f : -0.5f));
}

inline uint8_t encodeTempC(bool valid, float celsius) {
  if (!valid || !isFiniteValue(celsius)) return kTempUnavailable;
  const float rounded = celsius + 0.5f;
  if (rounded <= 0.0f) return 0u;
  if (rounded >= static_cast<float>(kTempMaxValid)) return kTempMaxValid;
  return static_cast<uint8_t>(rounded);
}

inline bool sampleFresh(bool valid, uint32_t sample_ms, uint32_t now_ms, uint32_t max_age_ms) {
  return valid && static_cast<uint32_t>(now_ms - sample_ms) <= max_age_ms;
}

// One AHT20 freshness policy for telemetry and the console health summary.
enum class AhtHealth : uint8_t { Unavailable, Stale, Fresh };

inline AhtHealth ahtHealth(bool valid, uint32_t sample_ms, uint32_t now_ms) {
  if (!valid) return AhtHealth::Unavailable;
  return sampleFresh(true, sample_ms, now_ms, kAhtMaxSampleAgeMs) ? AhtHealth::Fresh : AhtHealth::Stale;
}

inline const char* ahtHealthLabel(AhtHealth h) {
  return h == AhtHealth::Fresh ? "PASS" : (h == AhtHealth::Stale ? "STALE" : "N/A");
}

constexpr bool voltageAvailable(uint16_t mv) { return mv != kVoltageUnavailable; }
constexpr bool currentAvailable(int16_t ma) { return ma != kCurrentUnavailable; }
constexpr bool tempAvailable(uint8_t c) { return c != kTempUnavailable; }

// Derived flags are asserted only from real readings; a missing sensor never
// produces CV, OVP, thermal-warning or OTP indications.
constexpr bool cvMode(int16_t ma, uint16_t limit_ma) {
  return currentAvailable(ma) &&
         static_cast<uint16_t>(ma < 0 ? -static_cast<int32_t>(ma) : ma) < limit_ma;
}
constexpr bool atOrAboveMv(uint16_t mv, uint16_t threshold_mv) {
  return voltageAvailable(mv) && mv >= threshold_mv;
}
constexpr bool atOrAboveC(uint8_t c, uint8_t threshold_c) {
  return tempAvailable(c) && c >= threshold_c;
}

}  // namespace telemetry_encode

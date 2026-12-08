#pragma once

// Build-time checks for telemetry_validity.h. A failing check breaks the firmware build,
// following ilim_core_checks.h (no host test framework for the CrowPanel target).

#include "telemetry_validity.h"

namespace telemetry_validity {
namespace checks {

constexpr bool streq(const char* a, const char* b) {
  size_t i = 0;
  for (; a[i] != '\0' && b[i] != '\0'; ++i) {
    if (a[i] != b[i]) return false;
  }
  return a[i] == b[i];
}

constexpr bool temp(bool have_state, uint8_t c, const char* want, size_t len = 24) {
  char b[24] = {};
  formatUnitTemp(b, len, have_state, c);
  return streq(b, want);
}

// Sentinels match the STM32 encoder (telemetry_encode.h).
static_assert(!voltageValid(0xFFFFu) && voltageValid(0xFFFEu) && voltageValid(0u), "voltage sentinel");
static_assert(!currentValid(static_cast<int16_t>(0x8000)) && currentValid(-32767) && currentValid(0),
              "current sentinel");
static_assert(!tempValid(0xFFu) && tempValid(125u) && tempValid(0u), "temperature sentinel");

// A sensor failure is distinct from a missing frame field and never shown as a reading.
static_assert(classifyRail(false, 5000, 100) == RailReading::Absent, "no frame field");
static_assert(classifyRail(true, 5000, 100) == RailReading::Valid, "real reading");
static_assert(classifyRail(true, 0, 0) == RailReading::Valid, "0 V / 0 mA is a real reading");
static_assert(classifyRail(true, kVoltageUnavailable, kCurrentUnavailable) == RailReading::SensorUnavailable,
              "INA3221 read failed");
static_assert(classifyRail(true, 5000, kCurrentUnavailable) == RailReading::SensorUnavailable,
              "current out of range");
static_assert(classifyRail(true, kVoltageUnavailable, 0) == RailReading::SensorUnavailable,
              "voltage unavailable");

// Missing AHT20 shows N/A, not a temperature.
static_assert(temp(false, 31, "UNIT TEMP -- C"), "no frame yet");
static_assert(temp(true, kTempUnavailable, "UNIT TEMP N/A"), "sensor unavailable");
static_assert(temp(true, 31, "UNIT TEMP 31 C"), "two digits");
static_assert(temp(true, 0, "UNIT TEMP 0 C"), "zero");
static_assert(temp(true, 125, "UNIT TEMP 125 C"), "three digits");
static_assert(temp(true, 125, "UNIT TEMP 1", 12), "truncates to the buffer");

// Trend min/max skips unavailable samples.
constexpr Range voltages() {
  Range r = {};
  rangeAddVoltage(r, kVoltageUnavailable);
  rangeAddVoltage(r, 5010);
  rangeAddVoltage(r, kVoltageUnavailable);
  rangeAddVoltage(r, 4990);
  return r;
}
static_assert(voltages().has && voltages().lo == 4990 && voltages().hi == 5010, "voltage range");

constexpr Range currents() {
  Range r = {};
  rangeAddCurrent(r, kCurrentUnavailable);
  rangeAddCurrent(r, -5);
  rangeAddCurrent(r, 120);
  return r;
}
static_assert(currents().has && currents().lo == -5 && currents().hi == 120, "current range");

constexpr bool onlyInvalid() {
  Range r = {};
  rangeAddVoltage(r, kVoltageUnavailable);
  rangeAddCurrent(r, kCurrentUnavailable);
  return !r.has;
}
static_assert(onlyInvalid(), "all-unavailable window has no range");

// Shared OUTPUT state: zero enabled bits prove OFF only with real readings on both rails.
constexpr uint8_t kEn = 0xC0u;
static_assert(outputStateOf(false, 0x00, kEn, 0, 0, 0, 0) == OutputState::Unknown, "no status byte");
static_assert(outputStateOf(true, 0x00, kEn, 0, 0, 0, 0) == OutputState::Off, "real readings, bits clear");
static_assert(outputStateOf(true, 0x80, kEn, 5000, 10, kVoltageUnavailable, 0) == OutputState::On,
              "an enabled bit is real evidence of ON");
static_assert(outputStateOf(true, 0x00, kEn, kVoltageUnavailable, 0, 3300, 0) == OutputState::Unknown,
              "missing CH1 voltage cannot prove OFF");
static_assert(outputStateOf(true, 0x00, kEn, 5000, 0, 3300, kCurrentUnavailable) == OutputState::Unknown,
              "missing CH2 current cannot prove OFF");
static_assert(outputStateOf(true, 0x00, kEn, kVoltageUnavailable, kCurrentUnavailable, kVoltageUnavailable,
                            kCurrentUnavailable) == OutputState::Unknown,
              "both INA reads failed");

// ON needs a proven OFF; OFF is requestable over a live link even when state is unknown.
static_assert(outputTapAction(true, false, OutputState::Off) == OutputTap::OpenOnConfirm, "ON from OFF");
static_assert(outputTapAction(true, false, OutputState::Unknown) == OutputTap::RequestOff,
              "unknown state offers OFF, not ON");
static_assert(outputTapAction(true, false, OutputState::On) == OutputTap::RequestOff, "OFF from ON");
static_assert(outputTapAction(false, false, OutputState::Unknown) == OutputTap::None, "no control without live link");
static_assert(outputTapAction(true, true, OutputState::On) == OutputTap::None, "command already pending");

// The ON dialog opened from OFF becomes invalid when a later frame loses the readings.
static_assert(outputOnStillAllowed(true, false, outputStateOf(true, 0x00, kEn, 5000, 0, 3300, 0)),
              "ON still allowed");
static_assert(!outputOnStillAllowed(true, false, outputStateOf(true, 0x00, kEn, 5000, 0, kVoltageUnavailable, 0)),
              "ON revoked when a reading disappears");
static_assert(!outputOnStillAllowed(false, false, OutputState::Off), "ON revoked when link stops being live");
static_assert(!outputOnStillAllowed(true, false, OutputState::On), "already on");

// Fault row: trips always shown; missing readings never read as NO FAULTS.
constexpr bool fault(uint8_t t1, uint8_t t2, bool warn, uint8_t unobs, FaultSummary want_kind,
                     const char* want_text) {
  char b[96] = {};
  return formatFaultRow(b, sizeof(b), t1, t2, warn, unobs) == want_kind && streq(b, want_text);
}
static_assert(unobservedProtection(5000, 3300, 30) == 0u, "all observed");
static_assert(unobservedProtection(kVoltageUnavailable, 3300, 30) == kUnobservedOvpCh1, "CH1 V missing");
static_assert(unobservedProtection(5000, 3300, kTempUnavailable) == kUnobservedThermal, "temperature missing");
static_assert(fault(0, 0, false, 0, FaultSummary::NoFaults, "NO FAULTS"), "complete and clear");
static_assert(fault(0, 0, false, unobservedProtection(kVoltageUnavailable, kVoltageUnavailable, 30),
                    FaultSummary::NoTripsIncomplete, "NO TRIPS REPORTED - N/A: CH1 OVP CH2 OVP"),
              "missing voltages");
static_assert(fault(0, 0, false, unobservedProtection(5000, 3300, kTempUnavailable),
                    FaultSummary::NoTripsIncomplete, "NO TRIPS REPORTED - N/A: OTP"),
              "missing temperature");
static_assert(fault(kTripOcp, kTripOcp, false, unobservedProtection(kVoltageUnavailable, 3300, kTempUnavailable),
                    FaultSummary::TripsReported, "CH1 OCP   CH2 OCP   N/A: CH1 OVP OTP"),
              "trip plus unavailable sensor");
static_assert(fault(kTripOvp | kTripOtp, 0, true, 0, FaultSummary::TripsReported, "CH1 OVP OTP   THERM WARN"),
              "trips with all observations");

}  // namespace checks
}  // namespace telemetry_validity

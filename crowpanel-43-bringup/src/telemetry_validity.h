#pragma once

// Decoding of unavailable-reading sentinels in the STM32 'T' telemetry frame.
// Must match stm32-bluepill-bringup/src/telemetry_encode.h. Free of Arduino and LVGL;
// telemetry_validity_checks.h verifies it at build time.

#include <stddef.h>
#include <stdint.h>

namespace telemetry_validity {

constexpr uint16_t kVoltageUnavailable = 0xFFFFu;
constexpr int16_t kCurrentUnavailable = static_cast<int16_t>(-32767 - 1);
constexpr uint8_t kTempUnavailable = 0xFFu;

constexpr bool voltageValid(uint16_t mv) { return mv != kVoltageUnavailable; }
constexpr bool currentValid(int16_t ma) { return ma != kCurrentUnavailable; }
constexpr bool tempValid(uint8_t c) { return c != kTempUnavailable; }

enum class RailReading : uint8_t {
  Absent,             // frame carries no field for this rail (no link / legacy frame)
  SensorUnavailable,  // field present but the host reported no valid measurement
  Valid,
};

// Voltage and current come from one INA3221 read; a rail is shown only when both are real.
constexpr RailReading classifyRail(bool rail_in_frame, uint16_t v_mV, int16_t i_mA) {
  return !rail_in_frame ? RailReading::Absent
         : (voltageValid(v_mV) && currentValid(i_mA)) ? RailReading::Valid
                                                       : RailReading::SensorUnavailable;
}

// Top-bar temperature text; have_state is false before any frame was decoded.
constexpr void formatUnitTemp(char* buf, size_t len, bool have_state, uint8_t temp_C) {
  const char* fixed = !have_state ? "UNIT TEMP -- C" : (!tempValid(temp_C) ? "UNIT TEMP N/A" : nullptr);
  size_t n = 0;
  if (len == 0) return;
  if (fixed) {
    for (; fixed[n] != '\0' && n + 1 < len; ++n) buf[n] = fixed[n];
    buf[n] = '\0';
    return;
  }
  const char prefix[] = "UNIT TEMP ";
  for (size_t k = 0; prefix[k] != '\0' && n + 1 < len; ++k) buf[n++] = prefix[k];
  char digits[3] = {};
  size_t d = 0;
  unsigned v = temp_C;
  do {
    digits[d++] = static_cast<char>('0' + v % 10u);
    v /= 10u;
  } while (v != 0u && d < sizeof(digits));
  while (d > 0 && n + 1 < len) buf[n++] = digits[--d];
  const char suffix[] = " C";
  for (size_t k = 0; suffix[k] != '\0' && n + 1 < len; ++k) buf[n++] = suffix[k];
  buf[n] = '\0';
}

// Min/max over trend samples that skips unavailable values, so sentinels never appear as data.
struct Range {
  bool has;
  int32_t lo;
  int32_t hi;
};

constexpr void rangeAdd(Range& r, int32_t value) {
  if (!r.has) {
    r.has = true;
    r.lo = r.hi = value;
    return;
  }
  if (value < r.lo) r.lo = value;
  if (value > r.hi) r.hi = value;
}

constexpr void rangeAddVoltage(Range& r, uint16_t mv) {
  if (voltageValid(mv)) rangeAdd(r, mv);
}

constexpr void rangeAddCurrent(Range& r, int16_t ma) {
  if (currentValid(ma)) rangeAdd(r, ma);
}

// ── Shared OUTPUT control ────────────────────────────────────────────────────
// The host clears both enabled bits whenever a rail voltage is unavailable, so zero
// bits prove OFF only when both rails carry real readings.
enum class OutputState : uint8_t { Unknown, Off, On };

constexpr OutputState outputStateOf(bool have_status, uint8_t status, uint8_t enabled_mask,
                                    uint16_t ch1_mV, int16_t ch1_mA, uint16_t ch2_mV, int16_t ch2_mA) {
  return !have_status                    ? OutputState::Unknown
         : (status & enabled_mask) != 0u ? OutputState::On
         : (classifyRail(true, ch1_mV, ch1_mA) == RailReading::Valid &&
            classifyRail(true, ch2_mV, ch2_mA) == RailReading::Valid)
             ? OutputState::Off
             : OutputState::Unknown;
}

enum class OutputTap : uint8_t { None, RequestOff, OpenOnConfirm };

// OFF stays available over a live link whatever the observed state; ON only from a proven OFF.
constexpr OutputTap outputTapAction(bool link_live, bool busy, OutputState s) {
  return (!link_live || busy) ? OutputTap::None
         : (s == OutputState::Off) ? OutputTap::OpenOnConfirm
                                   : OutputTap::RequestOff;
}

// Re-checked while the ON dialog is open and again when it is confirmed.
constexpr bool outputOnStillAllowed(bool link_live, bool busy, OutputState s) {
  return outputTapAction(link_live, busy, s) == OutputTap::OpenOnConfirm;
}

// ── Fault row ───────────────────────────────────────────────────────────────
constexpr uint8_t kTripOvp = 1u;
constexpr uint8_t kTripOcp = 2u;
constexpr uint8_t kTripOtp = 4u;

// Host OVP/OTP/thermal-warning bits are suppressed when their reading is unavailable,
// so a clear bit is not an observation. OCP comes from the fault-sum path and is not listed.
constexpr uint8_t kUnobservedOvpCh1 = 0x01u;
constexpr uint8_t kUnobservedOvpCh2 = 0x02u;
constexpr uint8_t kUnobservedThermal = 0x04u;

constexpr uint8_t unobservedProtection(uint16_t ch1_mV, uint16_t ch2_mV, uint8_t temp_C) {
  return static_cast<uint8_t>((voltageValid(ch1_mV) ? 0u : kUnobservedOvpCh1) |
                              (voltageValid(ch2_mV) ? 0u : kUnobservedOvpCh2) |
                              (tempValid(temp_C) ? 0u : kUnobservedThermal));
}

enum class FaultSummary : uint8_t { TripsReported, NoTripsIncomplete, NoFaults };

constexpr void appendText(char* buf, size_t len, size_t& n, const char* s) {
  for (size_t k = 0; s[k] != '\0' && n + 1 < len; ++k) buf[n++] = s[k];
  buf[n] = '\0';
}

// Reported trips are always listed; "NO FAULTS" only when every observation is present.
constexpr FaultSummary formatFaultRow(char* buf, size_t len, uint8_t ch1_trips, uint8_t ch2_trips,
                                      bool therm_warn, uint8_t unobserved) {
  if (len == 0) return FaultSummary::NoFaults;
  size_t n = 0;
  buf[0] = '\0';
  const uint8_t trips[2] = {ch1_trips, ch2_trips};
  const char* const ch_names[2] = {"CH1", "CH2"};
  const uint8_t bits[3] = {kTripOvp, kTripOcp, kTripOtp};
  const char* const bit_names[3] = {" OVP", " OCP", " OTP"};
  for (int ch = 0; ch < 2; ++ch) {
    if ((trips[ch] & (kTripOvp | kTripOcp | kTripOtp)) == 0u) continue;
    if (n > 0) appendText(buf, len, n, "   ");
    appendText(buf, len, n, ch_names[ch]);
    for (int k = 0; k < 3; ++k) {
      if (trips[ch] & bits[k]) appendText(buf, len, n, bit_names[k]);
    }
  }
  if (therm_warn) appendText(buf, len, n, n > 0 ? "   THERM WARN" : "THERM WARN");
  const bool reported = n > 0;
  if (unobserved != 0u) {
    appendText(buf, len, n, reported ? "   N/A:" : "NO TRIPS REPORTED - N/A:");
    if (unobserved & kUnobservedOvpCh1) appendText(buf, len, n, " CH1 OVP");
    if (unobserved & kUnobservedOvpCh2) appendText(buf, len, n, " CH2 OVP");
    if (unobserved & kUnobservedThermal) appendText(buf, len, n, " OTP");
  }
  if (reported) return FaultSummary::TripsReported;
  if (unobserved != 0u) return FaultSummary::NoTripsIncomplete;
  appendText(buf, len, n, "NO FAULTS");
  return FaultSummary::NoFaults;
}

}  // namespace telemetry_validity

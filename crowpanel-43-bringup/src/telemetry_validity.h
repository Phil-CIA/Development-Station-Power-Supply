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

}  // namespace telemetry_validity

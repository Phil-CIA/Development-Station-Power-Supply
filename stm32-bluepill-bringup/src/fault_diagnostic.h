#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

namespace fault_diagnostic {

inline void format(char* buf, size_t size, bool valid, uint8_t inputs,
                   bool int_before_high, bool int_after_high,
                   bool event_valid, bool event_active) {
  const char* warning = valid ? ((inputs & 0x40u) ? "HIGH" : "LOW") : "NA";
  const char* critical = valid ? ((inputs & 0x80u) ? "HIGH" : "LOW") : "NA";
  const char* event = event_valid ? (event_active ? "TRIP" : "CLEAR") : "NA";
  snprintf(buf, size, "faultdiag sample=%s P0.6=%s P0.7=%s INT_before=%s INT_after=%s last_evt=%s",
           valid ? "OK" : "ERR", warning, critical,
           int_before_high ? "HIGH" : "LOW", int_after_high ? "HIGH" : "LOW", event);
}

}  // namespace fault_diagnostic

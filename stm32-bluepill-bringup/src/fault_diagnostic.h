#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

namespace fault_diagnostic {

struct InterruptRegisters {
  uint8_t p0;
  uint8_t p1;
  bool p0_valid;
  bool p1_valid;
};

template <typename ReadRegister>
InterruptRegisters readInterruptRegisters(ReadRegister read) {
  InterruptRegisters result = {};
  result.p0_valid = read(0x06, result.p0);
  result.p1_valid = read(0x07, result.p1);
  return result;
}

inline void formatInterruptRegisters(char* buf, size_t size,
                                     const InterruptRegisters& regs, bool int_high) {
  char p0[5] = "ERR";
  char p1[5] = "ERR";
  if (regs.p0_valid) snprintf(p0, sizeof(p0), "%02X", static_cast<unsigned>(regs.p0));
  if (regs.p1_valid) snprintf(p1, sizeof(p1), "%02X", static_cast<unsigned>(regs.p1));
  snprintf(buf, size, "intdiag INT=%s int_p0=%s int_p1=%s (0=enabled)",
           int_high ? "HIGH" : "LOW", p0, p1);
}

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

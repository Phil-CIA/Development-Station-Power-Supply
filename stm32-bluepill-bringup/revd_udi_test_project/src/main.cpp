#include <Arduino.h>
#include <cstring>

#include "line_receiver.h"

namespace {
constexpr uint32_t kBaud = 115200;
constexpr uint32_t kEventPeriodMs = 5000;
constexpr unsigned kBytesPerLoop = 64;

// Provisional USART3 pins: board routing and electrical safety remain unverified.
HardwareSerial displayUart(PB11, PB10);
LineReceiver receiver;

const char* responseForReadOnlyTestQuery(const char* line) {
  if (std::strcmp(line, "CMD:GET OUTPUT") == 0) return "ACK:DIAG GET OUTPUT\n";
  if (std::strcmp(line, "CMD:GET ILIM CH1") == 0) return "ACK:DIAG GET ILIM CH1\n";
  if (std::strcmp(line, "CMD:GET ILIM CH2") == 0) return "ACK:DIAG GET ILIM CH2\n";
  return nullptr;
}

void handleLine(const char* line) {
  const char* response = responseForReadOnlyTestQuery(line);
  if (response != nullptr) {
    Serial.print("UDI read-only test query: ");
    Serial.println(line);
    displayUart.print(response);
    return;
  }

  Serial.print("UDI rejected: ");
  Serial.println(line);
  displayUart.print("ERR:DIAG commands disabled\n");
}
}

void setup() {
  Serial.begin(kBaud);
  displayUart.begin(kBaud);
}

void loop() {
  static uint32_t lastEvent = 0;
  const uint32_t now = millis();
  if (now - lastEvent >= kEventPeriodMs) {
    lastEvent = now;
    displayUart.print("EVT:DIAG READY\n");
  }

  for (unsigned i = 0; i < kBytesPerLoop && displayUart.available() > 0; ++i) {
    const auto result = receiver.consume(static_cast<uint8_t>(displayUart.read()));
    if (result == LineReceiver::Result::Line) {
      handleLine(receiver.line());
    } else if (result == LineReceiver::Result::Invalid) {
      Serial.println("UDI rejected: invalid or overlong line");
      displayUart.print("ERR:DIAG invalid line\n");
    }
  }
}

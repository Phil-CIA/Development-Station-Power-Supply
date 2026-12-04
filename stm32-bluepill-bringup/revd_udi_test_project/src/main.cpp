#include <Arduino.h>

#include "line_receiver.h"

namespace {
constexpr uint32_t kBaud = 115200;
constexpr uint32_t kEventPeriodMs = 5000;
constexpr unsigned kBytesPerLoop = 64;

// Provisional USART3 pins: board routing and electrical safety remain unverified.
HardwareSerial displayUart(PB11, PB10);
LineReceiver receiver;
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
      Serial.print("UDI rejected: ");
      Serial.println(receiver.line());
      displayUart.print("ERR:DIAG commands disabled\n");
    } else if (result == LineReceiver::Result::Invalid) {
      Serial.println("UDI rejected: invalid or overlong line");
      displayUart.print("ERR:DIAG invalid line\n");
    }
  }
}

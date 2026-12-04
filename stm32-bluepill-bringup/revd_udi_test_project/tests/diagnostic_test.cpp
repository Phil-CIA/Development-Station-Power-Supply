#include <assert.h>
#include "Arduino.h"

FakeSerial Serial;
uint32_t nowMs = 0;
uint32_t millis() { return nowMs; }

#include "../src/main.cpp"

void drain() {
  while (displayUart.available()) loop();
}

int main() {
  setup();
  assert(displayUart.rxPin == PB11 && displayUart.txPin == PB10);
  assert(displayUart.baud == 115200 && Serial.baud == 115200);
  loop();
  assert(displayUart.outgoing.empty());
  nowMs = 5000;
  loop();
  assert(displayUart.outgoing == "EVT:DIAG READY\n");
  displayUart.outgoing.clear();

  displayUart.receive("CMD:OUTPUT ON\nCMD:ILIM CH1 3000\nCMD:GET OUTPUT\n");
  drain();
  assert(displayUart.outgoing ==
         "ERR:DIAG commands disabled\nERR:DIAG commands disabled\n"
         "ERR:DIAG commands disabled\n");
  assert(Serial.outgoing.find("UDI rejected: CMD:OUTPUT ON\n") != std::string::npos);
  assert(displayUart.outgoing.find("ACK:") == std::string::npos);
  displayUart.outgoing.clear();
  Serial.outgoing.clear();

  displayUart.receive(std::string(121, 'x') + "CMD:OUTPUT ON\n\nnext\n");
  drain();
  assert(displayUart.outgoing ==
         "ERR:DIAG invalid line\nERR:DIAG commands disabled\n");
  assert(Serial.outgoing == "UDI rejected: invalid or overlong line\nUDI rejected: next\n");
}

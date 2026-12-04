#include <assert.h>
#include "Arduino.h"

FakeSerial Serial;
uint32_t nowMs = 0;
uint32_t millis() { return nowMs; }

#include "../src/main.cpp"

void drain() {
  while (displayUart.available()) loop();
}

void expectReply(const std::string& input, const char* reply) {
  displayUart.outgoing.clear();
  Serial.outgoing.clear();
  displayUart.receive(input);
  drain();
  assert(displayUart.outgoing == reply);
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

  expectReply("CMD:GET OUTPUT\n", "ACK:DIAG GET OUTPUT\n");
  assert(Serial.outgoing == "UDI read-only test query: CMD:GET OUTPUT\n");
  expectReply("CMD:GET ILIM CH1\r\n", "ACK:DIAG GET ILIM CH1\n");
  assert(Serial.outgoing == "UDI read-only test query: CMD:GET ILIM CH1\n");
  expectReply("CMD:GET ILIM CH2\n", "ACK:DIAG GET ILIM CH2\n");
  assert(Serial.outgoing == "UDI read-only test query: CMD:GET ILIM CH2\n");

  const char* rejected[] = {
      "CMD:OUTPUT ON\n", "CMD:OUTPUT OFF\n",
      "CMD:ILIM CH1 3000\n", "CMD:ILIM CH2 1000\n",
      "CMD:GET STATE\n", "unknown\n",
      "CMD:GET OUTPUT extra\n", "CMD:GET ILIM CH3\n",
      "CMD:GET ILIM CH1 3000\n", "CMD:GET OUTPUT \n",
      "cmd:get output\n"};
  for (const char* input : rejected) {
    expectReply(input, "ERR:DIAG commands disabled\n");
    assert(Serial.outgoing == std::string("UDI rejected: ") +
                                  std::string(input));
  }

  expectReply(std::string("CMD:GET OUTPUT") + '\0' + "\n",
              "ERR:DIAG invalid line\n");
  expectReply("CMD:GET\tOUTPUT\n", "ERR:DIAG invalid line\n");
  expectReply(std::string(121, 'x') + "CMD:GET OUTPUT\n",
              "ERR:DIAG invalid line\n");
  expectReply("\n\r\n", "");
  expectReply("CMD:GET OUTPUT\n", "ACK:DIAG GET OUTPUT\n");

  expectReply(std::string(121, 'x') + "CMD:OUTPUT ON\n\nnext\n",
              "ERR:DIAG invalid line\nERR:DIAG commands disabled\n");
  assert(Serial.outgoing ==
         "UDI rejected: invalid or overlong line\nUDI rejected: next\n");
}

#pragma once

#include <stdint.h>
#include <deque>
#include <string>

constexpr int PB10 = 10;
constexpr int PB11 = 11;

struct FakeSerial {
  std::deque<uint8_t> incoming;
  std::string outgoing;
  uint32_t baud = 0;

  void begin(uint32_t value) { baud = value; }
  int available() const { return static_cast<int>(incoming.size()); }
  int read() {
    const uint8_t byte = incoming.front();
    incoming.pop_front();
    return byte;
  }
  void print(const char* text) { outgoing += text; }
  void println(const char* text) { outgoing += std::string(text) + "\n"; }
  void receive(const std::string& text) {
    for (unsigned char byte : text) incoming.push_back(byte);
  }
};

struct HardwareSerial : FakeSerial {
  HardwareSerial(int rx, int tx) : rxPin(rx), txPin(tx) {}
  int rxPin;
  int txPin;
};

extern FakeSerial Serial;
uint32_t millis();

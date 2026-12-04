#include <Adafruit_NeoPixel.h>

namespace {
constexpr uint8_t kPixelCount = 2;
constexpr uint8_t kBrightness = 16;
Adafruit_NeoPixel pixels(kPixelCount, PB12, NEO_GRB + NEO_KHZ800);
}

void setup() {
  pixels.begin();
  pixels.setBrightness(kBrightness);
  pixels.setPixelColor(0, pixels.Color(255, 0, 0));
  pixels.setPixelColor(1, pixels.Color(0, 255, 0));
  pixels.show();
}

void loop() {
  delay(1000);
  pixels.clear();
  pixels.show();
  delay(500);
  pixels.setPixelColor(0, pixels.Color(255, 0, 0));
  pixels.setPixelColor(1, pixels.Color(0, 255, 0));
  pixels.show();
}

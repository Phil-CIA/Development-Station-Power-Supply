#include <Adafruit_NeoPixel.h>

namespace {
constexpr uint8_t kPixelCount = 2;
constexpr uint8_t kBrightness = 16;
Adafruit_NeoPixel pixels(kPixelCount, PB12, NEO_GRB + NEO_KHZ800);
}

void setup() {
  Serial.begin(115200);
  const uint32_t start = millis();
  while (!Serial && millis() - start < 3000) {
    delay(10);
  }
  Serial.println("Rev-D STM32F405 USB CDC test ready");

  pixels.begin();
  pixels.setBrightness(kBrightness);
  pixels.setPixelColor(0, pixels.Color(255, 0, 0));
  pixels.setPixelColor(1, pixels.Color(0, 255, 0));
  pixels.show();
}

void loop() {
  static uint32_t last_report = 0;
  const uint32_t now = millis();
  if (now - last_report >= 1000) {
    last_report = now;
    Serial.println("USB CDC alive");
  }

  while (Serial.available() > 0) {
    Serial.write(Serial.read());
  }

  delay(1000);
  pixels.clear();
  pixels.show();
  delay(500);
  pixels.setPixelColor(0, pixels.Color(255, 0, 0));
  pixels.setPixelColor(1, pixels.Color(0, 255, 0));
  pixels.show();
}

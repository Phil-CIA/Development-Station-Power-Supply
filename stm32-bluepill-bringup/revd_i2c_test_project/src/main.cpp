#include <Adafruit_NeoPixel.h>
#include <Wire.h>

namespace {
constexpr uint8_t kAht20Address = 0x38;
constexpr uint8_t kIna3221_5vAddress = 0x40;
constexpr uint8_t kIna3221_3v3Address = 0x41;
constexpr uint8_t kAw9523Address = 0x58;
constexpr uint8_t kAht20InitCommand = 0xBE;
constexpr uint8_t kAht20MeasureCommand = 0xAC;
constexpr uint8_t kAht20BusyMask = 0x80;
constexpr uint8_t kAht20CalibratedMask = 0x08;
constexpr uint8_t kPixelCount = 2;
constexpr uint8_t kPixelBrightness = 16;
constexpr uint32_t kI2cClockHz = 100000;

Adafruit_NeoPixel pixels(kPixelCount, PB12, NEO_GRB + NEO_KHZ800);

bool probeAddress(uint8_t address) {
  Wire.beginTransmission(address);
  return Wire.endTransmission() == 0;
}

void reportMainBoardDevices() {
  const bool ina5v = probeAddress(kIna3221_5vAddress);
  const bool ina3v3 = probeAddress(kIna3221_3v3Address);
  const bool aw9523 = probeAddress(kAw9523Address);

  Serial.print("I2C probes INA3221 0x40=");
  Serial.print(ina5v ? "ACK" : "MISS");
  Serial.print(" 0x41=");
  Serial.print(ina3v3 ? "ACK" : "MISS");
  Serial.print(" AW9523 0x58=");
  Serial.println(aw9523 ? "ACK" : "MISS");
}

bool readAhtStatus(uint8_t& status) {
  if (Wire.requestFrom(static_cast<int>(kAht20Address), 1) != 1) {
    return false;
  }
  status = static_cast<uint8_t>(Wire.read());
  return true;
}

bool initializeAht20() {
  uint8_t status = 0;
  if (!readAhtStatus(status)) {
    return false;
  }
  if ((status & kAht20CalibratedMask) != 0) {
    return true;
  }

  Wire.beginTransmission(kAht20Address);
  Wire.write(kAht20InitCommand);
  Wire.write(0x08);
  Wire.write(0x00);
  if (Wire.endTransmission() != 0) {
    return false;
  }

  delay(12);
  return readAhtStatus(status) &&
         (status & kAht20CalibratedMask) != 0;
}

bool readAht20(float& temperatureC, float& humidityPct, uint8_t& status) {
  if (!initializeAht20()) {
    return false;
  }

  Wire.beginTransmission(kAht20Address);
  Wire.write(kAht20MeasureCommand);
  Wire.write(0x33);
  Wire.write(0x00);
  if (Wire.endTransmission() != 0) {
    return false;
  }

  delay(80);
  const uint32_t deadline = millis() + 120;
  do {
    if (!readAhtStatus(status)) {
      return false;
    }
    if ((status & kAht20BusyMask) == 0) {
      break;
    }
    delay(10);
  } while (millis() < deadline);
  if ((status & kAht20BusyMask) != 0) {
    return false;
  }

  uint8_t frame[7] = {};
  if (Wire.requestFrom(static_cast<int>(kAht20Address), 7) != 7) {
    return false;
  }
  for (uint8_t& byte : frame) {
    byte = static_cast<uint8_t>(Wire.read());
  }

  const uint32_t rawHumidity =
      (static_cast<uint32_t>(frame[1]) << 12) |
      (static_cast<uint32_t>(frame[2]) << 4) |
      ((static_cast<uint32_t>(frame[3]) & 0xF0) >> 4);
  const uint32_t rawTemperature =
      ((static_cast<uint32_t>(frame[3]) & 0x0F) << 16) |
      (static_cast<uint32_t>(frame[4]) << 8) |
      static_cast<uint32_t>(frame[5]);

  status = frame[0];
  humidityPct =
      (static_cast<float>(rawHumidity) * 100.0f) / 1048576.0f;
  temperatureC =
      (static_cast<float>(rawTemperature) * 200.0f) / 1048576.0f - 50.0f;
  return true;
}

void reportAht20() {
  Wire.beginTransmission(kAht20Address);
  const uint8_t probeResult = Wire.endTransmission();
  if (probeResult != 0) {
    Serial.print("AHT20 0x38 probe failed, Wire status=");
    Serial.println(probeResult);
    return;
  }

  float temperatureC = 0.0f;
  float humidityPct = 0.0f;
  uint8_t status = 0;
  if (!readAht20(temperatureC, humidityPct, status)) {
    Serial.println("AHT20 ACKed, but status/measurement failed");
    return;
  }

  Serial.print("AHT20 0x38 status=0x");
  if (status < 0x10) {
    Serial.print('0');
  }
  Serial.print(status, HEX);
  Serial.print(" temperature_C=");
  Serial.print(temperatureC, 2);
  Serial.print(" humidity_pct=");
  Serial.println(humidityPct, 2);
}
}

void setup() {
  Serial.begin(115200);
  const uint32_t serialStart = millis();
  while (!Serial && millis() - serialStart < 3000) {
    delay(10);
  }
  Serial.println("Rev-D isolated I2C/AHT20 test");
  Serial.println("Expected local target: AHT20 at 0x38; 100 kHz");

  pinMode(PB8, INPUT);
  pinMode(PB9, INPUT);
  Serial.print("I2C idle levels PB8/SCL=");
  Serial.print(digitalRead(PB8));
  Serial.print(" PB9/SDA=");
  Serial.println(digitalRead(PB9));

  Wire.setSCL(PB8);
  Wire.setSDA(PB9);
  Wire.begin();
  Wire.setClock(kI2cClockHz);
  reportMainBoardDevices();

  pixels.begin();
  pixels.setBrightness(kPixelBrightness);
  pixels.setPixelColor(0, pixels.Color(255, 0, 0));
  pixels.setPixelColor(1, pixels.Color(0, 255, 0));
  pixels.show();

  reportAht20();
}

void loop() {
  static uint32_t lastReport = 0;
  const uint32_t now = millis();
  if (now - lastReport >= 2000) {
    lastReport = now;
    reportMainBoardDevices();
    reportAht20();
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

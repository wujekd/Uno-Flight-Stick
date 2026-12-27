#include <Arduino.h>
#include <SPI.h>

#include "../panel.h"
constexpr byte cs = 10;  // Uno hardware SPI uses D11 for DIN and D13 for CLK.
constexpr byte xPin = A0, yPin = A1;

void writeRegister(byte address, byte value) {
  SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
  digitalWrite(cs, LOW);
  SPI.transfer(address);
  SPI.transfer(value);
  digitalWrite(cs, HIGH);
  SPI.endTransaction();
}

void clearMatrix() {
  for (byte row = 1; row <= 8; ++row) writeRegister(row, 0);
}

void setup() {
  Serial.begin(115200);
  setupPanelPins();
  pinMode(cs, OUTPUT);
  digitalWrite(cs, HIGH);
  SPI.begin();
  writeRegister(0x0F, 0); // Disable display test
  writeRegister(0x0C, 0); // Blank while configuring
  writeRegister(0x09, 0); // Raw LED data
  writeRegister(0x0B, 7); // Scan all eight rows
  writeRegister(0x0A, 1); // Low brightness
  clearMatrix();
  writeRegister(0x0C, 1);

  Serial.println(F("LED sweep: D7 then D2 to D6"));
  for (byte pin : Meter::leds) {
    digitalWrite(pin, HIGH);
    delay(350);
    digitalWrite(pin, LOW);
  }
  Serial.println(F("Matrix sweep: rows then columns"));
  for (byte row = 1; row <= 8; ++row) {
    writeRegister(row, 0xFF);
    delay(140);
    writeRegister(row, 0);
  }
  for (byte col = 0; col < 8; ++col) {
    for (byte row = 1; row <= 8; ++row) writeRegister(row, 1 << col);
    delay(140);
  }
  clearMatrix();
  startMeter();
  Serial.println(F("Move stick. Meter cycles independently. Hold button for X."));
}

// Nine positions per axis. The outer positions clip one half of the cursor.
byte cursorMask(int raw) {
  const byte position = (raw + 64) / 128;
  return byte((3U << position) >> 1);
}

void loop() {
  const int x = analogRead(xPin);
  const int y = analogRead(yPin);
  const bool pressed = digitalRead(button) == LOW;
  const byte columns = cursorMask(1023 - x);
  const byte rows = cursorMask(y);
  // Exercise every PWM level, up and back down.
  const unsigned pos=(millis()/20) % (2U*Meter::maximum);
  setMeter(pos<=Meter::maximum ? pos : 2U*Meter::maximum-pos);

  for (byte r = 0; r < 8; ++r) {
    byte pixels = 0;
    if (pressed) pixels = (1 << r) | (1 << (7 - r));
    else if (rows & (1U << r)) pixels = columns;
    writeRegister(r + 1, pixels);
  }

  static unsigned long lastReport = 0;
  if (millis() - lastReport >= 150) {
    lastReport = millis();
    Serial.print(F("X=")); Serial.print(x);
    Serial.print(F(" Y=")); Serial.print(y);
    Serial.print(F(" D8=")); Serial.print(pressed ? F("DOWN") : F("UP"));
    Serial.print(F(" A2=")); Serial.print(analogRead(A2));
    Serial.print(F(" D9=")); Serial.print(digitalRead(gearButton)==LOW ? F("DOWN") : F("UP"));
    Serial.print(F(" A3=")); Serial.print(digitalRead(auxButton)==LOW ? F("DOWN") : F("UP"));
    Serial.print(F(" PWM level=")); Serial.println(level);
  }
  delay(20);
}

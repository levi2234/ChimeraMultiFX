#include <Arduino.h>
#include <Wire.h>

namespace {
constexpr uint8_t kSdaPin = 21;
constexpr uint8_t kSclPin = 22;
constexpr uint8_t kFirstAddress = 0x20;
constexpr uint8_t kLastAddress = 0x27;
constexpr uint8_t kIodirA = 0x00;
constexpr uint8_t kGppuA = 0x0C;
constexpr uint8_t kGpioA = 0x12;
constexpr uint8_t kButtonMask = 0x0F;
constexpr unsigned long kDebounceMs = 30;

uint8_t mcpAddress = 0;
uint8_t lastRawState = kButtonMask;
uint8_t stableState = kButtonMask;
unsigned long changedAt[4] = {};
unsigned long lastReportAt = 0;

bool deviceResponds(uint8_t address) {
  Wire.beginTransmission(address);
  return Wire.endTransmission() == 0;
}

bool writeRegister(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(mcpAddress);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

bool readRegister(uint8_t reg, uint8_t& value) {
  Wire.beginTransmission(mcpAddress);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) {
    return false;
  }

  if (Wire.requestFrom(mcpAddress, static_cast<uint8_t>(1)) != 1) {
    return false;
  }

  value = Wire.read();
  return true;
}

uint8_t findMcp23017() {
  for (uint8_t address = kFirstAddress; address <= kLastAddress; ++address) {
    if (deviceResponds(address)) {
      return address;
    }
  }
  return 0;
}

void printState(uint8_t state) {
  Serial.print("Initial button state:");
  for (uint8_t button = 0; button < 4; ++button) {
    Serial.printf(" A%u=%s", button, bitRead(state, button) ? "released" : "PRESSED");
  }
  Serial.println();
}

void haltWithMessage(const char* message) {
  Serial.println(message);
  Serial.println("Check 3.3 V power, common GND, SDA=GPIO21, SCL=GPIO22, and the address pins.");
  while (true) {
    delay(1000);
  }
}
}  // namespace

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\nMCP23017 four-button test");
  Serial.println("Buttons are expected between GPA0-GPA3 and GND (active low).");

  Wire.begin(kSdaPin, kSclPin);
  Wire.setClock(100000);

  mcpAddress = findMcp23017();
  if (mcpAddress == 0) {
    haltWithMessage("No I2C device found at MCP23017 addresses 0x20-0x27.");
  }
  Serial.printf("Found device at I2C address 0x%02X.\n", mcpAddress);

  if (!writeRegister(kIodirA, 0xFF) || !writeRegister(kGppuA, kButtonMask)) {
    haltWithMessage("MCP23017 configuration failed.");
  }

  if (!readRegister(kGpioA, stableState)) {
    haltWithMessage("Could not read GPIOA.");
  }
  stableState &= kButtonMask;
  lastRawState = stableState;
  printState(stableState);
  Serial.println("Press and release each button.");
}

void loop() {
  uint8_t rawState = 0;
  if (!readRegister(kGpioA, rawState)) {
    Serial.println("I2C read failed.");
    delay(250);
    return;
  }
  rawState &= kButtonMask;

  const unsigned long now = millis();
  for (uint8_t button = 0; button < 4; ++button) {
    const uint8_t mask = static_cast<uint8_t>(1U << button);
    const bool rawChanged = (rawState & mask) != (lastRawState & mask);
    if (rawChanged) {
      changedAt[button] = now;
    }

    const bool differsFromStable = (rawState & mask) != (stableState & mask);
    if (differsFromStable && now - changedAt[button] >= kDebounceMs) {
      stableState ^= mask;
      Serial.printf("Button A%u %s\n", button, (stableState & mask) ? "released" : "PRESSED");
    }
  }

  if (now - lastReportAt >= 500) {
    Serial.printf("RAW GPIOA=0x%02X pressedMask=0x%X\n", rawState, (~rawState) & kButtonMask);
    lastReportAt = now;
  }

  lastRawState = rawState;
  delay(2);
}

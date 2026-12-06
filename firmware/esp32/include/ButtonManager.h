#pragma once

#include <Arduino.h>

namespace ButtonManager {
static constexpr uint8_t ButtonCount = 4;
static constexpr uint8_t SdaPin = 21;
static constexpr uint8_t SclPin = 22;

struct Assignment {
	int8_t lane;
	int8_t slot;
};

void begin();
void update();
bool available();
uint8_t address();
uint8_t pressedMask();
uint8_t rawPressedMask();
uint32_t readErrorCount();
Assignment assignment(uint8_t button);
bool setAssignment(uint8_t button, int8_t lane, int8_t slot);
}

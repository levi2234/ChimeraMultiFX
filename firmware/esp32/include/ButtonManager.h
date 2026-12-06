#pragma once

#include <Arduino.h>

namespace ButtonManager {
static constexpr uint8_t ButtonCount = 4;
static constexpr uint8_t SdaPin = 21;
static constexpr uint8_t SclPin = 22;

struct LearnTarget {
	bool active;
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
uint32_t assignmentMask(uint8_t button);
bool isAssigned(uint8_t button, uint8_t lane, uint8_t slot);
bool addAssignment(uint8_t button, uint8_t lane, uint8_t slot);
bool removeAssignment(uint8_t button, uint8_t lane, uint8_t slot);
bool startLearning(int8_t lane, int8_t slot);
void cancelLearning();
LearnTarget learnTarget();
}

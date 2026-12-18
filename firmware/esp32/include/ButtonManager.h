#pragma once

#include <Arduino.h>

namespace ButtonManager {
static constexpr uint8_t ButtonCount = 4;
static constexpr uint8_t MaxActions = 48;
static constexpr uint8_t ParameterNameLength = 24;
static constexpr uint8_t SdaPin = 21;
static constexpr uint8_t SclPin = 22;

enum class ActionType : uint8_t {
	EffectToggle = 0,
	ParameterToggle = 1,
	LooperCommand = 2,
	PatchSelect = 3,
};

struct Action {
	uint8_t button;
	ActionType type;
	int8_t lane;
	int8_t slot;
	int8_t track;
	char parameter[ParameterNameLength];
};

struct LearnTarget {
	bool active;
	ActionType type;
	int8_t lane;
	int8_t slot;
	int8_t track;
	char parameter[ParameterNameLength];
};

void begin();
void update();
bool available();
uint8_t address();
uint8_t pressedMask();
uint8_t rawPressedMask();
uint32_t readErrorCount();
uint32_t successfulReadCount();
uint32_t consecutiveReadErrorCount();
uint8_t lastReadErrorCode();
uint8_t actionCount();
bool actionAt(uint8_t index, Action& action);
const char* actionTypeName(ActionType type);
bool parseActionType(const String& name, ActionType& type);
bool addAction(const Action& action);
bool removeAction(const Action& action);
uint32_t assignmentMask(uint8_t button);
bool isAssigned(uint8_t button, uint8_t lane, uint8_t slot);
bool addAssignment(uint8_t button, uint8_t lane, uint8_t slot);
bool removeAssignment(uint8_t button, uint8_t lane, uint8_t slot);
bool startLearning(ActionType type, int8_t lane, int8_t slot, const char* parameter = "", int8_t track = -1);
inline bool startLearning(int8_t lane, int8_t slot) {
	return startLearning(ActionType::EffectToggle, lane, slot);
}
void cancelLearning();
LearnTarget learnTarget();
}

#pragma once

#include <Arduino.h>

namespace ExpressionManager {
static constexpr uint8_t PedalCount = 2;
static constexpr uint8_t MaxAssignments = 32;
static constexpr uint8_t ParameterNameLength = 24;

struct Calibration {
	bool configured;
	float heel;
	float toe;
};

struct Assignment {
	uint8_t pedal;
	uint8_t lane;
	uint8_t slot;
	char parameter[ParameterNameLength];
};

void begin();
uint8_t assignmentCount();
bool assignmentAt(uint8_t index, Assignment& assignment);
Calibration calibration(uint8_t pedal);
bool addAssignment(uint8_t pedal, uint8_t lane, uint8_t slot, const char* parameter);
bool removeAssignment(uint8_t pedal, uint8_t lane, uint8_t slot, const char* parameter);
bool savePatchAssignments(const char* patchKey, const Assignment* assignments, uint8_t count);
bool removePatchAssignments(const char* patchKey);
bool applyPatchAssignments(const char* patchKey, String& error);
bool setCalibration(uint8_t pedal, float heel, float toe);
bool clearCalibration(uint8_t pedal);
bool syncToDaisy(String& error);
}

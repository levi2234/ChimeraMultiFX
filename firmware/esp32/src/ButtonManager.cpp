#include "ButtonManager.h"

#include <Preferences.h>
#include <Wire.h>
#include "BridgeServer.h"
#include "DaisyBridge.h"

namespace {
constexpr uint8_t IodirA = 0x00;
constexpr uint8_t GppuA = 0x0c;
constexpr uint8_t GpioA = 0x12;
constexpr uint32_t PollIntervalMs = 5;
constexpr uint32_t ErrorPollIntervalMs = 250;
constexpr uint32_t I2cTimeoutMs = 20;
constexpr uint32_t DebounceMs = 30;
constexpr uint32_t LearnTimeoutMs = 20000;
constexpr uint8_t LaneCount = 4;
constexpr uint8_t SlotCount = 8;

Preferences preferences;
uint32_t assignmentMasks[ButtonManager::ButtonCount] = {};
bool expanderAvailable = false;
uint8_t expanderAddress = 0;
volatile uint8_t stableState = 0x0f;
volatile uint8_t rawState = 0x0f;
volatile uint32_t readErrors = 0;
bool lastReadFailed = false;
uint8_t candidateState = 0x0f;
uint32_t candidateSince[ButtonManager::ButtonCount] = {};
uint32_t lastPollAt = 0;
uint32_t lastDiagnosticAt = 0;
ButtonManager::LearnTarget pendingLearn = {false, -1, -1};
uint32_t learnStartedAt = 0;

bool writeRegister(uint8_t reg, uint8_t value) {
	Wire.beginTransmission(expanderAddress);
	Wire.write(reg);
	Wire.write(value);
	return Wire.endTransmission() == 0;
}

bool readRegister(uint8_t reg, uint8_t& value) {
	Wire.beginTransmission(expanderAddress);
	Wire.write(reg);
	if (Wire.endTransmission(false) != 0) return false;
	if (Wire.requestFrom(expanderAddress, static_cast<uint8_t>(1)) != 1) return false;
	value = Wire.read();
	return true;
}

void loadAssignments() {
	preferences.begin("footswitches", false);
	for (uint8_t button = 0; button < ButtonManager::ButtonCount; ++button) {
		const String maskKey = "b" + String(button) + "m";
		if (preferences.isKey(maskKey.c_str())) {
			assignmentMasks[button] = preferences.getUInt(maskKey.c_str(), 0);
			continue;
		}

		const String laneKey = "b" + String(button) + "l";
		const String slotKey = "b" + String(button) + "s";
		const int8_t lane = preferences.getChar(laneKey.c_str(), 0);
		const int8_t slot = preferences.getChar(slotKey.c_str(), button);
		if (lane >= 0 && lane < LaneCount && slot >= 0 && slot < SlotCount) {
			assignmentMasks[button] = uint32_t{1} << (lane * SlotCount + slot);
		}
		preferences.putUInt(maskKey.c_str(), assignmentMasks[button]);
	}
	preferences.end();
}

void saveAssignmentMask(uint8_t button) {
	preferences.begin("footswitches", false);
	const String maskKey = "b" + String(button) + "m";
	preferences.putUInt(maskKey.c_str(), assignmentMasks[button]);
	preferences.end();
}

bool validTarget(uint8_t lane, uint8_t slot) {
	return lane < LaneCount && slot < SlotCount;
}

uint32_t targetBit(uint8_t lane, uint8_t slot) {
	return uint32_t{1} << (lane * SlotCount + slot);
}

void dispatch(uint8_t button) {
	if (pendingLearn.active) {
		const int8_t lane = pendingLearn.lane;
		const int8_t slot = pendingLearn.slot;
		pendingLearn = {false, -1, -1};
		if (ButtonManager::addAssignment(button, lane, slot)) {
			Serial.printf("Footswitch %u assigned to lane %d, slot %d\n", button + 1, lane, slot);
			BridgeServer::notifyFootswitchAssigned(button, lane, slot);
		}
		return;
	}

	const uint32_t targets = assignmentMasks[button];
	for (uint8_t lane = 0; lane < LaneCount; ++lane) {
		const uint32_t laneMask = (targets >> (lane * SlotCount)) & 0xffu;
		if (laneMask == 0) continue;

		const DaisyBridge::Reply status = DaisyBridge::transactCommand("status lane " + String(lane));
		if (!status.complete || status.body.startsWith("ERR")) {
			Serial.printf("Footswitch %u lane %u is unavailable\n", button + 1, lane);
			continue;
		}

		for (uint8_t slot = 0; slot < SlotCount; ++slot) {
			if ((laneMask & (uint32_t{1} << slot)) == 0) continue;
			const String slotToken = "\"slot\":" + String(slot) + ",";
			const int slotPosition = status.body.indexOf(slotToken);
			const int enabledPosition = slotPosition >= 0
				? status.body.indexOf("\"enabled\":", slotPosition) : -1;
			if (enabledPosition < 0) {
				Serial.printf("Footswitch %u target is unavailable (lane %u, slot %u)\n",
					button + 1, lane, slot);
				continue;
			}

			const bool currentlyEnabled = status.body.startsWith("true", enabledPosition + 10);
			const String command = "bypass " + String(lane) + " " + String(slot)
				+ " " + String(currentlyEnabled ? 0 : 1);
			const DaisyBridge::Reply reply = DaisyBridge::transactCommand(command);
			Serial.printf("Footswitch %u -> %s: %s\n", button + 1, command.c_str(),
				reply.body.isEmpty() ? "no reply" : reply.body.c_str());
			if (reply.complete && !reply.body.startsWith("ERR")) {
				BridgeServer::notifySlotChanged(lane, slot, !currentlyEnabled);
			}
		}
	}
}

void pollButtons() {
	const uint32_t now = millis();
	const uint32_t pollInterval = lastReadFailed ? ErrorPollIntervalMs : PollIntervalMs;
	if (now - lastPollAt < pollInterval) return;
	lastPollAt = now;

	uint8_t sampledState;
	if (!readRegister(GpioA, sampledState)) {
		lastReadFailed = true;
		++readErrors;
		return;
	}
	lastReadFailed = false;

	sampledState &= 0x0f;
	rawState = sampledState;
	for (uint8_t button = 0; button < ButtonManager::ButtonCount; ++button) {
		const uint8_t mask = 1u << button;
		const bool sampled = sampledState & mask;
		const bool candidate = candidateState & mask;
		const bool stable = stableState & mask;

		if (sampled != candidate) {
			candidateState = sampled ? candidateState | mask : candidateState & ~mask;
			candidateSince[button] = now;
			continue;
		}
		if (candidate == stable || now - candidateSince[button] < DebounceMs) continue;

		stableState = candidate ? stableState | mask : stableState & ~mask;
		if (!candidate) {
			Serial.printf("Footswitch %u pressed\n", button + 1);
			dispatch(button);
		}
	}
}
}

namespace ButtonManager {
void begin() {
	loadAssignments();
	Wire.begin(SdaPin, SclPin);
	Wire.setClock(100000);
	Wire.setTimeOut(I2cTimeoutMs);

	for (uint8_t candidate = 0x20; candidate <= 0x27; ++candidate) {
		Wire.beginTransmission(candidate);
		if (Wire.endTransmission() == 0) {
			expanderAddress = candidate;
			expanderAvailable = true;
			break;
		}
	}

	uint8_t initialState;
	if (!expanderAvailable || !writeRegister(IodirA, 0xff) || !writeRegister(GppuA, 0x0f)
		|| !readRegister(GpioA, initialState)) {
		expanderAvailable = false;
		Serial.println("MCP23017 not found; footswitches disabled");
		return;
	}
	stableState = initialState & 0x0f;
	rawState = stableState;
	candidateState = stableState;
	Serial.printf("MCP23017 footswitches ready at 0x%02X (SDA=%u, SCL=%u)\n",
		expanderAddress, SdaPin, SclPin);
}

void update() {
	const uint32_t now = millis();
	if (pendingLearn.active && now - learnStartedAt >= LearnTimeoutMs) {
		pendingLearn = {false, -1, -1};
		BridgeServer::notifyFootswitchLearnCancelled();
	}
	if (!expanderAvailable) return;
	pollButtons();

	if (now - lastDiagnosticAt >= 500) {
		lastDiagnosticAt = now;
		Serial.printf("MCP23017 raw=0x%02X pressed=0x%X readErrors=%lu\n",
			rawState, static_cast<uint8_t>(~rawState) & 0x0f,
			static_cast<unsigned long>(readErrors));
	}
}

bool available() { return expanderAvailable; }
uint8_t address() { return expanderAddress; }
uint8_t pressedMask() { return static_cast<uint8_t>(~stableState) & 0x0f; }
uint8_t rawPressedMask() { return static_cast<uint8_t>(~rawState) & 0x0f; }
uint32_t readErrorCount() { return readErrors; }

uint32_t assignmentMask(uint8_t button) {
	return button < ButtonCount ? assignmentMasks[button] : 0;
}

bool isAssigned(uint8_t button, uint8_t lane, uint8_t slot) {
	return button < ButtonCount && validTarget(lane, slot)
		&& (assignmentMasks[button] & targetBit(lane, slot)) != 0;
}

bool addAssignment(uint8_t button, uint8_t lane, uint8_t slot) {
	if (button >= ButtonCount || !validTarget(lane, slot)) return false;
	const uint32_t bit = targetBit(lane, slot);
	if ((assignmentMasks[button] & bit) != 0) return true;
	assignmentMasks[button] |= bit;
	saveAssignmentMask(button);
	return true;
}

bool removeAssignment(uint8_t button, uint8_t lane, uint8_t slot) {
	if (button >= ButtonCount || !validTarget(lane, slot)) return false;
	const uint32_t bit = targetBit(lane, slot);
	if ((assignmentMasks[button] & bit) == 0) return true;
	assignmentMasks[button] &= ~bit;
	saveAssignmentMask(button);
	return true;
}

bool startLearning(int8_t lane, int8_t slot) {
	if (!expanderAvailable || lane < 0 || lane > 3 || slot < 0 || slot > 7) return false;
	pendingLearn = {true, lane, slot};
	learnStartedAt = millis();
	return true;
}

void cancelLearning() {
	pendingLearn = {false, -1, -1};
}

LearnTarget learnTarget() {
	return pendingLearn;
}
}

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
constexpr uint32_t DebounceMs = 30;

Preferences preferences;
ButtonManager::Assignment assignments[ButtonManager::ButtonCount];
bool expanderAvailable = false;
uint8_t expanderAddress = 0;
volatile uint8_t stableState = 0x0f;
volatile uint8_t rawState = 0x0f;
volatile uint32_t readErrors = 0;
uint8_t candidateState = 0x0f;
uint32_t candidateSince[ButtonManager::ButtonCount] = {};
uint32_t lastPollAt = 0;
uint32_t lastDiagnosticAt = 0;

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
	preferences.begin("footswitches", true);
	for (uint8_t button = 0; button < ButtonManager::ButtonCount; ++button) {
		const String laneKey = "b" + String(button) + "l";
		const String slotKey = "b" + String(button) + "s";
		assignments[button].lane = preferences.getChar(laneKey.c_str(), 0);
		assignments[button].slot = preferences.getChar(slotKey.c_str(), button);
	}
	preferences.end();
}

void dispatch(uint8_t button) {
	const ButtonManager::Assignment target = assignments[button];
	if (target.lane < 0 || target.slot < 0) return;

	const String statusCommand = "status lane " + String(target.lane);
	const DaisyBridge::Reply status = DaisyBridge::transactCommand(statusCommand);
	const String slotToken = "\"slot\":" + String(target.slot) + ",";
	const int slotPosition = status.body.indexOf(slotToken);
	const int enabledPosition = slotPosition >= 0 ? status.body.indexOf("\"enabled\":", slotPosition) : -1;
	if (!status.complete || enabledPosition < 0) {
		Serial.printf("Footswitch %u target is unavailable (lane %d, slot %d)\n",
			button + 1, target.lane, target.slot);
		return;
	}

	const bool currentlyEnabled = status.body.startsWith("true", enabledPosition + 10);
	const String command = "bypass " + String(target.lane) + " " + String(target.slot)
		+ " " + String(currentlyEnabled ? 0 : 1);
	const DaisyBridge::Reply reply = DaisyBridge::transactCommand(command);
	Serial.printf("Footswitch %u -> %s: %s\n", button + 1, command.c_str(),
		reply.body.isEmpty() ? "no reply" : reply.body.c_str());
	if (reply.complete && !reply.body.startsWith("ERR")) {
		BridgeServer::notifySlotChanged(target.lane, target.slot, !currentlyEnabled);
	}
}

void pollButtons() {
	const uint32_t now = millis();
	if (now - lastPollAt < PollIntervalMs) return;
	lastPollAt = now;

	uint8_t sampledState;
	if (!readRegister(GpioA, sampledState)) {
		++readErrors;
		return;
	}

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
	Wire.setClock(10000);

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
	if (!expanderAvailable) return;
	pollButtons();

	const uint32_t now = millis();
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

Assignment assignment(uint8_t button) {
	return button < ButtonCount ? assignments[button] : Assignment{-1, -1};
}

bool setAssignment(uint8_t button, int8_t lane, int8_t slot) {
	if (button >= ButtonCount) return false;
	const bool unassigned = lane == -1 && slot == -1;
	if (!unassigned && (lane < 0 || lane > 3 || slot < 0 || slot > 7)) return false;

	assignments[button] = {lane, slot};
	preferences.begin("footswitches", false);
	const String laneKey = "b" + String(button) + "l";
	const String slotKey = "b" + String(button) + "s";
	preferences.putChar(laneKey.c_str(), lane);
	preferences.putChar(slotKey.c_str(), slot);
	preferences.end();
	return true;
}
}

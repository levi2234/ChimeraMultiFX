#include "ButtonManager.h"

#include <Preferences.h>
#include <Wire.h>
#include "BridgeServer.h"
#include "DaisyBridge.h"
#include "ExpressionManager.h"

#include <cstring>

namespace {
constexpr uint8_t IodirA = 0x00;
constexpr uint8_t GppuA = 0x0c;
constexpr uint8_t GpioA = 0x12;
constexpr uint32_t PollIntervalMs = 5;
constexpr uint32_t ErrorPollIntervalMs = 250;
constexpr uint32_t I2cTimeoutMs = 20;
constexpr uint32_t ExpanderProbeIntervalMs = 25;
constexpr uint32_t ExpanderRescanIntervalMs = 1000;
constexpr uint8_t ConsecutiveFailureDisconnectThreshold = 8;
constexpr uint32_t DebounceMs = 30;
constexpr uint32_t LongPressMs = 800;
constexpr uint32_t LearnTimeoutMs = 20000;
constexpr uint8_t LaneCount = 4;
constexpr uint8_t SlotCount = 8;
constexpr uint8_t LooperTrackCount = 3;
constexpr uint32_t ActionStoreMagic = 0x46534131;
constexpr uint8_t ActionStoreVersion = 2;

struct LegacyAction {
	uint8_t button;
	ButtonManager::ActionType type;
	int8_t lane;
	int8_t slot;
	char parameter[ButtonManager::ParameterNameLength];
};

struct LegacyActionStore {
	uint32_t magic;
	uint8_t version;
	uint8_t count;
	uint16_t reserved;
	LegacyAction actions[ButtonManager::MaxActions];
};

struct ActionStore {
	uint32_t magic;
	uint8_t version;
	uint8_t count;
	uint16_t reserved;
	ButtonManager::Action actions[ButtonManager::MaxActions];
};

Preferences preferences;
uint32_t assignmentMasks[ButtonManager::ButtonCount] = {};
ButtonManager::Action actions[ButtonManager::MaxActions] = {};
uint8_t storedActionCount = 0;
bool expanderAvailable = false;
uint8_t expanderAddress = 0;
volatile uint8_t stableState = 0x0f;
volatile uint8_t rawState = 0x0f;
volatile uint32_t readErrors = 0;
volatile uint32_t successfulReads = 0;
volatile uint32_t consecutiveReadErrors = 0;
volatile uint8_t mostRecentReadErrorCode = 0;
bool lastReadFailed = false;
uint8_t candidateState = 0x0f;
uint32_t candidateSince[ButtonManager::ButtonCount] = {};
uint32_t pressedSince[ButtonManager::ButtonCount] = {};
bool longPressDispatched[ButtonManager::ButtonCount] = {};
uint32_t lastPollAt = 0;
uint32_t lastDiagnosticAt = 0;
uint32_t lastExpanderProbeAt = 0;
uint32_t nextExpanderProbeDelayMs = 0;
uint8_t nextExpanderProbeAddress = 0x20;
ButtonManager::LearnTarget pendingLearn = {
	false, ButtonManager::ActionType::EffectToggle, -1, -1, -1, ""
};
uint32_t learnStartedAt = 0;

bool writeRegister(uint8_t reg, uint8_t value) {
	Wire.beginTransmission(expanderAddress);
	Wire.write(reg);
	Wire.write(value);
	const uint8_t status = Wire.endTransmission();
	if (status != 0) mostRecentReadErrorCode = status;
	return status == 0;
}

bool readRegister(uint8_t reg, uint8_t& value) {
	Wire.beginTransmission(expanderAddress);
	Wire.write(reg);
	const uint8_t transmissionStatus = Wire.endTransmission(false);
	if (transmissionStatus != 0) {
		mostRecentReadErrorCode = transmissionStatus;
		return false;
	}
	const uint8_t received = Wire.requestFrom(expanderAddress, static_cast<uint8_t>(1));
	if (received != 1) {
		mostRecentReadErrorCode = static_cast<uint8_t>(10 + received);
		return false;
	}
	const int result = Wire.read();
	if (result < 0) {
		mostRecentReadErrorCode = 20;
		return false;
	}
	value = static_cast<uint8_t>(result);
	return true;
}

bool validTarget(uint8_t lane, uint8_t slot) {
	return lane < LaneCount && slot < SlotCount;
}

bool initializeExpander(uint8_t candidate) {
	expanderAvailable = false;
	expanderAddress = 0;
	if (digitalRead(ButtonManager::SdaPin) == LOW
		|| digitalRead(ButtonManager::SclPin) == LOW) {
		mostRecentReadErrorCode = 5;
		return false;
	}
	Wire.beginTransmission(candidate);
	const uint8_t probeStatus = Wire.endTransmission();
	if (probeStatus != 0) {
		mostRecentReadErrorCode = probeStatus;
		return false;
	}

	expanderAddress = candidate;
	uint8_t initialState;
	if (!writeRegister(IodirA, 0xff) || !writeRegister(GppuA, 0x0f)
		|| !readRegister(GpioA, initialState)) {
		expanderAddress = 0;
		return false;
	}
	stableState = initialState & 0x0f;
	rawState = stableState;
	candidateState = stableState;
	const uint32_t initializedAt = millis();
	for (uint8_t button = 0; button < ButtonManager::ButtonCount; ++button) {
		const uint8_t mask = 1u << button;
		pressedSince[button] = (stableState & mask) == 0 ? initializedAt : 0;
		longPressDispatched[button] = false;
	}
	lastReadFailed = false;
	++successfulReads;
	consecutiveReadErrors = 0;
	expanderAvailable = true;
	Serial.printf("MCP23017 footswitches ready at 0x%02X (SDA=%u, SCL=%u)\n",
		expanderAddress, ButtonManager::SdaPin, ButtonManager::SclPin);
	return true;
}

uint32_t targetBit(uint8_t lane, uint8_t slot) {
	return uint32_t{1} << (lane * SlotCount + slot);
}

bool validParameter(const char* parameter) {
	if (!parameter || parameter[0] == '\0') return false;
	for (uint8_t index = 0; parameter[index] != '\0'; ++index) {
		const char value = parameter[index];
		if (index >= ButtonManager::ParameterNameLength - 1
			|| !(isalnum(static_cast<unsigned char>(value)) || value == '_')) return false;
	}
	return true;
}

bool validPatchData(const char* patchData) {
	if (!patchData || patchData[16] != '\0') return false;
	for (uint8_t index = 0; index < 16; ++index) {
		if (!isxdigit(static_cast<unsigned char>(patchData[index]))) return false;
	}
	return true;
}

bool validAction(const ButtonManager::Action& action) {
	if (action.button >= ButtonManager::ButtonCount) return false;
	if (action.type == ButtonManager::ActionType::PatchSelect) return validPatchData(action.parameter);
	if (action.type == ButtonManager::ActionType::LooperCommand) {
		return action.track >= 0 && action.track < LooperTrackCount;
	}
	if (!validTarget(action.lane, action.slot)) return false;
	return action.type == ButtonManager::ActionType::EffectToggle
		|| (action.type == ButtonManager::ActionType::ParameterToggle && validParameter(action.parameter));
}

bool sameAction(const ButtonManager::Action& left, const ButtonManager::Action& right) {
	if (left.button != right.button || left.type != right.type) return false;
	if (left.type == ButtonManager::ActionType::PatchSelect) {
		return strncmp(left.parameter, right.parameter, 8) == 0;
	}
	if (left.type == ButtonManager::ActionType::LooperCommand) return left.track == right.track;
	return left.lane == right.lane && left.slot == right.slot
		&& (left.type == ButtonManager::ActionType::EffectToggle
			|| strcmp(left.parameter, right.parameter) == 0);
}

void rebuildAssignmentMasks() {
	memset(assignmentMasks, 0, sizeof(assignmentMasks));
	for (uint8_t index = 0; index < storedActionCount; ++index) {
		const ButtonManager::Action& action = actions[index];
		if (action.type == ButtonManager::ActionType::EffectToggle) {
			assignmentMasks[action.button] |= targetBit(action.lane, action.slot);
		}
	}
}

bool saveAssignments() {
	ActionStore store = {};
	store.magic = ActionStoreMagic;
	store.version = ActionStoreVersion;
	store.count = storedActionCount;
	memcpy(store.actions, actions, sizeof(actions));
	if (!preferences.begin("footswitches", false)) return false;
	const bool saved = preferences.putBytes("actions", &store, sizeof(store)) == sizeof(store);
	for (uint8_t button = 0; button < ButtonManager::ButtonCount; ++button) {
		const String maskKey = "b" + String(button) + "m";
		preferences.putUInt(maskKey.c_str(), assignmentMasks[button]);
	}
	preferences.end();
	return saved;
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
		// Missing Preferences keys return their fallback values, which used to
		// fabricate lane 1 / slot N assignments on a fresh install. Only migrate
		// an explicitly stored legacy pair.
		if (!preferences.isKey(laneKey.c_str()) || !preferences.isKey(slotKey.c_str())) continue;
		const int8_t lane = preferences.getChar(laneKey.c_str(), 0);
		const int8_t slot = preferences.getChar(slotKey.c_str(), button);
		if (lane >= 0 && lane < LaneCount && slot >= 0 && slot < SlotCount) {
			assignmentMasks[button] = uint32_t{1} << (lane * SlotCount + slot);
		}
	}

	ActionStore store = {};
	const size_t actionStoreSize = preferences.getBytesLength("actions");
	const bool hasActionStore = actionStoreSize == sizeof(store)
		&& preferences.getBytes("actions", &store, sizeof(store)) == sizeof(store)
		&& store.magic == ActionStoreMagic && store.version == ActionStoreVersion
		&& store.count <= ButtonManager::MaxActions;
	LegacyActionStore legacyStore = {};
	const bool hasLegacyActionStore = actionStoreSize == sizeof(legacyStore)
		&& preferences.getBytes("actions", &legacyStore, sizeof(legacyStore)) == sizeof(legacyStore)
		&& legacyStore.magic == ActionStoreMagic && legacyStore.version == 1
		&& legacyStore.count <= ButtonManager::MaxActions;
	preferences.end();

	if (hasActionStore) {
		for (uint8_t index = 0; index < store.count; ++index) {
			if (validAction(store.actions[index])) actions[storedActionCount++] = store.actions[index];
		}
		rebuildAssignmentMasks();
		return;
	}
	if (hasLegacyActionStore) {
		for (uint8_t index = 0; index < legacyStore.count; ++index) {
			const LegacyAction& legacy = legacyStore.actions[index];
			ButtonManager::Action action = {
				legacy.button, legacy.type, legacy.lane, legacy.slot, -1, ""
			};
			strncpy(action.parameter, legacy.parameter, sizeof(action.parameter) - 1);
			if (validAction(action)) actions[storedActionCount++] = action;
		}
		rebuildAssignmentMasks();
		if (!saveAssignments()) Serial.println("Failed to persist v1 footswitch action migration");
		return;
	}

	for (uint8_t button = 0; button < ButtonManager::ButtonCount; ++button) {
		for (uint8_t lane = 0; lane < LaneCount; ++lane) {
			for (uint8_t slot = 0; slot < SlotCount; ++slot) {
				if ((assignmentMasks[button] & targetBit(lane, slot)) == 0
					|| storedActionCount >= ButtonManager::MaxActions) continue;
				const ButtonManager::Action action = {
					button, ButtonManager::ActionType::EffectToggle,
					static_cast<int8_t>(lane), static_cast<int8_t>(slot), -1, ""
				};
				actions[storedActionCount++] = action;
			}
		}
	}
	if (!saveAssignments()) {
		Serial.println("Failed to persist migrated footswitch actions");
	}
}

void dispatchShort(uint8_t button) {
	if (pendingLearn.active) {
		ButtonManager::Action action = {
			button, pendingLearn.type, pendingLearn.lane, pendingLearn.slot, pendingLearn.track, ""
		};
		strncpy(action.parameter, pendingLearn.parameter, sizeof(action.parameter) - 1);
		pendingLearn.active = false;
		pendingLearn.parameter[0] = '\0';
		if (ButtonManager::addAction(action)) {
			Serial.printf("Footswitch %u assigned %s to lane %d, slot %d\n", button + 1,
				ButtonManager::actionTypeName(action.type), action.lane, action.slot);
			BridgeServer::notifyFootswitchActionAssigned(action);
		}
		return;
	}

	for (uint8_t index = 0; index < storedActionCount; ++index) {
		const ButtonManager::Action& action = actions[index];
		if (action.button != button) continue;
		String command;
		if (action.type == ButtonManager::ActionType::PatchSelect) {
			command = "states 0x" + String(action.parameter + 8);
		} else if (action.type == ButtonManager::ActionType::LooperCommand) {
			command = "looper trigger " + String(action.track);
		} else {
			command = "toggle " + String(action.lane) + " " + String(action.slot);
			if (action.type == ButtonManager::ActionType::EffectToggle) command += " enabled";
			else command += " param " + String(action.parameter);
		}
		const DaisyBridge::Reply reply = DaisyBridge::transactCommand(command);
		Serial.printf("Footswitch %u -> %s: %s\n", button + 1, command.c_str(),
			reply.body.isEmpty() ? "no reply" : reply.body.c_str());
		if (!reply.complete || reply.body.startsWith("ERR")) continue;
		const int valuePosition = reply.body.indexOf('=');
		if (action.type == ButtonManager::ActionType::PatchSelect) {
			const String patchKey = String(action.parameter).substring(0, 8);
			String expressionError;
			if (!ExpressionManager::applyPatchAssignments(patchKey.c_str(), expressionError)) {
				Serial.printf("Failed to apply expression assignments for patch %s: %s\n",
					patchKey.c_str(), expressionError.c_str());
			}
			BridgeServer::notifyPatchSelected(patchKey, String(action.parameter).substring(8, 16));
		} else if (action.type == ButtonManager::ActionType::LooperCommand) {
			continue;
		} else if (action.type == ButtonManager::ActionType::EffectToggle) {
			String enabledValue = valuePosition >= 0
				? reply.body.substring(valuePosition + 1)
				: String();
			enabledValue.trim();
			const bool enabled = enabledValue == "true" || enabledValue == "1" || enabledValue == "on";
			BridgeServer::notifySlotChanged(action.lane, action.slot, enabled);
		} else if (valuePosition >= 0) {
			const float value = reply.body.substring(valuePosition + 1).toFloat();
			BridgeServer::notifyEffectParameterChanged(
				action.lane, action.slot, action.parameter, value);
		}
	}
}

bool dispatchLong(uint8_t button) {
	bool dispatched = false;
	for (uint8_t index = 0; index < storedActionCount; ++index) {
		const ButtonManager::Action& action = actions[index];
		if (action.button != button || action.type != ButtonManager::ActionType::LooperCommand) continue;
		dispatched = true;
		const String command = "looper clear " + String(action.track);
		const DaisyBridge::Reply reply = DaisyBridge::transactCommand(command);
		Serial.printf("Footswitch %u held -> %s: %s\n", button + 1, command.c_str(),
			reply.body.isEmpty() ? "no reply" : reply.body.c_str());
	}
	return dispatched;
}

void dispatchLongPresses(uint32_t now) {
	if (pendingLearn.active) return;
	for (uint8_t button = 0; button < ButtonManager::ButtonCount; ++button) {
		const uint8_t mask = 1u << button;
		if ((stableState & mask) != 0 || longPressDispatched[button]
			|| now - pressedSince[button] < LongPressMs) continue;
		longPressDispatched[button] = dispatchLong(button);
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
		++consecutiveReadErrors;
		if (consecutiveReadErrors >= ConsecutiveFailureDisconnectThreshold) {
			expanderAvailable = false;
			nextExpanderProbeAddress = expanderAddress;
			nextExpanderProbeDelayMs = 0;
			lastExpanderProbeAt = now;
			Serial.printf("MCP23017 lost after %lu consecutive read errors\n",
				static_cast<unsigned long>(consecutiveReadErrors));
		}
		return;
	}
	lastReadFailed = false;
	++successfulReads;
	consecutiveReadErrors = 0;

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
			pressedSince[button] = now;
			longPressDispatched[button] = false;
		} else {
			Serial.printf("Footswitch %u released\n", button + 1);
			if (!longPressDispatched[button]) dispatchShort(button);
			longPressDispatched[button] = false;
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
	lastExpanderProbeAt = millis();
	Serial.println("MCP23017 footswitch discovery scheduled");
}

void update() {
	const uint32_t now = millis();
	if (pendingLearn.active && now - learnStartedAt >= LearnTimeoutMs) {
		pendingLearn.active = false;
		pendingLearn.parameter[0] = '\0';
		BridgeServer::notifyFootswitchLearnCancelled();
	}
	if (!expanderAvailable) {
		if (now - lastExpanderProbeAt < nextExpanderProbeDelayMs) return;
		lastExpanderProbeAt = now;
		const uint8_t candidate = nextExpanderProbeAddress;
		if (nextExpanderProbeAddress == 0x27) {
			nextExpanderProbeAddress = 0x20;
			nextExpanderProbeDelayMs = ExpanderRescanIntervalMs;
		} else {
			++nextExpanderProbeAddress;
			nextExpanderProbeDelayMs = ExpanderProbeIntervalMs;
		}
		initializeExpander(candidate);
		return;
	}
	pollButtons();
	dispatchLongPresses(now);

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
uint32_t successfulReadCount() { return successfulReads; }
uint32_t consecutiveReadErrorCount() { return consecutiveReadErrors; }
uint8_t lastReadErrorCode() { return mostRecentReadErrorCode; }

uint8_t actionCount() { return storedActionCount; }

bool actionAt(uint8_t index, Action& action) {
	if (index >= storedActionCount) return false;
	action = actions[index];
	return true;
}

const char* actionTypeName(ActionType type) {
	if (type == ActionType::ParameterToggle) return "effect_parameter_toggle";
	if (type == ActionType::LooperCommand) return "looper_command";
	if (type == ActionType::PatchSelect) return "patch_select";
	return "effect_enabled_toggle";
}

bool parseActionType(const String& name, ActionType& type) {
	if (name == "effect_enabled_toggle" || name == "effect_toggle") {
		type = ActionType::EffectToggle;
		return true;
	}
	if (name == "effect_parameter_toggle" || name == "parameter_toggle") {
		type = ActionType::ParameterToggle;
		return true;
	}
	if (name == "looper_command") {
		type = ActionType::LooperCommand;
		return true;
	}
	if (name == "patch_select") {
		type = ActionType::PatchSelect;
		return true;
	}
	return false;
}

bool addAction(const Action& action) {
	if (!validAction(action)) return false;
	if (action.type == ActionType::PatchSelect) {
		if (storedActionCount >= MaxActions) {
			bool replacesExisting = false;
			for (uint8_t index = 0; index < storedActionCount; ++index) {
				if (actions[index].button == action.button) replacesExisting = true;
			}
			if (!replacesExisting) return false;
		}
		Action previousActions[MaxActions] = {};
		memcpy(previousActions, actions, sizeof(actions));
		const uint8_t previousCount = storedActionCount;
		uint8_t nextCount = 0;
		for (uint8_t index = 0; index < previousCount; ++index) {
			if (previousActions[index].button == action.button) continue;
			actions[nextCount++] = previousActions[index];
		}
		actions[nextCount++] = action;
		storedActionCount = nextCount;
		memset(actions + storedActionCount, 0,
			sizeof(actions) - storedActionCount * sizeof(Action));
		rebuildAssignmentMasks();
		if (!saveAssignments()) {
			memcpy(actions, previousActions, sizeof(actions));
			storedActionCount = previousCount;
			rebuildAssignmentMasks();
			return false;
		}
		for (uint8_t index = 0; index < previousCount; ++index) {
			const Action& previous = previousActions[index];
			if (previous.button != action.button) continue;
			const bool samePatchRecall = previous.type == ActionType::PatchSelect
				&& strncmp(previous.parameter, action.parameter, 8) == 0
				&& strcmp(previous.parameter, action.parameter) == 0;
			if (!samePatchRecall) BridgeServer::notifyFootswitchActionUnassigned(previous);
		}
		return true;
	}
	for (uint8_t index = 0; index < storedActionCount; ++index) {
		if (!sameAction(actions[index], action)) continue;
		if (action.type != ActionType::PatchSelect
			|| strcmp(actions[index].parameter, action.parameter) == 0) return true;
		const Action previous = actions[index];
		actions[index] = action;
		if (!saveAssignments()) {
			actions[index] = previous;
			return false;
		}
		return true;
	}
	if (storedActionCount >= MaxActions) return false;
	actions[storedActionCount++] = action;
	rebuildAssignmentMasks();
	if (!saveAssignments()) {
		--storedActionCount;
		memset(&actions[storedActionCount], 0, sizeof(Action));
		rebuildAssignmentMasks();
		return false;
	}
	return true;
}

bool removeAction(const Action& action) {
	if (!validAction(action)) return false;
	for (uint8_t index = 0; index < storedActionCount; ++index) {
		if (!sameAction(actions[index], action)) continue;
		const Action removed = actions[index];
		for (uint8_t next = index + 1; next < storedActionCount; ++next) actions[next - 1] = actions[next];
		--storedActionCount;
		memset(&actions[storedActionCount], 0, sizeof(Action));
		rebuildAssignmentMasks();
		if (!saveAssignments()) {
			for (uint8_t previous = storedActionCount; previous > index; --previous) {
				actions[previous] = actions[previous - 1];
			}
			actions[index] = removed;
			++storedActionCount;
			rebuildAssignmentMasks();
			return false;
		}
		return true;
	}
	return true;
}

uint32_t assignmentMask(uint8_t button) {
	return button < ButtonCount ? assignmentMasks[button] : 0;
}

bool isAssigned(uint8_t button, uint8_t lane, uint8_t slot) {
	return button < ButtonCount && validTarget(lane, slot)
		&& (assignmentMasks[button] & targetBit(lane, slot)) != 0;
}

bool addAssignment(uint8_t button, uint8_t lane, uint8_t slot) {
	const Action action = {button, ActionType::EffectToggle,
		static_cast<int8_t>(lane), static_cast<int8_t>(slot), -1, ""};
	return addAction(action);
}

bool removeAssignment(uint8_t button, uint8_t lane, uint8_t slot) {
	const Action action = {button, ActionType::EffectToggle,
		static_cast<int8_t>(lane), static_cast<int8_t>(slot), -1, ""};
	return removeAction(action);
}

bool startLearning(ActionType type, int8_t lane, int8_t slot, const char* parameter, int8_t track) {
	Action action = {0, type, lane, slot, track, ""};
	if (parameter) strncpy(action.parameter, parameter, sizeof(action.parameter) - 1);
	if (!expanderAvailable || !validAction(action)) return false;
	pendingLearn.active = true;
	pendingLearn.type = type;
	pendingLearn.lane = lane;
	pendingLearn.slot = slot;
	pendingLearn.track = track;
	pendingLearn.parameter[0] = '\0';
	strncpy(pendingLearn.parameter, action.parameter, sizeof(pendingLearn.parameter) - 1);
	learnStartedAt = millis();
	return true;
}

void cancelLearning() {
	pendingLearn.active = false;
	pendingLearn.parameter[0] = '\0';
}

LearnTarget learnTarget() {
	return pendingLearn;
}
}

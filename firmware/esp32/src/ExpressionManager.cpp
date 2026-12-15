#include "ExpressionManager.h"

#include <Preferences.h>
#include <cmath>
#include <cstring>

#include "DaisyBridge.h"

namespace {
constexpr uint32_t StoreMagic = 0x45585031;
constexpr uint8_t StoreVersion = 1;
constexpr uint32_t PatchStoreMagic = 0x45505031;
constexpr uint8_t PatchStoreVersion = 1;

struct ExpressionStore {
	uint32_t magic;
	uint8_t version;
	uint8_t count;
	uint16_t reserved;
	ExpressionManager::Calibration calibrations[ExpressionManager::PedalCount];
	ExpressionManager::Assignment assignments[ExpressionManager::MaxAssignments];
};

struct PatchExpressionStore {
	uint32_t magic;
	uint8_t version;
	uint8_t count;
	uint16_t reserved;
	ExpressionManager::Assignment assignments[ExpressionManager::MaxAssignments];
};

ExpressionManager::Calibration defaultCalibration() {
	return {false, 0.0f, 1.0f};
}

Preferences preferences;
Preferences patchPreferences;
ExpressionStore store = {};

bool validAssignment(const ExpressionManager::Assignment& assignment) {
	return assignment.pedal < ExpressionManager::PedalCount
		&& assignment.lane < 4 && assignment.slot < 8
		&& assignment.parameter[0] != '\0'
		&& memchr(assignment.parameter, '\0', sizeof(assignment.parameter)) != nullptr;
}

bool validPatchKey(const char* key) {
	if (!key || strlen(key) != 8) return false;
	for (size_t index = 0; index < 8; ++index) {
		const char value = key[index];
		if (!((value >= '0' && value <= '9') || (value >= 'a' && value <= 'f')
			|| (value >= 'A' && value <= 'F'))) return false;
	}
	return true;
}

bool saveStore() {
	store.magic = StoreMagic;
	store.version = StoreVersion;
	if (!preferences.begin("expressions", false)) return false;
	const bool saved = preferences.putBytes("state", &store, sizeof(store)) == sizeof(store);
	preferences.end();
	return saved;
}

bool sendCommand(const String& command, String& error) {
	const DaisyBridge::Reply reply = DaisyBridge::transactCommand(command);
	if (!reply.complete || reply.body.startsWith("ERR")) {
		error = !reply.complete ? "daisy_unavailable" : "daisy_rejected_expression_config";
		return false;
	}
	return true;
}
}

namespace ExpressionManager {
void begin() {
	memset(&store, 0, sizeof(store));
	store.magic = StoreMagic;
	store.version = StoreVersion;
	for (uint8_t pedal = 0; pedal < PedalCount; ++pedal) {
		store.calibrations[pedal] = defaultCalibration();
	}
	if (!preferences.begin("expressions", true)) return;
	const bool loaded = preferences.getBytesLength("state") == sizeof(store)
		&& preferences.getBytes("state", &store, sizeof(store)) == sizeof(store)
		&& store.magic == StoreMagic && store.version == StoreVersion
		&& store.count <= MaxAssignments;
	preferences.end();
	if (!loaded) {
		memset(&store, 0, sizeof(store));
		store.magic = StoreMagic;
		store.version = StoreVersion;
		for (uint8_t pedal = 0; pedal < PedalCount; ++pedal) {
			store.calibrations[pedal] = defaultCalibration();
		}
		return;
	}
	uint8_t validCount = 0;
	for (uint8_t index = 0; index < store.count; ++index) {
		if (validAssignment(store.assignments[index])) {
			if (validCount != index) store.assignments[validCount] = store.assignments[index];
			++validCount;
		}
	}
	store.count = validCount;
	for (uint8_t pedal = 0; pedal < PedalCount; ++pedal) {
		Calibration& value = store.calibrations[pedal];
		if (!value.configured || !std::isfinite(value.heel) || !std::isfinite(value.toe)
			|| value.heel < 0.0f || value.heel > 1.0f || value.toe < 0.0f
			|| value.toe > 1.0f || fabsf(value.toe - value.heel) < 0.015f) {
			value = defaultCalibration();
		}
	}
}

uint8_t assignmentCount() { return store.count; }

bool assignmentAt(uint8_t index, Assignment& assignment) {
	if (index >= store.count) return false;
	assignment = store.assignments[index];
	return true;
}

Calibration calibration(uint8_t pedal) {
	return pedal < PedalCount ? store.calibrations[pedal] : Calibration{};
}

bool addAssignment(uint8_t pedal, uint8_t lane, uint8_t slot, const char* parameter) {
	if (pedal >= PedalCount || lane >= 4 || slot >= 8 || !parameter
		|| parameter[0] == '\0' || strlen(parameter) >= ParameterNameLength) return false;
	for (uint8_t index = 0; index < store.count; ++index) {
		Assignment& current = store.assignments[index];
		if (current.lane != lane || current.slot != slot || strcmp(current.parameter, parameter) != 0) continue;
		if (current.pedal == pedal) return true;
		const uint8_t previousPedal = current.pedal;
		current.pedal = pedal;
		if (saveStore()) return true;
		current.pedal = previousPedal;
		return false;
	}
	if (store.count >= MaxAssignments) return false;
	Assignment& added = store.assignments[store.count++];
	memset(&added, 0, sizeof(added));
	added.pedal = pedal;
	added.lane = lane;
	added.slot = slot;
	strncpy(added.parameter, parameter, sizeof(added.parameter) - 1);
	if (saveStore()) return true;
	memset(&added, 0, sizeof(added));
	--store.count;
	return false;
}

bool removeAssignment(uint8_t pedal, uint8_t lane, uint8_t slot, const char* parameter) {
	if (pedal >= PedalCount || lane >= 4 || slot >= 8 || !parameter) return false;
	for (uint8_t index = 0; index < store.count; ++index) {
		const Assignment& current = store.assignments[index];
		if (current.pedal != pedal || current.lane != lane || current.slot != slot
			|| strcmp(current.parameter, parameter) != 0) continue;
		const ExpressionStore previous = store;
		for (uint8_t move = index; move + 1 < store.count; ++move) {
			store.assignments[move] = store.assignments[move + 1];
		}
		memset(&store.assignments[--store.count], 0, sizeof(Assignment));
		if (saveStore()) return true;
		store = previous;
		return false;
	}
	// Treat repeated DELETE requests as successful so stale browser state or
	// preset rebuilds cannot interrupt a bulk reassignment.
	return true;
}

bool savePatchAssignments(const char* patchKey, const Assignment* assignments, uint8_t count) {
	if (!validPatchKey(patchKey) || count > MaxAssignments || (count > 0 && !assignments)) return false;
	PatchExpressionStore patch = {};
	patch.magic = PatchStoreMagic;
	patch.version = PatchStoreVersion;
	patch.count = count;
	for (uint8_t index = 0; index < count; ++index) {
		if (!validAssignment(assignments[index])) return false;
		for (uint8_t previous = 0; previous < index; ++previous) {
			const Assignment& left = assignments[previous];
			const Assignment& right = assignments[index];
			if (left.lane == right.lane && left.slot == right.slot
				&& strcmp(left.parameter, right.parameter) == 0) return false;
		}
		patch.assignments[index] = assignments[index];
	}
	if (!patchPreferences.begin("exppatches", false)) return false;
	const bool saved = patchPreferences.putBytes(patchKey, &patch, sizeof(patch)) == sizeof(patch);
	patchPreferences.end();
	return saved;
}

bool removePatchAssignments(const char* patchKey) {
	if (!validPatchKey(patchKey) || !patchPreferences.begin("exppatches", false)) return false;
	const bool removed = patchPreferences.remove(patchKey) || patchPreferences.getBytesLength(patchKey) == 0;
	patchPreferences.end();
	return removed;
}

bool applyPatchAssignments(const char* patchKey, String& error) {
	if (!validPatchKey(patchKey) || !patchPreferences.begin("exppatches", true)) {
		error = "invalid_expression_patch";
		return false;
	}
	PatchExpressionStore patch = {};
	const size_t storedLength = patchPreferences.getBytesLength(patchKey);
	const bool found = storedLength != 0;
	const bool loaded = found && storedLength == sizeof(patch)
		&& patchPreferences.getBytes(patchKey, &patch, sizeof(patch)) == sizeof(patch)
		&& patch.magic == PatchStoreMagic && patch.version == PatchStoreVersion
		&& patch.count <= MaxAssignments;
	patchPreferences.end();
	if (!found) return true;
	if (!loaded) {
		error = "invalid_expression_patch";
		return false;
	}
	for (uint8_t index = 0; index < patch.count; ++index) {
		if (!validAssignment(patch.assignments[index])) {
			error = "invalid_expression_patch";
			return false;
		}
	}
	const ExpressionStore previous = store;
	store.count = patch.count;
	for (uint8_t index = 0; index < patch.count; ++index) store.assignments[index] = patch.assignments[index];
	for (uint8_t index = patch.count; index < MaxAssignments; ++index) memset(&store.assignments[index], 0, sizeof(Assignment));
	if (!saveStore()) {
		store = previous;
		error = "expression_configuration_not_saved";
		return false;
	}
	return syncToDaisy(error);
}

bool setCalibration(uint8_t pedal, float heel, float toe) {
	if (pedal >= PedalCount || !std::isfinite(heel) || !std::isfinite(toe)
		|| heel < 0.0f || heel > 1.0f || toe < 0.0f || toe > 1.0f
		|| fabsf(toe - heel) < 0.015f) return false;
	const Calibration previous = store.calibrations[pedal];
	store.calibrations[pedal] = {true, heel, toe};
	if (saveStore()) return true;
	store.calibrations[pedal] = previous;
	return false;
}

bool clearCalibration(uint8_t pedal) {
	if (pedal >= PedalCount) return false;
	const Calibration previous = store.calibrations[pedal];
	store.calibrations[pedal] = defaultCalibration();
	if (saveStore()) return true;
	store.calibrations[pedal] = previous;
	return false;
}

bool syncToDaisy(String& error) {
	if (!sendCommand("expression reset", error)) return false;
	for (uint8_t pedal = 0; pedal < PedalCount; ++pedal) {
		const Calibration& value = store.calibrations[pedal];
		if (!value.configured) continue;
		String command = "expression calibrate " + String(pedal) + " "
			+ String(value.heel, 6) + " " + String(value.toe, 6);
		if (!sendCommand(command, error)) return false;
	}
	for (uint8_t index = 0; index < store.count; ++index) {
		const Assignment& assignment = store.assignments[index];
		String command = "expression assign " + String(assignment.pedal) + " "
			+ String(assignment.lane) + " " + String(assignment.slot) + " "
			+ String(assignment.parameter);
		const DaisyBridge::Reply reply = DaisyBridge::transactCommand(command);
		if (!reply.complete) {
			error = "daisy_unavailable";
			return false;
		}
		// Saved parameter targets may temporarily be absent while a preset is
		// being rebuilt. Keep them in NVS and let a later sync attach them once
		// that effect is present again.
		if (reply.body.startsWith("ERR invalid expression assignment")) continue;
		if (reply.body.startsWith("ERR")) {
			error = "daisy_rejected_expression_config";
			return false;
		}
	}
	return true;
}
}

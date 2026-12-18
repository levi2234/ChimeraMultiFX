#include "BridgeServer.h"

#include <ArduinoJson.h>
#include <LittleFS.h>
#include <WiFi.h>
#include "ButtonManager.h"
#include "DaisyBridge.h"
#include "ExpressionManager.h"
#include "StorageManager.h"

#include <cmath>
#include <cstdlib>

#ifndef CHIMERA_FIRMWARE_VERSION
#define CHIMERA_FIRMWARE_VERSION "0.1.0"
#endif

namespace {
constexpr uint32_t Esp32RestartDelayMs = 350;
constexpr size_t MaxPresetPatches = 64;
WebServer* server = nullptr;
WebSocketsServer* webSocket = nullptr;
bool esp32RestartPending = false;
uint32_t esp32RestartRequestedMs = 0;

void sendCorsHeaders() {
	server->sendHeader("Access-Control-Allow-Origin", "*");
	server->sendHeader("Access-Control-Allow-Methods", "GET, POST, DELETE, OPTIONS");
	server->sendHeader("Access-Control-Allow-Headers", "Content-Type");
}

bool requestedPins(uint8_t& rxPin, uint8_t& txPin) {
	rxPin = DaisyBridge::DefaultRxPin;
	txPin = DaisyBridge::DefaultTxPin;

	if (server->hasArg("rx")) {
		const int value = server->arg("rx").toInt();
		if (value < 0 || value > 39) {
			server->send(400, "application/json", "{\"error\":\"invalid_rx_pin\"}");
			return false;
		}
		rxPin = static_cast<uint8_t>(value);
	}
	if (server->hasArg("tx")) {
		const int value = server->arg("tx").toInt();
		if (value < 0 || value > 39) {
			server->send(400, "application/json", "{\"error\":\"invalid_tx_pin\"}");
			return false;
		}
		txPin = static_cast<uint8_t>(value);
	}
	return true;
}

bool requestedGpio(uint8_t& pin) {
	if (!server->hasArg("pin")) {
		server->send(400, "application/json", "{\"error\":\"missing_pin\"}");
		return false;
	}
	const int value = server->arg("pin").toInt();
	if (value < 0 || value > 39) {
		server->send(400, "application/json", "{\"error\":\"invalid_pin\"}");
		return false;
	}
	pin = static_cast<uint8_t>(value);
	return true;
}

void handleRoot() {
	sendCorsHeaders();
	server->sendHeader("Cache-Control", "no-store");
	File index = LittleFS.open("/index.html", "r");
	if (!index) {
		server->send(503, "text/plain", "UI not installed. Run: pio run --target uploadfs\n");
		return;
	}
	server->streamFile(index, "text/html");
	index.close();
}

void handleHealth() {
	sendCorsHeaders();
	const DaisyBridge::Stats stats = DaisyBridge::stats();
	const String response = "{\"ok\":true,\"uart_started\":"
		+ String(stats.uartStarted ? "true" : "false")
		+ ",\"uart_backoff_active\":" + String(stats.uartBackoffActive ? "true" : "false")
		+ ",\"uart_backoff_remaining_ms\":" + String(stats.uartBackoffRemainingMs)
		+ ",\"commands\":" + String(stats.commandCount)
		+ ",\"tx_bytes\":" + String(stats.txByteCount)
		+ ",\"replies\":" + String(stats.replyCount)
		+ ",\"timeouts\":" + String(stats.timeoutCount)
		+ ",\"recoveries\":" + String(stats.recoveryCount) + "}";
	server->send(200, "application/json", response);
}

void handleSystemStatus() {
	sendCorsHeaders();
	server->sendHeader("Cache-Control", "no-store");
	const DaisyBridge::Stats stats = DaisyBridge::stats();
	const bool wifiConnected = WiFi.status() == WL_CONNECTED;
	const size_t storageTotal = LittleFS.totalBytes();
	const size_t storageUsed = LittleFS.usedBytes();
	const StorageManager::Status sd = StorageManager::status();
	const DaisyBridge::Reply daisyStorageReply = DaisyBridge::transactCommand("storage");
	String daisyStorage = daisyStorageReply.body;
	daisyStorage.trim();
	if (!daisyStorageReply.complete || !daisyStorage.startsWith("{")) {
		daisyStorage = "{\"mounted\":false,\"readable\":false,\"writable\":false,\"filesystem\":\"unknown\",\"total_bytes\":0,\"used_bytes\":0,\"roles\":[\"samples\",\"loops\",\"impulse_responses\"],\"last_error\":\"status_unavailable\"}";
	}
	const String response = "{\"api_version\":1,\"schema_version\":2"
		",\"device_name\":\"Chimera MultiFX\""
		",\"firmware_version\":\"" CHIMERA_FIRMWARE_VERSION "\""
		",\"build\":\"" __DATE__ " " __TIME__ "\""
		",\"uptime_ms\":" + String(millis())
		+ ",\"free_heap_bytes\":" + String(ESP.getFreeHeap())
		+ ",\"wifi\":{\"connected\":" + String(wifiConnected ? "true" : "false")
		+ ",\"ip\":\"" + (wifiConnected ? WiFi.localIP().toString() : String()) + "\""
		+ ",\"rssi_dbm\":" + String(wifiConnected ? WiFi.RSSI() : 0) + "}"
		+ ",\"storage\":{\"littlefs\":{\"mounted\":" + String(storageTotal > 0 ? "true" : "false")
		+ ",\"readable\":true,\"writable\":true,\"filesystem\":\"littlefs\",\"total_bytes\":" + String(storageTotal)
		+ ",\"used_bytes\":" + String(storageUsed)
		+ ",\"roles\":[\"web_ui\"]}"
		+ ",\"esp32_sd\":{\"mounted\":" + String(sd.mounted ? "true" : "false")
		+ ",\"readable\":" + String(sd.readable ? "true" : "false")
		+ ",\"writable\":" + String(sd.writable ? "true" : "false")
		+ ",\"filesystem\":\"" + sd.filesystem + "\""
		+ ",\"total_bytes\":" + String(sd.totalBytes)
		+ ",\"used_bytes\":" + String(sd.usedBytes)
		+ ",\"roles\":[\"presets\",\"backups\",\"logs\",\"managed_assets\"]"
		+ ",\"last_error\":\"" + sd.lastError + "\"}"
		+ ",\"daisy_sd\":" + daisyStorage + "}"
		+ ",\"bridge\":{\"uart_started\":" + String(stats.uartStarted ? "true" : "false")
		+ ",\"uart_backoff_active\":" + String(stats.uartBackoffActive ? "true" : "false")
		+ ",\"commands\":" + String(stats.commandCount)
		+ ",\"replies\":" + String(stats.replyCount)
		+ ",\"timeouts\":" + String(stats.timeoutCount)
		+ ",\"recoveries\":" + String(stats.recoveryCount) + "}}";
	server->send(200, "application/json", response);
}

void handleDaisyRestartV1() {
	sendCorsHeaders();
	DaisyBridge::sendReset();
	server->send(202, "application/json", "{\"accepted\":true,\"target\":\"daisy\"}");
}

void handleEsp32RestartV1() {
	sendCorsHeaders();
	esp32RestartPending = true;
	esp32RestartRequestedMs = millis();
	server->send(202, "application/json", "{\"accepted\":true,\"target\":\"esp32\"}");
}

void handleBridgePins() {
	sendCorsHeaders();
	const String response = "{\"uart\":2,\"rx_pin\":" + String(DaisyBridge::DefaultRxPin)
		+ ",\"tx_pin\":" + String(DaisyBridge::DefaultTxPin)
		+ ",\"baud\":" + String(DaisyBridge::Baud) + "}";
	server->send(200, "application/json", response);
}

void handleGpioRead() {
	sendCorsHeaders();
	uint8_t pin;
	if (!requestedGpio(pin)) return;

	DaisyBridge::stopUart();
	pinMode(pin, INPUT_PULLDOWN);
	delay(1);
	const int value = digitalRead(pin);
	DaisyBridge::configureUart(DaisyBridge::DefaultRxPin, DaisyBridge::DefaultTxPin);
	server->send(200, "application/json",
		"{\"pin\":" + String(pin) + ",\"value\":" + String(value) + "}");
}

void handleGpioWrite() {
	sendCorsHeaders();
	uint8_t pin;
	if (!requestedGpio(pin)) return;
	if (!server->hasArg("value")) {
		server->send(400, "application/json", "{\"error\":\"missing_value\"}");
		return;
	}

	const bool value = server->arg("value").toInt() != 0;
	DaisyBridge::stopUart();
	pinMode(pin, OUTPUT);
	digitalWrite(pin, value ? HIGH : LOW);
	DaisyBridge::configureUart(DaisyBridge::DefaultRxPin, DaisyBridge::DefaultTxPin);
	server->send(200, "application/json",
		"{\"pin\":" + String(pin) + ",\"value\":" + String(value ? 1 : 0) + "}");
}

void handleUartLoopback() {
	sendCorsHeaders();
	uint8_t rxPin;
	uint8_t txPin;
	if (!requestedPins(rxPin, txPin)) {
		return;
	}

	const DaisyBridge::Reply reply = DaisyBridge::testLoopback(rxPin, txPin);

	if (reply.complete && reply.body == "LOOPBACK_TEST") {
		server->send(200, "text/plain", "OK uart2 loopback");
	} else {
		server->send(500, "text/plain", "FAIL loopback expected 'LOOPBACK_TEST' but got '" + reply.body + "'");
	}
}

void handleBridgeSelfTest() {
	sendCorsHeaders();
	uint8_t rxPin;
	uint8_t txPin;
	if (!requestedPins(rxPin, txPin)) {
		return;
	}

	DaisyBridge::configureUart(rxPin, txPin);
	const DaisyBridge::Reply reply = DaisyBridge::transactCommand("ping");
	DaisyBridge::configureUart(DaisyBridge::DefaultRxPin, DaisyBridge::DefaultTxPin);

	if (reply.complete && reply.body.startsWith("PONG")) {
		server->send(200, "text/plain", reply.body);
	} else if (reply.body.isEmpty()) {
		server->send(504, "text/plain", "daisy_timeout");
	} else if (!reply.complete) {
		server->send(504, "text/plain", "daisy_incomplete_response");
	} else {
		server->send(502, "text/plain", "unexpected: " + reply.body);
	}
}

void handleDaisyReset() {
	sendCorsHeaders();
	DaisyBridge::sendReset();
	server->send(202, "text/plain", "daisy reset requested");
}

void handleFootswitchesGet() {
	sendCorsHeaders();
	server->sendHeader("Cache-Control", "no-store");
	if (server->arg("live") == "1") {
		String response = "{\"available\":" + String(ButtonManager::available() ? "true" : "false")
			+ ",\"address\":" + String(ButtonManager::address())
			+ ",\"pressedMask\":" + String(ButtonManager::pressedMask())
			+ ",\"rawPressedMask\":" + String(ButtonManager::rawPressedMask())
			+ ",\"readErrors\":" + String(ButtonManager::readErrorCount())
			+ ",\"successfulReads\":" + String(ButtonManager::successfulReadCount())
			+ ",\"consecutiveErrors\":" + String(ButtonManager::consecutiveReadErrorCount())
			+ ",\"lastErrorCode\":" + String(ButtonManager::lastReadErrorCode()) + "}";
		server->send(200, "application/json", response);
		return;
	}
	const ButtonManager::LearnTarget learn = ButtonManager::learnTarget();
	String response = "{\"available\":" + String(ButtonManager::available() ? "true" : "false")
		+ ",\"address\":" + String(ButtonManager::address())
		+ ",\"pressedMask\":" + String(ButtonManager::pressedMask())
		+ ",\"rawPressedMask\":" + String(ButtonManager::rawPressedMask())
		+ ",\"readErrors\":" + String(ButtonManager::readErrorCount())
		+ ",\"learning\":{\"active\":" + String(learn.active ? "true" : "false")
		+ ",\"type\":\"" + ButtonManager::actionTypeName(learn.type) + "\"";
	if (learn.type == ButtonManager::ActionType::LooperCommand) {
		response += ",\"track\":" + String(learn.track);
	} else if (learn.type == ButtonManager::ActionType::PatchSelect) {
		response += ",\"patchKey\":\"" + String(learn.parameter).substring(0, 8)
			+ "\",\"mask\":\"" + String(learn.parameter).substring(8, 16) + "\"";
	} else {
		response += ",\"lane\":" + String(learn.lane) + ",\"slot\":" + String(learn.slot);
	}
	response += ",\"parameter\":\"" + String(learn.parameter) + "\"}"
		+ ",\"actions\":[";
	bool firstAction = true;
	for (uint8_t index = 0; index < ButtonManager::actionCount(); ++index) {
		ButtonManager::Action action;
		if (!ButtonManager::actionAt(index, action)) continue;
		if (!firstAction) response += ',';
		firstAction = false;
		response += "{\"button\":" + String(action.button) + ",\"type\":\""
			+ ButtonManager::actionTypeName(action.type) + "\"";
		if (action.type == ButtonManager::ActionType::LooperCommand) {
			response += ",\"track\":" + String(action.track);
		} else if (action.type == ButtonManager::ActionType::PatchSelect) {
			response += ",\"patchKey\":\"" + String(action.parameter).substring(0, 8)
				+ "\",\"mask\":\"" + String(action.parameter).substring(8, 16) + "\"";
		} else {
			response += ",\"lane\":" + String(action.lane) + ",\"slot\":" + String(action.slot);
		}
		if (action.type == ButtonManager::ActionType::ParameterToggle) {
			response += ",\"parameter\":\"" + String(action.parameter) + "\"";
		}
		response += '}';
	}
	response += "],\"assignments\":[";
	bool firstAssignment = true;
	for (uint8_t button = 0; button < ButtonManager::ButtonCount; ++button) {
		const uint32_t mask = ButtonManager::assignmentMask(button);
		for (uint8_t lane = 0; lane < 4; ++lane) {
			for (uint8_t slot = 0; slot < 8; ++slot) {
				if ((mask & (uint32_t{1} << (lane * 8 + slot))) == 0) continue;
				if (!firstAssignment) response += ',';
				firstAssignment = false;
				response += "{\"button\":" + String(button) + ",\"lane\":" + String(lane)
					+ ",\"slot\":" + String(slot) + "}";
			}
		}
	}
	response += "]}";
	server->send(200, "application/json", response);
}

bool parseFootswitchNumber(const char* name, int maximum, int& result) {
	if (!server->hasArg(name)) return false;
	const String value = server->arg(name);
	if (value.isEmpty()) return false;
	for (size_t index = 0; index < value.length(); ++index) {
		if (!isDigit(value[index])) return false;
	}
	const long parsed = value.toInt();
	if (parsed < 0 || parsed > maximum) return false;
	result = static_cast<int>(parsed);
	return true;
}

bool isHexadecimal(const char* value, size_t expectedLength) {
	if (!value || strlen(value) != expectedLength) return false;
	for (size_t index = 0; index < expectedLength; ++index) {
		const char digit = value[index];
		if (!((digit >= '0' && digit <= '9') || (digit >= 'a' && digit <= 'f')
			|| (digit >= 'A' && digit <= 'F'))) return false;
	}
	return true;
}

bool copyActionParameter(ButtonManager::ActionType type, ButtonManager::Action& action) {
	if (type == ButtonManager::ActionType::PatchSelect) {
		if (!server->hasArg("patch_key") || !server->hasArg("mask")) return false;
		String patchKey = server->arg("patch_key");
		String mask = server->arg("mask");
		if (!isHexadecimal(patchKey.c_str(), 8) || !isHexadecimal(mask.c_str(), 8)) return false;
		patchKey.toLowerCase();
		mask.toLowerCase();
		const String encoded = patchKey + mask;
		encoded.toCharArray(action.parameter, sizeof(action.parameter));
		return true;
	}
	if (type != ButtonManager::ActionType::ParameterToggle) return true;
	if (!server->hasArg("parameter")) return false;
	const String parameter = server->arg("parameter");
	if (parameter.isEmpty() || parameter.length() >= sizeof(action.parameter)) return false;
	for (size_t index = 0; index < parameter.length(); ++index) {
		if (!isAlphaNumeric(parameter[index]) && parameter[index] != '_') return false;
	}
	parameter.toCharArray(action.parameter, sizeof(action.parameter));
	return true;
}

bool validateActionTarget(const ButtonManager::Action& action) {
	String command;
	if (action.type == ButtonManager::ActionType::PatchSelect) return true;
	if (action.type == ButtonManager::ActionType::LooperCommand) {
		command = "looper status";
	} else {
		command = "validate " + String(action.lane) + " " + String(action.slot);
		if (action.type == ButtonManager::ActionType::EffectToggle) command += " enabled";
		else command += " param " + String(action.parameter);
	}
	const DaisyBridge::Reply reply = DaisyBridge::transactCommand(command);
	if (!reply.complete) {
		server->send(503, "application/json", "{\"error\":\"daisy_unavailable\"}");
		return false;
	}
	if (reply.body.startsWith("ERR")) {
		server->send(400, "application/json", "{\"error\":\"invalid_action_target\"}");
		return false;
	}
	return true;
}

void handleFootswitchesAssign() {
	sendCorsHeaders();
	if (!server->hasArg("button")) {
		server->send(400, "application/json", "{\"error\":\"missing_assignment_parameter\"}");
		return;
	}
	int button;
	if (!parseFootswitchNumber("button", ButtonManager::ButtonCount - 1, button)) {
		server->send(400, "application/json", "{\"error\":\"invalid_assignment_parameter\"}");
		return;
	}
	ButtonManager::ActionType type = ButtonManager::ActionType::EffectToggle;
	if (server->hasArg("type") && !ButtonManager::parseActionType(server->arg("type"), type)) {
		server->send(400, "application/json", "{\"error\":\"invalid_action_type\"}");
		return;
	}
	int lane = -1;
	int slot = -1;
	int track = -1;
	const bool validTarget = type == ButtonManager::ActionType::LooperCommand
		? parseFootswitchNumber("track", 2, track)
		: type == ButtonManager::ActionType::PatchSelect
			? true
			: parseFootswitchNumber("lane", 3, lane) && parseFootswitchNumber("slot", 7, slot);
	if (!validTarget) {
		server->send(400, "application/json", "{\"error\":\"invalid_assignment_parameter\"}");
		return;
	}
	ButtonManager::Action action = {
		static_cast<uint8_t>(button), type, static_cast<int8_t>(lane), static_cast<int8_t>(slot),
		static_cast<int8_t>(track), ""
	};
	if (!copyActionParameter(type, action)) {
		server->send(400, "application/json", "{\"error\":\"invalid_action_parameter\"}");
		return;
	}
	if (!validateActionTarget(action)) return;
	if (!ButtonManager::addAction(action)) {
		server->send(400, "application/json", "{\"error\":\"invalid_assignment\"}");
		return;
	}
	BridgeServer::notifyFootswitchActionAssigned(action);
	server->send(200, "application/json", "{\"saved\":true}");
}

void handleFootswitchesUnassign() {
	sendCorsHeaders();
	if (!server->hasArg("button")) {
		server->send(400, "application/json", "{\"error\":\"missing_assignment_parameter\"}");
		return;
	}
	int button;
	if (!parseFootswitchNumber("button", ButtonManager::ButtonCount - 1, button)) {
		server->send(400, "application/json", "{\"error\":\"invalid_assignment_parameter\"}");
		return;
	}
	ButtonManager::ActionType type = ButtonManager::ActionType::EffectToggle;
	if (server->hasArg("type") && !ButtonManager::parseActionType(server->arg("type"), type)) {
		server->send(400, "application/json", "{\"error\":\"invalid_action_type\"}");
		return;
	}
	int lane = -1;
	int slot = -1;
	int track = -1;
	const bool validTarget = type == ButtonManager::ActionType::LooperCommand
		? parseFootswitchNumber("track", 2, track)
		: type == ButtonManager::ActionType::PatchSelect
			? true
			: parseFootswitchNumber("lane", 3, lane) && parseFootswitchNumber("slot", 7, slot);
	if (!validTarget) {
		server->send(400, "application/json", "{\"error\":\"invalid_assignment_parameter\"}");
		return;
	}
	ButtonManager::Action action = {
		static_cast<uint8_t>(button), type, static_cast<int8_t>(lane), static_cast<int8_t>(slot),
		static_cast<int8_t>(track), ""
	};
	if (!copyActionParameter(type, action)) {
		server->send(400, "application/json", "{\"error\":\"invalid_action_parameter\"}");
		return;
	}
	if (!ButtonManager::removeAction(action)) {
		server->send(400, "application/json", "{\"error\":\"invalid_assignment\"}");
		return;
	}
	BridgeServer::notifyFootswitchActionUnassigned(action);
	server->send(200, "application/json", "{\"saved\":true}");
}

void handleFootswitchLearnStart() {
	sendCorsHeaders();
	ButtonManager::ActionType type = ButtonManager::ActionType::EffectToggle;
	if (server->hasArg("type") && !ButtonManager::parseActionType(server->arg("type"), type)) {
		server->send(400, "application/json", "{\"error\":\"invalid_action_type\"}");
		return;
	}
	int lane = -1;
	int slot = -1;
	int track = -1;
	const bool validTarget = type == ButtonManager::ActionType::LooperCommand
		? parseFootswitchNumber("track", 2, track)
		: type == ButtonManager::ActionType::PatchSelect
			? true
			: parseFootswitchNumber("lane", 3, lane) && parseFootswitchNumber("slot", 7, slot);
	if (!validTarget) {
		server->send(400, "application/json", "{\"error\":\"invalid_learn_parameter\"}");
		return;
	}
	ButtonManager::Action action = {
		0, type, static_cast<int8_t>(lane), static_cast<int8_t>(slot), static_cast<int8_t>(track), ""
	};
	if (!copyActionParameter(type, action)) {
		server->send(400, "application/json", "{\"error\":\"invalid_action_parameter\"}");
		return;
	}
	if (!ButtonManager::available()) {
		server->send(503, "application/json", "{\"error\":\"footswitch_hardware_offline\"}");
		return;
	}
	if (!validateActionTarget(action)) return;
	if (!ButtonManager::startLearning(type, lane, slot, action.parameter, track)) {
		server->send(400, "application/json", "{\"error\":\"invalid_learn_target\"}");
		return;
	}
	BridgeServer::notifyFootswitchActionLearnStarted(ButtonManager::learnTarget());
	server->send(202, "application/json", "{\"learning\":true}");
}

void handleFootswitchLearnCancel() {
	sendCorsHeaders();
	const bool wasLearning = ButtonManager::learnTarget().active;
	ButtonManager::cancelLearning();
	if (wasLearning) BridgeServer::notifyFootswitchLearnCancelled();
	server->send(200, "application/json", "{\"learning\":false}");
}

String expressionStateJson() {
	String response = "{\"available\":true,\"calibrations\":[";
	for (uint8_t pedal = 0; pedal < ExpressionManager::PedalCount; ++pedal) {
		if (pedal > 0) response += ',';
		const ExpressionManager::Calibration calibration = ExpressionManager::calibration(pedal);
		response += "{\"pedal\":" + String(pedal) + ",\"configured\":"
			+ String(calibration.configured ? "true" : "false") + ",\"heel\":"
			+ String(calibration.heel, 6) + ",\"toe\":" + String(calibration.toe, 6) + "}";
	}
	response += "],\"assignments\":[";
	for (uint8_t index = 0; index < ExpressionManager::assignmentCount(); ++index) {
		ExpressionManager::Assignment assignment;
		if (!ExpressionManager::assignmentAt(index, assignment)) continue;
		if (index > 0) response += ',';
		response += "{\"pedal\":" + String(assignment.pedal) + ",\"lane\":"
			+ String(assignment.lane) + ",\"slot\":" + String(assignment.slot)
			+ ",\"parameter\":\"" + String(assignment.parameter) + "\"}";
	}
	response += "]}";
	return response;
}

bool parseExpressionFloat(const char* name, float& value) {
	if (!server->hasArg(name)) return false;
	const String text = server->arg(name);
	if (text.isEmpty()) return false;
	char* end = nullptr;
	value = strtof(text.c_str(), &end);
	return end && *end == '\0' && std::isfinite(value) && value >= 0.0f && value <= 1.0f;
}

bool parseExpressionTarget(uint8_t& pedal, uint8_t& lane, uint8_t& slot, String& parameter) {
	int parsedPedal;
	int parsedLane;
	int parsedSlot;
	if (!parseFootswitchNumber("pedal", ExpressionManager::PedalCount - 1, parsedPedal)
		|| !parseFootswitchNumber("lane", 3, parsedLane)
		|| !parseFootswitchNumber("slot", 7, parsedSlot)
		|| !server->hasArg("parameter")) return false;
	parameter = server->arg("parameter");
	if (parameter.isEmpty() || parameter.length() >= ExpressionManager::ParameterNameLength) return false;
	for (size_t index = 0; index < parameter.length(); ++index) {
		if (!isAlphaNumeric(parameter[index]) && parameter[index] != '_') return false;
	}
	pedal = static_cast<uint8_t>(parsedPedal);
	lane = static_cast<uint8_t>(parsedLane);
	slot = static_cast<uint8_t>(parsedSlot);
	return true;
}

void handleExpressionsGet() {
	sendCorsHeaders();
	server->sendHeader("Cache-Control", "no-store");
	server->send(200, "application/json", expressionStateJson());
}

void handleExpressionsSync() {
	sendCorsHeaders();
	String error;
	if (!ExpressionManager::syncToDaisy(error)) {
		const int status = error == "daisy_unavailable" ? 503 : 502;
		server->send(status, "application/json", "{\"error\":\"" + error + "\"}");
		return;
	}
	server->send(200, "application/json", expressionStateJson());
}

void handleExpressionAssignment(bool assign) {
	sendCorsHeaders();
	uint8_t pedal;
	uint8_t lane;
	uint8_t slot;
	String parameter;
	if (!parseExpressionTarget(pedal, lane, slot, parameter)) {
		server->send(400, "application/json", "{\"error\":\"invalid_expression_target\"}");
		return;
	}
	String command = String("expression ") + (assign ? "assign " : "unassign ")
		+ String(pedal) + " " + String(lane) + " " + String(slot) + " " + parameter;
	DaisyBridge::Reply reply = DaisyBridge::transactCommand(command);
	if (!reply.complete || reply.body.startsWith("ERR")) {
		server->send(reply.complete ? 400 : 503, "application/json",
			"{\"error\":\"invalid_expression_target\"}");
		return;
	}
	const bool stored = assign
		? ExpressionManager::addAssignment(pedal, lane, slot, parameter.c_str())
		: ExpressionManager::removeAssignment(pedal, lane, slot, parameter.c_str());
	if (!stored) {
		String ignored;
		ExpressionManager::syncToDaisy(ignored);
		server->send(400, "application/json", "{\"error\":\"expression_assignment_not_saved\"}");
		return;
	}
	server->send(200, "application/json", expressionStateJson());
}

bool parseExpressionPatchAssignments(const String& body, String& patchKey,
		ExpressionManager::Assignment (&assignments)[ExpressionManager::MaxAssignments], uint8_t& count) {
	patchKey = server->arg("patch_key");
	patchKey.toLowerCase();
	if (!isHexadecimal(patchKey.c_str(), 8) || body.isEmpty()) return false;
	JsonDocument document;
	if (deserializeJson(document, body)) return false;
	JsonObjectConst root = document.as<JsonObjectConst>();
	if (root.isNull() || !root["assignments"].is<JsonArrayConst>()) return false;
	JsonArrayConst values = root["assignments"].as<JsonArrayConst>();
	if (values.size() > ExpressionManager::MaxAssignments) return false;
	count = static_cast<uint8_t>(values.size());
	for (uint8_t index = 0; index < count; ++index) {
		JsonObjectConst value = values[index];
		if (!value["pedal"].is<int>() || !value["lane"].is<int>() || !value["slot"].is<int>()
			|| !value["parameter"].is<const char*>()) return false;
		const int pedal = value["pedal"];
		const int lane = value["lane"];
		const int slot = value["slot"];
		const char* parameter = value["parameter"];
		const size_t length = strlen(parameter);
		if (pedal < 0 || pedal >= ExpressionManager::PedalCount || lane < 0 || lane >= 4
			|| slot < 0 || slot >= 8 || length == 0 || length >= ExpressionManager::ParameterNameLength) return false;
		for (size_t character = 0; character < length; ++character) {
			if (!isAlphaNumeric(parameter[character]) && parameter[character] != '_') return false;
		}
		for (uint8_t previous = 0; previous < index; ++previous) {
			if (assignments[previous].lane == lane && assignments[previous].slot == slot
				&& strcmp(assignments[previous].parameter, parameter) == 0) return false;
		}
		assignments[index].pedal = static_cast<uint8_t>(pedal);
		assignments[index].lane = static_cast<uint8_t>(lane);
		assignments[index].slot = static_cast<uint8_t>(slot);
		strncpy(assignments[index].parameter, parameter, sizeof(assignments[index].parameter) - 1);
	}
	return true;
}

void handleExpressionPatchSave() {
	sendCorsHeaders();
	ExpressionManager::Assignment assignments[ExpressionManager::MaxAssignments] = {};
	uint8_t count = 0;
	String patchKey;
	if (!parseExpressionPatchAssignments(server->arg("plain"), patchKey, assignments, count)) {
		server->send(400, "application/json", "{\"error\":\"invalid_expression_patch\"}");
		return;
	}
	if (!ExpressionManager::savePatchAssignments(patchKey.c_str(), assignments, count)) {
		server->send(503, "application/json", "{\"error\":\"expression_patch_not_saved\"}");
		return;
	}
	server->send(200, "application/json", "{\"saved\":true}");
}

void handleExpressionPatchDelete() {
	sendCorsHeaders();
	String patchKey = server->arg("patch_key");
	patchKey.toLowerCase();
	if (!isHexadecimal(patchKey.c_str(), 8)) {
		server->send(400, "application/json", "{\"error\":\"invalid_expression_patch\"}");
		return;
	}
	if (!ExpressionManager::removePatchAssignments(patchKey.c_str())) {
		server->send(503, "application/json", "{\"error\":\"expression_patch_not_removed\"}");
		return;
	}
	server->send(200, "application/json", "{\"removed\":true}");
}

void handleExpressionCalibration(bool calibrate) {
	sendCorsHeaders();
	int pedalValue;
	if (!parseFootswitchNumber("pedal", ExpressionManager::PedalCount - 1, pedalValue)) {
		server->send(400, "application/json", "{\"error\":\"invalid_expression_pedal\"}");
		return;
	}
	const uint8_t pedal = static_cast<uint8_t>(pedalValue);
	String command;
	float heel = 0.0f;
	float toe = 1.0f;
	if (calibrate) {
		if (!parseExpressionFloat("heel", heel) || !parseExpressionFloat("toe", toe)
			|| fabsf(toe - heel) < 0.015f) {
			server->send(400, "application/json", "{\"error\":\"invalid_expression_calibration\"}");
			return;
		}
		command = "expression calibrate " + String(pedal) + " " + String(heel, 6) + " " + String(toe, 6);
	} else {
		command = "expression clearcal " + String(pedal);
	}
	const DaisyBridge::Reply reply = DaisyBridge::transactCommand(command);
	if (!reply.complete || reply.body.startsWith("ERR")) {
		server->send(reply.complete ? 400 : 503, "application/json", "{\"error\":\"expression_calibration_failed\"}");
		return;
	}
	const bool stored = calibrate
		? ExpressionManager::setCalibration(pedal, heel, toe)
		: ExpressionManager::clearCalibration(pedal);
	if (!stored) {
		String ignored;
		ExpressionManager::syncToDaisy(ignored);
		server->send(500, "application/json", "{\"error\":\"expression_calibration_not_saved\"}");
		return;
	}
	server->send(200, "application/json", expressionStateJson());
}

void handlePresetsGet() {
	sendCorsHeaders();
	server->sendHeader("Cache-Control", "no-store");
	String response;
	String error;
	if (server->hasArg("id")) {
		if (StorageManager::readPreset(server->arg("id"), response, error)) {
			server->send(200, "application/json", response);
			return;
		}
	} else if (StorageManager::listPresets(response, error)) {
		server->send(200, "application/json", response);
		return;
	}
	const int status = error == "preset_not_found" ? 404
		: error == "invalid_preset_id" ? 400 : 503;
	server->send(status, "application/json", "{\"error\":\"" + error + "\"}");
}

bool validPresetDocument(const String& body, const String& requestedId) {
	if (body.isEmpty() || body.length() > 32768) return false;
	JsonDocument document;
	if (deserializeJson(document, body)) return false;
	JsonObjectConst root = document.as<JsonObjectConst>();
	if (root.isNull() || !root["schema_version"].is<int>() || !root["id"].is<const char*>()
		|| !root["name"].is<const char*>() || !root["tempo_bpm"].is<float>()
		|| !root["lanes"].is<JsonArrayConst>()) return false;
	const int schemaVersion = root["schema_version"];
	const char* id = root["id"];
	const char* name = root["name"];
	const float tempo = root["tempo_bpm"];
	if ((schemaVersion != 1 && schemaVersion != 2) || requestedId != id
		|| strlen(name) == 0 || strlen(name) > 64 || tempo < 30.0f || tempo > 300.0f) return false;

	JsonArrayConst lanes = root["lanes"].as<JsonArrayConst>();
	if (lanes.size() != 4) return false;
	for (size_t laneIndex = 0; laneIndex < lanes.size(); ++laneIndex) {
		JsonObjectConst lane = lanes[laneIndex].as<JsonObjectConst>();
		if (lane.isNull() || !lane["lane"].is<int>() || lane["lane"].as<int>() != laneIndex
			|| !lane["input"].is<const char*>() || !lane["output"].is<const char*>()
			|| !lane["level"].is<float>() || !lane["effects"].is<JsonArrayConst>()) return false;
		JsonArrayConst effects = lane["effects"].as<JsonArrayConst>();
		if (effects.size() > 8) return false;
		for (JsonObjectConst effect : effects) {
			if (!effect["name"].is<const char*>() || strlen(effect["name"].as<const char*>()) == 0
				|| !effect["enabled"].is<bool>() || !effect["params"].is<JsonObjectConst>()) return false;
			for (JsonPairConst parameter : effect["params"].as<JsonObjectConst>()) {
				if (!parameter.value().is<float>()) return false;
			}
		}
	}

	const char* actionsKey = schemaVersion == 2 ? "footswitch_actions" : "footswitch_assignments";
	if (!root[actionsKey].is<JsonArrayConst>()) return false;
	JsonArrayConst actions = root[actionsKey].as<JsonArrayConst>();
	if (actions.size() > ButtonManager::MaxActions) return false;
	for (JsonObjectConst action : actions) {
		if (!action["button"].is<int>()) return false;
		const int button = action["button"];
		if (button < 0 || button >= ButtonManager::ButtonCount) return false;
		if (schemaVersion == 2 && action["type"].is<const char*>()
			&& String(action["type"].as<const char*>()) == "looper_command") {
			if (!action["track"].is<int>()) return false;
			const int track = action["track"];
			if (track < 0 || track >= 3) return false;
			continue;
		}
		if (schemaVersion == 2 && action["type"].is<const char*>()
			&& String(action["type"].as<const char*>()) == "patch_select") {
			if (!isHexadecimal(action["patchKey"], 8) || !isHexadecimal(action["mask"], 8)) return false;
			continue;
		}
		if (!action["lane"].is<int>() || !action["slot"].is<int>()) return false;
		const int lane = action["lane"];
		const int slot = action["slot"];
		if (lane < 0 || lane >= 4 || slot < 0 || slot >= 8) return false;
		JsonArrayConst effects = lanes[lane]["effects"].as<JsonArrayConst>();
		if (slot >= static_cast<int>(effects.size())) return false;
		if (schemaVersion == 1) continue;
		if (!action["type"].is<const char*>()) return false;
		const String type = action["type"].as<const char*>();
		if (type == "effect_enabled_toggle") continue;
		if (type != "effect_parameter_toggle" || !action["parameter"].is<const char*>()) return false;
		const char* parameter = action["parameter"];
		const size_t parameterLength = strlen(parameter);
		if (parameterLength == 0 || parameterLength >= ButtonManager::ParameterNameLength) return false;
		for (size_t index = 0; index < parameterLength; ++index) {
			if (!isAlphaNumeric(parameter[index]) && parameter[index] != '_') return false;
		}
		if (!effects[slot]["params"][parameter].is<float>()) return false;
	}

	const JsonVariantConst presetExpressionAssignmentsValue = root["expression_assignments"];
	if (!presetExpressionAssignmentsValue.isUnbound()) {
		if (!presetExpressionAssignmentsValue.is<JsonArrayConst>()) return false;
		JsonArrayConst assignments = presetExpressionAssignmentsValue.as<JsonArrayConst>();
		if (assignments.size() > ExpressionManager::MaxAssignments) return false;
		for (size_t assignmentIndex = 0; assignmentIndex < assignments.size(); ++assignmentIndex) {
			JsonObjectConst assignment = assignments[assignmentIndex];
			if (!assignment["pedal"].is<int>() || !assignment["lane"].is<int>()
				|| !assignment["slot"].is<int>() || !assignment["parameter"].is<const char*>()) return false;
			const int pedal = assignment["pedal"];
			const int lane = assignment["lane"];
			const int slot = assignment["slot"];
			const char* parameter = assignment["parameter"];
			const size_t length = strlen(parameter);
			if (pedal < 0 || pedal >= ExpressionManager::PedalCount || lane < 0 || lane >= 4
				|| slot < 0 || slot >= 8 || length == 0
				|| length >= ExpressionManager::ParameterNameLength) return false;
			for (size_t index = 0; index < length; ++index) {
				if (!isAlphaNumeric(parameter[index]) && parameter[index] != '_') return false;
			}
			JsonArrayConst laneEffects = lanes[lane]["effects"].as<JsonArrayConst>();
			if (slot >= static_cast<int>(laneEffects.size())
				|| !laneEffects[slot]["params"][parameter].is<float>()) return false;
			for (size_t previousIndex = 0; previousIndex < assignmentIndex; ++previousIndex) {
				JsonObjectConst previous = assignments[previousIndex];
				if (previous["lane"] == lane && previous["slot"] == slot
					&& String(previous["parameter"].as<const char*>()) == parameter) return false;
			}
		}
	}

	const JsonVariantConst effectPatchesValue = root["effect_patches"];
	if (!effectPatchesValue.isUnbound()) {
		if (!effectPatchesValue.is<JsonArrayConst>()) return false;
		JsonArrayConst effectPatches = effectPatchesValue.as<JsonArrayConst>();
		if (effectPatches.size() > MaxPresetPatches) return false;
		for (JsonObjectConst patch : effectPatches) {
			if (!patch["id"].is<const char*>() || !patch["name"].is<const char*>()
				|| !patch["mask"].is<const char*>()) return false;
			const char* patchId = patch["id"];
			const char* patchName = patch["name"];
			if (strlen(patchId) == 0 || strlen(patchId) > 40
				|| strlen(patchName) == 0 || strlen(patchName) > 64
				|| !isHexadecimal(patch["mask"], 8)) return false;
			for (size_t index = 0; patchId[index] != '\0'; ++index) {
				const char value = patchId[index];
				if (!((value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z')
					|| (value >= '0' && value <= '9') || value == '_' || value == '-')) return false;
			}
			const JsonVariantConst expressionAssignmentsValue = patch["expression_assignments"];
			if (!expressionAssignmentsValue.isUnbound()) {
				if (!expressionAssignmentsValue.is<JsonArrayConst>()) return false;
				JsonArrayConst expressionAssignments = expressionAssignmentsValue.as<JsonArrayConst>();
				if (expressionAssignments.size() > ExpressionManager::MaxAssignments) return false;
				for (size_t assignmentIndex = 0; assignmentIndex < expressionAssignments.size(); ++assignmentIndex) {
					JsonObjectConst assignment = expressionAssignments[assignmentIndex];
					if (!assignment["pedal"].is<int>() || !assignment["lane"].is<int>()
						|| !assignment["slot"].is<int>() || !assignment["parameter"].is<const char*>()) return false;
					const int pedal = assignment["pedal"];
					const int lane = assignment["lane"];
					const int slot = assignment["slot"];
					const char* parameter = assignment["parameter"];
					const size_t parameterLength = strlen(parameter);
					if (pedal < 0 || pedal >= ExpressionManager::PedalCount || lane < 0 || lane >= 4
						|| slot < 0 || slot >= 8 || parameterLength == 0
						|| parameterLength >= ExpressionManager::ParameterNameLength) return false;
					for (size_t index = 0; index < parameterLength; ++index) {
						if (!isAlphaNumeric(parameter[index]) && parameter[index] != '_') return false;
					}
					JsonArrayConst laneEffects = lanes[lane]["effects"].as<JsonArrayConst>();
					if (slot >= static_cast<int>(laneEffects.size())
						|| !laneEffects[slot]["params"][parameter].is<float>()) return false;
					for (size_t previousIndex = 0; previousIndex < assignmentIndex; ++previousIndex) {
						JsonObjectConst previous = expressionAssignments[previousIndex];
						if (previous["lane"] == lane && previous["slot"] == slot
							&& String(previous["parameter"].as<const char*>()) == parameter) return false;
					}
				}
			}
		}
	}
	return true;
}

void handlePresetsSave() {
	sendCorsHeaders();
	if (!server->hasArg("id")) {
		server->send(400, "application/json", "{\"error\":\"missing_preset_id\"}");
		return;
	}
	String body = server->arg("plain");
	body.trim();
	if (!validPresetDocument(body, server->arg("id"))) {
		server->send(400, "application/json", "{\"error\":\"invalid_preset_document\"}");
		return;
	}
	String error;
	if (!StorageManager::writePreset(server->arg("id"), body, error)) {
		const int status = error == "invalid_preset_id" || error == "invalid_preset_size" ? 400 : 503;
		server->send(status, "application/json", "{\"error\":\"" + error + "\"}");
		return;
	}
	server->send(200, "application/json", "{\"saved\":true,\"id\":\"" + server->arg("id") + "\"}");
}

void handlePresetsDelete() {
	sendCorsHeaders();
	if (!server->hasArg("id")) {
		server->send(400, "application/json", "{\"error\":\"missing_preset_id\"}");
		return;
	}
	String error;
	if (!StorageManager::deletePreset(server->arg("id"), error)) {
		const int status = error == "preset_not_found" ? 404
			: error == "invalid_preset_id" ? 400 : 503;
		server->send(status, "application/json", "{\"error\":\"" + error + "\"}");
		return;
	}
	server->send(200, "application/json", "{\"deleted\":true,\"id\":\"" + server->arg("id") + "\"}");
}

void handleDaisyCommand() {
	sendCorsHeaders();
	if (!server->hasArg("cmd")) {
		server->send(400, "application/json", "{\"error\":\"missing or empty 'cmd' parameter\"}");
		return;
	}

	String command = server->arg("cmd");
	command.trim();
	if (command.isEmpty()) {
		server->send(400, "application/json", "{\"error\":\"missing or empty 'cmd' parameter\"}");
		return;
	}

	const DaisyBridge::Reply reply = DaisyBridge::transactCommand(command);
	if (reply.body.isEmpty()) {
		server->send(504, "application/json", "{\"error\":\"daisy_timeout\"}");
		return;
	}
	if (reply.overflow) {
		server->send(507, "application/json", "{\"error\":\"daisy_response_too_large\"}");
		return;
	}
	if (!reply.complete) {
		server->send(504, "application/json", "{\"error\":\"daisy_incomplete_response\"}");
		return;
	}

	const char* contentType = reply.body.startsWith("{") || reply.body.startsWith("[")
		? "application/json"
		: "text/plain";
	server->send(200, contentType, reply.body);
}

void handleNotFound() {
	sendCorsHeaders();
	server->send(404, "application/json", "{\"error\":\"not_found\"}");
}

void handleOptions() {
	sendCorsHeaders();
	server->send(204);
}

void handleWebSocketEvent(uint8_t client,
	WStype_t type,
	uint8_t* payload,
	size_t length) {
	if (type != WStype_TEXT) return;

	String command;
	command.reserve(length);
	for (size_t i = 0; i < length; ++i) command += static_cast<char>(payload[i]);
	command.trim();

	if (command.isEmpty() || command.length() > DaisyBridge::CommandMaxLen
		|| command.indexOf('\n') >= 0 || command.indexOf('\r') >= 0) {
		webSocket->sendTXT(client, "ERR invalid command");
		return;
	}

	const DaisyBridge::Reply reply = DaisyBridge::transactCommand(command);
	if (reply.body.isEmpty()) {
		webSocket->sendTXT(client, "ERR daisy_timeout");
	} else if (reply.overflow) {
		webSocket->sendTXT(client, "ERR daisy_response_too_large");
	} else if (!reply.complete) {
		webSocket->sendTXT(client, "ERR daisy_incomplete_response");
	} else if (reply.body.length() > DaisyBridge::WebSocketReplyMaxLen) {
		webSocket->sendTXT(client, "ERR response_too_large_use_http");
	} else {
		String body = reply.body;
		webSocket->sendTXT(client, body);
	}
}
}

namespace BridgeServer {
void setupRoutes(WebServer& routeServer, WebSocketsServer& socketServer) {
	server = &routeServer;
	webSocket = &socketServer;

	server->on("/", HTTP_GET, handleRoot);
	server->on("/", HTTP_OPTIONS, handleOptions);
	server->on("/health", HTTP_GET, handleHealth);
	server->on("/api/v1/system", HTTP_GET, handleSystemStatus);
	server->on("/api/v1/system", HTTP_OPTIONS, handleOptions);
	server->on("/api/v1/system/restart/daisy", HTTP_POST, handleDaisyRestartV1);
	server->on("/api/v1/system/restart/daisy", HTTP_OPTIONS, handleOptions);
	server->on("/api/v1/system/restart/esp32", HTTP_POST, handleEsp32RestartV1);
	server->on("/api/v1/system/restart/esp32", HTTP_OPTIONS, handleOptions);
	server->on("/api/v1/footswitches", HTTP_GET, handleFootswitchesGet);
	server->on("/api/v1/footswitches", HTTP_POST, handleFootswitchesAssign);
	server->on("/api/v1/footswitches", HTTP_DELETE, handleFootswitchesUnassign);
	server->on("/api/v1/footswitches", HTTP_OPTIONS, handleOptions);
	server->on("/api/v1/footswitches/learn", HTTP_POST, handleFootswitchLearnStart);
	server->on("/api/v1/footswitches/learn", HTTP_DELETE, handleFootswitchLearnCancel);
	server->on("/api/v1/footswitches/learn", HTTP_OPTIONS, handleOptions);
	server->on("/api/v1/expressions", HTTP_GET, handleExpressionsGet);
	server->on("/api/v1/expressions", HTTP_OPTIONS, handleOptions);
	server->on("/api/v1/expressions/sync", HTTP_POST, handleExpressionsSync);
	server->on("/api/v1/expressions/sync", HTTP_OPTIONS, handleOptions);
	server->on("/api/v1/expressions/assign", HTTP_POST, []() { handleExpressionAssignment(true); });
	server->on("/api/v1/expressions/assign", HTTP_DELETE, []() { handleExpressionAssignment(false); });
	server->on("/api/v1/expressions/assign", HTTP_OPTIONS, handleOptions);
	server->on("/api/v1/expressions/patch", HTTP_POST, handleExpressionPatchSave);
	server->on("/api/v1/expressions/patch", HTTP_DELETE, handleExpressionPatchDelete);
	server->on("/api/v1/expressions/patch", HTTP_OPTIONS, handleOptions);
	server->on("/api/v1/expressions/calibration", HTTP_POST, []() { handleExpressionCalibration(true); });
	server->on("/api/v1/expressions/calibration", HTTP_DELETE, []() { handleExpressionCalibration(false); });
	server->on("/api/v1/expressions/calibration", HTTP_OPTIONS, handleOptions);
	server->on("/api/v1/presets", HTTP_GET, handlePresetsGet);
	server->on("/api/v1/presets", HTTP_POST, handlePresetsSave);
	server->on("/api/v1/presets", HTTP_DELETE, handlePresetsDelete);
	server->on("/api/v1/presets", HTTP_OPTIONS, handleOptions);
	server->on("/api/bridge/pins", HTTP_GET, handleBridgePins);
	server->on("/api/gpio/read", HTTP_GET, handleGpioRead);
	server->on("/api/gpio/write", HTTP_GET, handleGpioWrite);
	server->on("/api/uart2/loopback", HTTP_GET, handleUartLoopback);
	server->on("/api/bridge/selftest", HTTP_GET, handleBridgeSelfTest);
	server->on("/api/bridge/reset", HTTP_POST, handleDaisyReset);
	server->on("/api/daisy/command", HTTP_GET, handleDaisyCommand);
	server->serveStatic("/app/", LittleFS, "/app/", "max-age=60");
	server->serveStatic("/assets/", LittleFS, "/assets/", "max-age=60");
	server->onNotFound(handleNotFound);
	webSocket->onEvent(handleWebSocketEvent);
}

void processPendingActions() {
	if (!esp32RestartPending || millis() - esp32RestartRequestedMs < Esp32RestartDelayMs) return;
	esp32RestartPending = false;
	ESP.restart();
}

void notifySlotChanged(uint8_t lane, uint8_t slot, bool enabled) {
	if (!webSocket) return;
	String event = "EVENT slot_changed " + String(lane) + " " + String(slot)
		+ " " + String(enabled ? 1 : 0);
	webSocket->broadcastTXT(event);
}

void notifyPatchSelected(const String& patchKey, const String& mask) {
	if (!webSocket) return;
	webSocket->broadcastTXT("EVENT patch_selected " + patchKey + " " + mask);
}

void notifyEffectParameterChanged(uint8_t lane, uint8_t slot, const char* parameter, float value) {
	if (!webSocket) return;
	String event = "EVENT effect_param_changed " + String(lane) + " " + String(slot)
		+ " " + String(parameter) + " " + String(value, 4);
	webSocket->broadcastTXT(event);
}

void notifyFootswitchActionAssigned(const ButtonManager::Action& action) {
	if (!webSocket) return;
	String event = "EVENT footswitch_action_assigned " + String(action.button) + " "
		+ ButtonManager::actionTypeName(action.type) + " ";
	if (action.type == ButtonManager::ActionType::LooperCommand) {
		event += String(action.track);
	} else if (action.type == ButtonManager::ActionType::PatchSelect) {
		event += String(action.parameter).substring(0, 8) + " "
			+ String(action.parameter).substring(8, 16);
	} else {
		event += String(action.lane) + " " + String(action.slot);
	}
	if (action.type == ButtonManager::ActionType::ParameterToggle) {
		event += " " + String(action.parameter);
	}
	webSocket->broadcastTXT(event);
	if (action.type == ButtonManager::ActionType::EffectToggle) {
		notifyFootswitchAssigned(action.button, action.lane, action.slot);
	}
}

void notifyFootswitchAssigned(uint8_t button, uint8_t lane, uint8_t slot) {
	if (!webSocket) return;
	String event = "EVENT footswitch_assigned " + String(button) + " "
		+ String(lane) + " " + String(slot);
	webSocket->broadcastTXT(event);
}

void notifyFootswitchUnassigned(uint8_t button, uint8_t lane, uint8_t slot) {
	if (!webSocket) return;
	String event = "EVENT footswitch_unassigned " + String(button) + " "
		+ String(lane) + " " + String(slot);
	webSocket->broadcastTXT(event);
}

void notifyFootswitchLearnStarted(uint8_t lane, uint8_t slot) {
	if (!webSocket) return;
	String event = "EVENT footswitch_learn_started " + String(lane) + " " + String(slot);
	webSocket->broadcastTXT(event);
}

void notifyFootswitchLearnCancelled() {
	if (webSocket) webSocket->broadcastTXT("EVENT footswitch_learn_cancelled");
}
}

namespace BridgeServer {
void notifyFootswitchActionUnassigned(const ButtonManager::Action& action) {
	if (!webSocket) return;
	String event = "EVENT footswitch_action_unassigned " + String(action.button) + " "
		+ ButtonManager::actionTypeName(action.type) + " ";
	if (action.type == ButtonManager::ActionType::LooperCommand) {
		event += String(action.track);
	} else if (action.type == ButtonManager::ActionType::PatchSelect) {
		event += String(action.parameter).substring(0, 8) + " "
			+ String(action.parameter).substring(8, 16);
	} else {
		event += String(action.lane) + " " + String(action.slot);
	}
	if (action.type == ButtonManager::ActionType::ParameterToggle) {
		event += " " + String(action.parameter);
	}
	webSocket->broadcastTXT(event);
	if (action.type == ButtonManager::ActionType::EffectToggle) {
		BridgeServer::notifyFootswitchUnassigned(action.button, action.lane, action.slot);
	}
}

void notifyFootswitchActionLearnStarted(const ButtonManager::LearnTarget& target) {
	if (!webSocket) return;
	String event = "EVENT footswitch_action_learn_started "
		+ String(ButtonManager::actionTypeName(target.type)) + " ";
	if (target.type == ButtonManager::ActionType::LooperCommand) {
		event += String(target.track);
	} else if (target.type == ButtonManager::ActionType::PatchSelect) {
		event += String(target.parameter).substring(0, 8) + " "
			+ String(target.parameter).substring(8, 16);
	} else {
		event += String(target.lane) + " " + String(target.slot);
	}
	if (target.type == ButtonManager::ActionType::ParameterToggle) {
		event += " " + String(target.parameter);
	}
	webSocket->broadcastTXT(event);
	if (target.type == ButtonManager::ActionType::EffectToggle) {
		BridgeServer::notifyFootswitchLearnStarted(target.lane, target.slot);
	}
}
}

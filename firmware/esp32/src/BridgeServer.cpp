#include "BridgeServer.h"

#include <LittleFS.h>
#include <WiFi.h>
#include "ButtonManager.h"
#include "DaisyBridge.h"
#include "StorageManager.h"

#ifndef CHIMERA_FIRMWARE_VERSION
#define CHIMERA_FIRMWARE_VERSION "0.1.0"
#endif

namespace {
constexpr uint32_t Esp32RestartDelayMs = 350;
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
	const ButtonManager::LearnTarget learn = ButtonManager::learnTarget();
	String response = "{\"available\":" + String(ButtonManager::available() ? "true" : "false")
		+ ",\"address\":" + String(ButtonManager::address())
		+ ",\"pressedMask\":" + String(ButtonManager::pressedMask())
		+ ",\"rawPressedMask\":" + String(ButtonManager::rawPressedMask())
		+ ",\"readErrors\":" + String(ButtonManager::readErrorCount())
		+ ",\"learning\":{\"active\":" + String(learn.active ? "true" : "false")
		+ ",\"lane\":" + String(learn.lane) + ",\"slot\":" + String(learn.slot) + "}"
		+ ",\"assignments\":[";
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

void handleFootswitchesAssign() {
	sendCorsHeaders();
	if (!server->hasArg("button") || !server->hasArg("lane") || !server->hasArg("slot")) {
		server->send(400, "application/json", "{\"error\":\"missing_assignment_parameter\"}");
		return;
	}
	const int button = server->arg("button").toInt();
	const int lane = server->arg("lane").toInt();
	const int slot = server->arg("slot").toInt();
	if (!ButtonManager::addAssignment(button, lane, slot)) {
		server->send(400, "application/json", "{\"error\":\"invalid_assignment\"}");
		return;
	}
	BridgeServer::notifyFootswitchAssigned(button, lane, slot);
	server->send(200, "application/json", "{\"saved\":true}");
}

void handleFootswitchesUnassign() {
	sendCorsHeaders();
	if (!server->hasArg("button") || !server->hasArg("lane") || !server->hasArg("slot")) {
		server->send(400, "application/json", "{\"error\":\"missing_assignment_parameter\"}");
		return;
	}
	const int button = server->arg("button").toInt();
	const int lane = server->arg("lane").toInt();
	const int slot = server->arg("slot").toInt();
	if (!ButtonManager::removeAssignment(button, lane, slot)) {
		server->send(400, "application/json", "{\"error\":\"invalid_assignment\"}");
		return;
	}
	BridgeServer::notifyFootswitchUnassigned(button, lane, slot);
	server->send(200, "application/json", "{\"saved\":true}");
}

void handleFootswitchLearnStart() {
	sendCorsHeaders();
	if (!server->hasArg("lane") || !server->hasArg("slot")) {
		server->send(400, "application/json", "{\"error\":\"missing_learn_parameter\"}");
		return;
	}
	const int lane = server->arg("lane").toInt();
	const int slot = server->arg("slot").toInt();
	if (!ButtonManager::available()) {
		server->send(503, "application/json", "{\"error\":\"footswitch_hardware_offline\"}");
		return;
	}
	if (!ButtonManager::startLearning(lane, slot)) {
		server->send(400, "application/json", "{\"error\":\"invalid_learn_target\"}");
		return;
	}
	BridgeServer::notifyFootswitchLearnStarted(lane, slot);
	server->send(202, "application/json", "{\"learning\":true}");
}

void handleFootswitchLearnCancel() {
	sendCorsHeaders();
	const bool wasLearning = ButtonManager::learnTarget().active;
	ButtonManager::cancelLearning();
	if (wasLearning) BridgeServer::notifyFootswitchLearnCancelled();
	server->send(200, "application/json", "{\"learning\":false}");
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

void handlePresetsSave() {
	sendCorsHeaders();
	if (!server->hasArg("id")) {
		server->send(400, "application/json", "{\"error\":\"missing_preset_id\"}");
		return;
	}
	String body = server->arg("plain");
	body.trim();
	if (!body.startsWith("{") || !body.endsWith("}")
		|| body.indexOf("\"schema_version\"") < 0
		|| body.indexOf("\"name\"") < 0
		|| body.indexOf("\"lanes\"") < 0) {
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
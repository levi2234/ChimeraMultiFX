#pragma once

#include <WebServer.h>
#include <WebSocketsServer.h>
#include "ButtonManager.h"

namespace BridgeServer {
void setupRoutes(WebServer& server, WebSocketsServer& webSocket);
void processPendingActions();
void notifySlotChanged(uint8_t lane, uint8_t slot, bool enabled);
void notifyPatchSelected(const String& patchKey, const String& mask);
void notifyEffectParameterChanged(uint8_t lane, uint8_t slot, const char* parameter, float value);
void notifyFootswitchActionAssigned(const ButtonManager::Action& action);
void notifyFootswitchActionUnassigned(const ButtonManager::Action& action);
void notifyFootswitchActionLearnStarted(const ButtonManager::LearnTarget& target);
void notifyFootswitchAssigned(uint8_t button, uint8_t lane, uint8_t slot);
void notifyFootswitchUnassigned(uint8_t button, uint8_t lane, uint8_t slot);
void notifyFootswitchLearnStarted(uint8_t lane, uint8_t slot);
void notifyFootswitchLearnCancelled();
}

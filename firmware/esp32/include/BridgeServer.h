#pragma once

#include <WebServer.h>
#include <WebSocketsServer.h>

namespace BridgeServer {
void setupRoutes(WebServer& server, WebSocketsServer& webSocket);
void processPendingActions();
void notifySlotChanged(uint8_t lane, uint8_t slot, bool enabled);
}
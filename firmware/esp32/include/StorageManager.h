#pragma once

#include <Arduino.h>

namespace StorageManager {

struct Status {
	bool mounted;
	bool readable;
	bool writable;
	uint64_t totalBytes;
	uint64_t usedBytes;
	const char* filesystem;
	String lastError;
};

void begin();
Status status();
bool listPresets(String& json, String& error);
bool readPreset(const String& id, String& json, String& error);
bool writePreset(const String& id, const String& json, String& error);
bool deletePreset(const String& id, String& error);

} // namespace StorageManager

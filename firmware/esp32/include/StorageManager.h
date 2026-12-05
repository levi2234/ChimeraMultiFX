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

} // namespace StorageManager

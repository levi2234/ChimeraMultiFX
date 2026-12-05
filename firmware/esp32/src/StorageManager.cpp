#include "StorageManager.h"

#include <SD.h>
#include <SPI.h>

namespace {
constexpr uint8_t SdCsPin = 5;
constexpr uint8_t SdSckPin = 18;
constexpr uint8_t SdMisoPin = 19;
constexpr uint8_t SdMosiPin = 23;
constexpr uint32_t SdClockHz = 10000000;

bool mounted = false;
bool writable = false;
String lastError;

bool checkWritable() {
	constexpr const char* ProbePath = "/.chimera-write-test";
	File probe = SD.open(ProbePath, FILE_WRITE);
	if (!probe) return false;
	const bool written = probe.print("ok") == 2;
	probe.close();
	SD.remove(ProbePath);
	return written;
}
}

namespace StorageManager {

void begin() {
	SPI.begin(SdSckPin, SdMisoPin, SdMosiPin, SdCsPin);
	mounted = SD.begin(SdCsPin, SPI, SdClockHz);
	if (!mounted || SD.cardType() == CARD_NONE) {
		mounted = false;
		writable = false;
		lastError = "card_not_present_or_mount_failed";
		SD.end();
		Serial.println("ESP32 SD unavailable; continuing without optional storage");
		return;
	}

	writable = checkWritable();
	lastError = writable ? String() : String("write_probe_failed");
	Serial.printf("ESP32 SD mounted: %llu MB%s\n",
		static_cast<unsigned long long>(SD.cardSize() / (1024ULL * 1024ULL)),
		writable ? "" : " (read only)");
}

Status status() {
	Status result{};
	result.mounted = mounted;
	result.readable = mounted;
	result.writable = mounted && writable;
	result.totalBytes = mounted ? SD.totalBytes() : 0;
	result.usedBytes = mounted ? SD.usedBytes() : 0;
	result.filesystem = mounted ? "fat" : "unknown";
	result.lastError = lastError;
	return result;
}

} // namespace StorageManager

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
bool readable = false;
bool writable = false;
String lastError;

bool checkReadable() {
	File root = SD.open("/", FILE_READ);
	const bool result = root && root.isDirectory();
	root.close();
	return result;
}

bool checkWritable() {
	constexpr const char* ProbePath = "/.chimera-write-test";
	SD.remove(ProbePath);

	File probe = SD.open(ProbePath, FILE_WRITE);
	if (!probe) {
		lastError = "write_open_failed";
		return false;
	}
	if (probe.print("ok") != 2) {
		probe.close();
		SD.remove(ProbePath);
		lastError = "write_failed";
		return false;
	}
	probe.close();

	probe = SD.open(ProbePath, FILE_READ);
	char readback[2] = {};
	const bool verified = probe && probe.readBytes(readback, sizeof(readback)) == sizeof(readback)
		&& readback[0] == 'o' && readback[1] == 'k';
	probe.close();
	SD.remove(ProbePath);
	if (!verified) lastError = "readback_failed";
	return verified;
}
}

namespace StorageManager {

void begin() {
	SPI.begin(SdSckPin, SdMisoPin, SdMosiPin, SdCsPin);
	mounted = SD.begin(SdCsPin, SPI, SdClockHz);
	if (!mounted || SD.cardType() == CARD_NONE) {
		mounted = false;
		readable = false;
		writable = false;
		lastError = "card_not_present_or_mount_failed";
		SD.end();
		Serial.println("ESP32 SD unavailable; continuing without optional storage");
		return;
	}

	readable = checkReadable();
	if (!readable) {
		writable = false;
		lastError = "read_probe_failed";
	} else {
		writable = checkWritable();
		if (writable) lastError = String();
	}
	Serial.printf("ESP32 SD mounted: %llu MB%s\n",
		static_cast<unsigned long long>(SD.cardSize() / (1024ULL * 1024ULL)),
		writable ? " (read/write verified)" : " (read only)");
}

Status status() {
	Status result{};
	result.mounted = mounted;
	result.readable = mounted && readable;
	result.writable = mounted && writable;
	result.totalBytes = mounted ? SD.totalBytes() : 0;
	result.usedBytes = mounted ? SD.usedBytes() : 0;
	result.filesystem = mounted ? "fat" : "unknown";
	result.lastError = lastError;
	return result;
}

} // namespace StorageManager

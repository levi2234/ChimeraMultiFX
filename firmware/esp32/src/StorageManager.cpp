#include "StorageManager.h"

#include <SD.h>
#include <SPI.h>

namespace {
constexpr uint8_t SdCsPin = 5;
constexpr uint8_t SdSckPin = 18;
constexpr uint8_t SdMisoPin = 19;
constexpr uint8_t SdMosiPin = 23;
constexpr uint32_t SdClockHz = 10000000;
constexpr const char* PresetsDirectory = "/presets";
constexpr size_t MaxPresetBytes = 32768;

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

bool validPresetId(const String& id) {
	if (id.length() < 2 || id.length() > 3) return false;
	const char letter = id[id.length() - 1];
	if (letter < 'A' || letter > 'D') return false;
	for (size_t index = 0; index + 1 < id.length(); ++index) {
		if (!isDigit(id[index])) return false;
	}
	const int bank = id.substring(0, id.length() - 1).toInt();
	return bank >= 1 && bank <= 99 && id == String(bank) + letter;
}

bool ensurePresetsDirectory(String& error) {
	if (!mounted || !readable) {
		error = "sd_unavailable";
		return false;
	}
	if (SD.exists(PresetsDirectory)) {
		File directory = SD.open(PresetsDirectory, FILE_READ);
		const bool isDirectory = directory && directory.isDirectory();
		directory.close();
		if (!isDirectory) error = "presets_path_not_directory";
		return isDirectory;
	}
	if (!writable) {
		error = "sd_read_only";
		return false;
	}
	if (!SD.mkdir(PresetsDirectory)) {
		error = "presets_directory_create_failed";
		return false;
	}
	return true;
}

String presetPath(const String& id) {
	return String(PresetsDirectory) + "/" + id + ".json";
}

void recoverPresetWrites() {
	File directory = SD.open(PresetsDirectory, FILE_READ);
	if (!directory || !directory.isDirectory()) {
		directory.close();
		return;
	}
	for (File entry = directory.openNextFile(); entry; entry = directory.openNextFile()) {
		String path = entry.name();
		entry.close();
		if (!path.startsWith("/")) path = String(PresetsDirectory) + "/" + path;
		if (path.endsWith(".tmp")) {
			SD.remove(path);
		} else if (path.endsWith(".bak")) {
			const String target = path.substring(0, path.length() - 4);
			if (SD.exists(target)) SD.remove(path);
			else if (!SD.rename(path, target)) {
				Serial.printf("Preset recovery failed: %s\n", path.c_str());
			}
		}
	}
	directory.close();
}

String jsonStringToken(const String& json, const char* key, const String& fallback) {
	const String marker = String("\"") + key + "\":";
	int position = json.indexOf(marker);
	if (position < 0) return String("\"") + fallback + "\"";
	position += marker.length();
	while (position < static_cast<int>(json.length()) && isSpace(json[position])) ++position;
	if (position >= static_cast<int>(json.length()) || json[position] != '\"') {
		return String("\"") + fallback + "\"";
	}
	const int start = position++;
	bool escaped = false;
	for (; position < static_cast<int>(json.length()); ++position) {
		const char current = json[position];
		if (current == '\"' && !escaped) return json.substring(start, position + 1);
		if (current == '\\') escaped = !escaped;
		else escaped = false;
	}
	return String("\"") + fallback + "\"";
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

	String presetDirectoryError;
	if (!ensurePresetsDirectory(presetDirectoryError)) {
		lastError = presetDirectoryError;
		Serial.printf("Preset storage unavailable: %s; continuing without presets\n", presetDirectoryError.c_str());
	} else {
		recoverPresetWrites();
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

bool listPresets(String& json, String& error) {
	if (!ensurePresetsDirectory(error)) return false;
	File directory = SD.open(PresetsDirectory, FILE_READ);
	if (!directory || !directory.isDirectory()) {
		error = "presets_directory_open_failed";
		return false;
	}

	json = "{\"available\":true,\"writable\":";
	json += writable ? "true" : "false";
	json += ",\"presets\":[";
	bool first = true;
	for (File file = directory.openNextFile(); file; file = directory.openNextFile()) {
		if (file.isDirectory() || file.size() > MaxPresetBytes) {
			file.close();
			continue;
		}
		String filename = file.name();
		const int slash = filename.lastIndexOf('/');
		if (slash >= 0) filename = filename.substring(slash + 1);
		if (!filename.endsWith(".json")) {
			file.close();
			continue;
		}
		const String id = filename.substring(0, filename.length() - 5);
		if (!validPresetId(id)) {
			file.close();
			continue;
		}
		String contents;
		const size_t metadataBytes = min(static_cast<size_t>(file.size()), static_cast<size_t>(512));
		contents.reserve(metadataBytes);
		while (file.available() && contents.length() < metadataBytes) {
			contents += static_cast<char>(file.read());
		}
		file.close();
		if (!first) json += ',';
		first = false;
		json += "{\"id\":\"" + id + "\",\"name\":" + jsonStringToken(contents, "name", id) + "}";
	}
	directory.close();
	json += "]}";
	return true;
}

bool readPreset(const String& id, String& json, String& error) {
	if (!validPresetId(id)) {
		error = "invalid_preset_id";
		return false;
	}
	if (!ensurePresetsDirectory(error)) return false;
	File file = SD.open(presetPath(id), FILE_READ);
	if (!file) {
		error = "preset_not_found";
		return false;
	}
	if (file.size() == 0 || file.size() > MaxPresetBytes) {
		file.close();
		error = "invalid_preset_size";
		return false;
	}
	json = String();
	json.reserve(file.size());
	while (file.available()) json += static_cast<char>(file.read());
	file.close();
	return true;
}

bool writePreset(const String& id, const String& json, String& error) {
	if (!validPresetId(id)) {
		error = "invalid_preset_id";
		return false;
	}
	if (json.length() == 0 || json.length() > MaxPresetBytes) {
		error = "invalid_preset_size";
		return false;
	}
	if (!ensurePresetsDirectory(error)) return false;
	if (!writable) {
		error = "sd_read_only";
		return false;
	}

	const String target = presetPath(id);
	const String temporary = target + ".tmp";
	const String backup = target + ".bak";
	SD.remove(temporary);
	File file = SD.open(temporary, FILE_WRITE);
	if (!file || file.print(json) != json.length()) {
		file.close();
		SD.remove(temporary);
		error = "preset_write_failed";
		return false;
	}
	file.flush();
	file.close();

	const bool replacing = SD.exists(target);
	if (replacing) {
		SD.remove(backup);
		if (!SD.rename(target, backup)) {
			SD.remove(temporary);
			error = "preset_backup_failed";
			return false;
		}
	}
	if (!SD.rename(temporary, target)) {
		SD.remove(temporary);
		if (replacing && !SD.rename(backup, target)) error = "preset_restore_failed";
		else error = "preset_commit_failed";
		return false;
	}
	if (replacing) SD.remove(backup);
	return true;
}

bool deletePreset(const String& id, String& error) {
	if (!validPresetId(id)) {
		error = "invalid_preset_id";
		return false;
	}
	if (!ensurePresetsDirectory(error)) return false;
	if (!writable) {
		error = "sd_read_only";
		return false;
	}

	const String target = presetPath(id);
	if (!SD.exists(target)) {
		error = "preset_not_found";
		return false;
	}
	if (!SD.remove(target)) {
		error = "preset_delete_failed";
		return false;
	}
	SD.remove(target + ".tmp");
	SD.remove(target + ".bak");
	return true;
}

} // namespace StorageManager

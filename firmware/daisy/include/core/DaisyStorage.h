#pragma once

#include "daisy_seed.h"
#include "fatfs.h"

#include <cstdint>
#include <cstdio>

namespace DaisyStorage {

struct Status {
    bool mounted = false;
    bool readable = false;
    bool writable = false;
    uint64_t total_bytes = 0;
    uint64_t used_bytes = 0;
    const char* filesystem = "unknown";
    const char* last_error = "not_initialized";
};

static daisy::SdmmcHandler sdmmc;
static daisy::FatFSInterface fatfs;
static Status current_status;
static char write_probe_error[32] = "write_probe_failed";

inline bool ProbeWrite(const char* volume_path) {
    char path[32] = {};
    std::snprintf(path, sizeof(path), "%schimera.tmp", volume_path);

    FIL file;
    const FRESULT open_result = f_open(&file, path, FA_CREATE_ALWAYS | FA_WRITE);
    if (open_result != FR_OK) {
        std::snprintf(write_probe_error, sizeof(write_probe_error), "write_open_failed_%d", open_result);
        return false;
    }

    static const char probe[] = "ok";
    UINT written = 0;
    const FRESULT write_result = f_write(&file, probe, sizeof(probe) - 1, &written);
    const FRESULT close_result = f_close(&file);
    f_unlink(path);
    if (write_result != FR_OK) {
        std::snprintf(write_probe_error, sizeof(write_probe_error), "write_failed_%d", write_result);
        return false;
    }
    if (close_result != FR_OK) {
        std::snprintf(write_probe_error, sizeof(write_probe_error), "write_close_failed_%d", close_result);
        return false;
    }
    if (written != sizeof(probe) - 1) {
        std::snprintf(write_probe_error, sizeof(write_probe_error), "write_short_%u", written);
        return false;
    }
    return true;
}

inline void Init() {
    current_status = Status{};

    daisy::SdmmcHandler::Config sd_config;
    sd_config.Defaults();
    sd_config.speed = daisy::SdmmcHandler::Speed::STANDARD;
    sd_config.width = daisy::SdmmcHandler::BusWidth::BITS_4;
    sd_config.clock_powersave = false;
    if (sdmmc.Init(sd_config) != daisy::SdmmcHandler::Result::OK) {
        current_status.last_error = "sdmmc_init_failed";
        return;
    }

    daisy::FatFSInterface::Config fs_config;
    fs_config.media = daisy::FatFSInterface::Config::MEDIA_SD;
    if (fatfs.Init(fs_config) != daisy::FatFSInterface::Result::OK) {
        current_status.last_error = "fatfs_init_failed";
        return;
    }

    FATFS& filesystem = fatfs.GetSDFileSystem();
    const char* volume_path = fatfs.GetSDPath();
    const FRESULT mount_result = f_mount(&filesystem, volume_path, 1);
    if (mount_result != FR_OK) {
        current_status.last_error = mount_result == FR_NO_FILESYSTEM
            ? "unsupported_or_missing_filesystem"
            : "mount_failed";
        return;
    }

    DWORD free_clusters = 0;
    FATFS* mounted_filesystem = nullptr;
    if (f_getfree(volume_path, &free_clusters, &mounted_filesystem) != FR_OK
        || mounted_filesystem == nullptr) {
        current_status.last_error = "capacity_query_failed";
        return;
    }

    const uint64_t cluster_bytes = static_cast<uint64_t>(mounted_filesystem->csize) * 512ULL;
    const uint64_t total_clusters = mounted_filesystem->n_fatent > 2
        ? static_cast<uint64_t>(mounted_filesystem->n_fatent - 2)
        : 0;
    const uint64_t total_bytes = total_clusters * cluster_bytes;
    const uint64_t free_bytes = static_cast<uint64_t>(free_clusters) * cluster_bytes;

    current_status.mounted = true;
    current_status.readable = true;
    current_status.writable = ProbeWrite(volume_path);
    current_status.total_bytes = total_bytes;
    current_status.used_bytes = total_bytes >= free_bytes ? total_bytes - free_bytes : 0;
    current_status.filesystem = mounted_filesystem->fs_type == FS_EXFAT ? "exfat" : "fat";
    current_status.last_error = current_status.writable ? "" : write_probe_error;
}

inline const Status& GetStatus() {
    return current_status;
}

} // namespace DaisyStorage

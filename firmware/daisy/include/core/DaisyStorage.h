#pragma once

#include "daisy_seed.h"
#include "fatfs.h"
#include "util/sd_diskio.h"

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
static char write_probe_error[96] = "write_probe_failed";
static constexpr unsigned MountAttempts = 3;
static constexpr uint32_t RetryDelayMs = 150;
static bool interfaces_initialized = false;
static FIL probe_file DMA_BUFFER_MEM_SECTION __attribute__((aligned(32)));
static BYTE format_work[4096] DMA_BUFFER_MEM_SECTION __attribute__((aligned(32)));

inline bool ProbeRead(const char* volume_path) {
    DIR directory;
    const FRESULT open_result = f_opendir(&directory, volume_path);
    if (open_result != FR_OK) {
        std::snprintf(write_probe_error, sizeof(write_probe_error), "read_open_failed_%d", open_result);
        return false;
    }
    const FRESULT close_result = f_closedir(&directory);
    if (close_result != FR_OK) {
        std::snprintf(write_probe_error, sizeof(write_probe_error), "read_close_failed_%d", close_result);
        return false;
    }
    return true;
}

inline bool ProbeWrite(const char* volume_path) {
    char path[32] = {};
    std::snprintf(path, sizeof(path), "%schimera.tmp", volume_path);
    f_unlink(path);

    const FRESULT open_result = f_open(&probe_file, path, FA_CREATE_ALWAYS | FA_WRITE);
    if (open_result != FR_OK) {
        std::snprintf(write_probe_error, sizeof(write_probe_error), "write_open_failed_%d", open_result);
        return false;
    }

    static const char probe[] = "ok";
    UINT written = 0;
    const FRESULT write_result = f_write(&probe_file, probe, sizeof(probe) - 1, &written);
    const FRESULT close_result = f_close(&probe_file);
    if (write_result != FR_OK) {
        std::snprintf(write_probe_error, sizeof(write_probe_error), "write_failed_%d", write_result);
        f_unlink(path);
        return false;
    }
    if (close_result != FR_OK) {
        SD_WriteDiagnostics diagnostics = {};
        SD_GetLastWriteDiagnostics(&diagnostics);
        std::snprintf(write_probe_error,
                      sizeof(write_probe_error),
                      "write_close_%d_s%lu_e%08lx_h%lu_c%lu_tx%lu_er%lu",
                      close_result,
                      diagnostics.stage,
                      diagnostics.hal_error,
                      diagnostics.hal_state,
                      diagnostics.card_state,
                      diagnostics.completion_callback,
                      diagnostics.error_callback);
        f_unlink(path);
        return false;
    }
    if (written != sizeof(probe) - 1) {
        std::snprintf(write_probe_error, sizeof(write_probe_error), "write_short_%u", written);
        f_unlink(path);
        return false;
    }

    const FRESULT read_open_result = f_open(&probe_file, path, FA_READ);
    if (read_open_result != FR_OK) {
        std::snprintf(write_probe_error, sizeof(write_probe_error), "readback_open_failed_%d", read_open_result);
        f_unlink(path);
        return false;
    }
    char readback[2] = {};
    UINT bytes_read = 0;
    const FRESULT read_result = f_read(&probe_file, readback, sizeof(readback), &bytes_read);
    const FRESULT read_close_result = f_close(&probe_file);
    const FRESULT unlink_result = f_unlink(path);
    if (read_result != FR_OK || bytes_read != sizeof(readback)
        || readback[0] != 'o' || readback[1] != 'k') {
        std::snprintf(write_probe_error, sizeof(write_probe_error), "readback_failed_%d", read_result);
        return false;
    }
    if (read_close_result != FR_OK) {
        std::snprintf(write_probe_error, sizeof(write_probe_error), "readback_close_failed_%d", read_close_result);
        return false;
    }
    if (unlink_result != FR_OK) {
        std::snprintf(write_probe_error, sizeof(write_probe_error), "cleanup_failed_%d", unlink_result);
        return false;
    }
    return true;
}

inline void Refresh() {
    current_status = Status{};

    if (!interfaces_initialized) {
        daisy::SdmmcHandler::Config sd_config;
        sd_config.Defaults();
        sd_config.speed = daisy::SdmmcHandler::Speed::MEDIUM_SLOW;
        sd_config.width = daisy::SdmmcHandler::BusWidth::BITS_1;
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
        interfaces_initialized = true;
    }

    FATFS& filesystem = fatfs.GetSDFileSystem();
    const char* volume_path = fatfs.GetSDPath();
    FRESULT mount_result = FR_NOT_READY;
    for (unsigned attempt = 0; attempt < MountAttempts; ++attempt) {
        f_mount(nullptr, volume_path, 0);
        mount_result = f_mount(&filesystem, volume_path, 1);
        if (mount_result == FR_OK) break;
        daisy::System::Delay(RetryDelayMs);
    }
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
    current_status.readable = ProbeRead(volume_path);
    current_status.writable = current_status.readable && ProbeWrite(volume_path);
    current_status.total_bytes = total_bytes;
    current_status.used_bytes = total_bytes >= free_bytes ? total_bytes - free_bytes : 0;
    current_status.filesystem = mounted_filesystem->fs_type == FS_EXFAT ? "exfat" : "fat";
    current_status.last_error = current_status.writable ? "" : write_probe_error;
}

inline void Format() {
    current_status = Status{};
    if (!interfaces_initialized) {
        Refresh();
    }
    if (!interfaces_initialized) {
        return;
    }

    const char* volume_path = fatfs.GetSDPath();
    f_mount(nullptr, volume_path, 0);
    FRESULT format_result = f_mkfs(volume_path,
                                   FM_FAT32,
                                   0,
                                   format_work,
                                   sizeof(format_work));
    if (format_result == FR_MKFS_ABORTED) {
        format_result = f_mkfs(volume_path,
                               FM_EXFAT,
                               0,
                               format_work,
                               sizeof(format_work));
    }
    if (format_result != FR_OK) {
        SD_WriteDiagnostics diagnostics = {};
        SD_GetLastWriteDiagnostics(&diagnostics);
        std::snprintf(write_probe_error,
                      sizeof(write_probe_error),
                      "format_%d_s%lu_e%08lx_h%lu_c%lu_tx%lu_er%lu",
                      format_result,
                      diagnostics.stage,
                      diagnostics.hal_error,
                      diagnostics.hal_state,
                      diagnostics.card_state,
                      diagnostics.completion_callback,
                      diagnostics.error_callback);
        current_status.last_error = write_probe_error;
        return;
    }
    Refresh();
}

inline void Init() {
    daisy::System::Delay(RetryDelayMs);
    Refresh();
}

inline const Status& GetStatus() {
    return current_status;
}

} // namespace DaisyStorage

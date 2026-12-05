#pragma once
#ifndef DSY_SD_DISKIO_H
#define DSY_SD_DISKIO_H
#ifdef __cplusplus
extern "C"
{
#endif

#include "ff_gen_drv.h"
#include "util/bsp_sd_diskio.h"

    typedef struct
    {
        uint32_t stage;
        uint32_t hal_error;
        uint32_t hal_state;
        uint32_t card_state;
        uint32_t completion_callback;
        uint32_t error_callback;
    } SD_WriteDiagnostics;

    extern const Diskio_drvTypeDef SD_Driver; /**< & */
    void SD_GetLastWriteDiagnostics(SD_WriteDiagnostics* diagnostics);

#ifdef __cplusplus
}
#endif

#endif

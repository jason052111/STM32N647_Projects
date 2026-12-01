#ifndef __NORFLASH_MX66U1G45G_H
#define __NORFLASH_MX66U1G45G_H

#include "norflash.h"

#define NORFlash_MX66U1G45G_JEDECID_0 0xC2U
#define NORFlash_MX66U1G45G_JEDECID_1 0x25U
#define NORFlash_MX66U1G45G_JEDECID_2 0x3BU

#define NORFlash_IS_MX66U1G45G(_jedecid_) \
    (((_jedecid_)[0] == NORFlash_MX66U1G45G_JEDECID_0) && \
     ((_jedecid_)[1] == NORFlash_MX66U1G45G_JEDECID_1) && \
     ((_jedecid_)[2] == NORFlash_MX66U1G45G_JEDECID_2))

NORFlash_StatusTypeDef NORFlash_MX66U1G45G_Init(
    NORFlash_ObjectTypeDef *NORFlashObject,
    uint32_t ClockInput,
    uint32_t *ClockRequested);

#endif

#ifndef STM32_EXTMEM_CONF_H
#define STM32_EXTMEM_CONF_H

#ifdef __cplusplus
extern "C" {
#endif

#define EXTMEM_DRIVER_NOR_SFDP 0
#define EXTMEM_DRIVER_PSRAM    0
#define EXTMEM_DRIVER_SDCARD   0
#define EXTMEM_DRIVER_USER     1

#define EXTMEM_SAL_XSPI 0
#define EXTMEM_SAL_SD   0

#include "stm32n6xx_hal.h"
#include "stm32_extmem.h"
#include "stm32_extmem_type.h"
#include "boot/stm32_boot_xip.h"

enum
{
  EXTMEMORY_1 = 0
};

#define EXTMEM_MEMORY_BOOTXIP  EXTMEMORY_1
#define EXTMEM_XIP_IMAGE_OFFSET 0x00100000UL
#define EXTMEM_HEADER_OFFSET    0x00000400UL

extern EXTMEM_DefinitionTypeDef extmem_list_config[1];
#if defined(EXTMEM_C)
EXTMEM_DefinitionTypeDef extmem_list_config[1];
#endif

#ifdef __cplusplus
}
#endif

#endif

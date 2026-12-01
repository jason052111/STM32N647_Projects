#include "stm32_extmem.h"
#include "stm32_extmem_conf.h"

#if EXTMEM_DRIVER_USER == 1

#include "stm32_user_driver_api.h"
#include "stm32_user_driver_type.h"
#include "norflash.h"

extern XSPI_HandleTypeDef hxspi2;

static NORFlash_ObjectTypeDef g_extmem_norflash;

EXTMEM_DRIVER_USER_StatusTypeDef EXTMEM_DRIVER_USER_Init(
    uint32_t memory_id, EXTMEM_DRIVER_USER_ObjectTypeDef *user_object)
{
  if (NORFlash_Init(&g_extmem_norflash, &hxspi2,
                    HAL_RCCEx_GetPeriphCLKFreq(RCC_PERIPHCLK_XSPI2)) !=
      NORFlash_OK)
  {
    return EXTMEM_DRIVER_USER_ERROR_1;
  }

  user_object->MemID = memory_id;
  user_object->PtrUserDriver = &g_extmem_norflash;
  return EXTMEM_DRIVER_USER_OK;
}

EXTMEM_DRIVER_USER_StatusTypeDef EXTMEM_DRIVER_USER_DeInit(
    EXTMEM_DRIVER_USER_ObjectTypeDef *user_object)
{
  if (NORFlash_Deinit((NORFlash_ObjectTypeDef *)user_object->PtrUserDriver) !=
      NORFlash_OK)
  {
    return EXTMEM_DRIVER_USER_ERROR_1;
  }

  user_object->PtrUserDriver = NULL;
  return EXTMEM_DRIVER_USER_OK;
}

EXTMEM_DRIVER_USER_StatusTypeDef EXTMEM_DRIVER_USER_Read(
    EXTMEM_DRIVER_USER_ObjectTypeDef *user_object, uint32_t address,
    uint8_t *data, uint32_t size)
{
  (void)user_object;
  (void)address;
  (void)data;
  (void)size;
  return EXTMEM_DRIVER_USER_NOTSUPPORTED;
}

EXTMEM_DRIVER_USER_StatusTypeDef EXTMEM_DRIVER_USER_Write(
    EXTMEM_DRIVER_USER_ObjectTypeDef *user_object, uint32_t address,
    const uint8_t *data, uint32_t size)
{
  return NORFlash_Write((NORFlash_ObjectTypeDef *)user_object->PtrUserDriver,
                        address, data, size) == NORFlash_OK
             ? EXTMEM_DRIVER_USER_OK
             : EXTMEM_DRIVER_USER_ERROR_1;
}

EXTMEM_DRIVER_USER_StatusTypeDef EXTMEM_DRIVER_USER_EraseSector(
    EXTMEM_DRIVER_USER_ObjectTypeDef *user_object, uint32_t address,
    uint32_t size)
{
  return NORFlash_EraseSector(
             (NORFlash_ObjectTypeDef *)user_object->PtrUserDriver, address,
             size) == NORFlash_OK
             ? EXTMEM_DRIVER_USER_OK
             : EXTMEM_DRIVER_USER_ERROR_1;
}

EXTMEM_DRIVER_USER_StatusTypeDef EXTMEM_DRIVER_USER_MassErase(
    EXTMEM_DRIVER_USER_ObjectTypeDef *user_object)
{
  return NORFlash_EraseChip(
             (NORFlash_ObjectTypeDef *)user_object->PtrUserDriver) ==
                 NORFlash_OK
             ? EXTMEM_DRIVER_USER_OK
             : EXTMEM_DRIVER_USER_ERROR_1;
}

EXTMEM_DRIVER_USER_StatusTypeDef EXTMEM_DRIVER_USER_Enable_MemoryMappedMode(
    EXTMEM_DRIVER_USER_ObjectTypeDef *user_object)
{
  return NORFlash_EnableMemoryMappedMode(
             (NORFlash_ObjectTypeDef *)user_object->PtrUserDriver) ==
                 NORFlash_OK
             ? EXTMEM_DRIVER_USER_OK
             : EXTMEM_DRIVER_USER_ERROR_1;
}

EXTMEM_DRIVER_USER_StatusTypeDef EXTMEM_DRIVER_USER_Disable_MemoryMappedMode(
    EXTMEM_DRIVER_USER_ObjectTypeDef *user_object)
{
  return NORFlash_DisableMemoryMappedMode(
             (NORFlash_ObjectTypeDef *)user_object->PtrUserDriver) ==
                 NORFlash_OK
             ? EXTMEM_DRIVER_USER_OK
             : EXTMEM_DRIVER_USER_ERROR_1;
}

EXTMEM_DRIVER_USER_StatusTypeDef EXTMEM_DRIVER_USER_GetMapAddress(
    EXTMEM_DRIVER_USER_ObjectTypeDef *user_object, uint32_t *base_address)
{
  return NORFlash_GetMemoryMappedAddress(
             (NORFlash_ObjectTypeDef *)user_object->PtrUserDriver,
             base_address) == NORFlash_OK
             ? EXTMEM_DRIVER_USER_OK
             : EXTMEM_DRIVER_USER_ERROR_1;
}

EXTMEM_DRIVER_USER_StatusTypeDef EXTMEM_DRIVER_USER_GetInfo(
    EXTMEM_DRIVER_USER_ObjectTypeDef *user_object,
    EXTMEM_USER_MemInfoTypeDef *mem_info)
{
  (void)user_object;
  (void)mem_info;
  return EXTMEM_DRIVER_USER_NOTSUPPORTED;
}

#endif

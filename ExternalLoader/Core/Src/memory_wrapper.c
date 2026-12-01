#include "memory_wrapper.h"
#include "norflash.h"

extern NORFlash_ObjectTypeDef g_loader_norflash;
extern XSPI_HandleTypeDef hxspi2;
extern volatile int32_t g_loader_state;
extern volatile int32_t g_loader_init_state;
extern volatile int32_t g_loader_map_state;
extern volatile uint32_t g_loader_hal_state;
extern volatile uint32_t g_loader_hal_error;

__attribute__((noinline, used)) void loader_debug_result_breakpoint(void)
{
  __asm volatile ("" ::: "memory");
}

MEM_STATUS memory_init(void)
{
  return MEM_OK;
}

MEM_STATUS memory_write(uint32_t address, uint32_t size, uint8_t *buffer)
{
  uint32_t offset = address & 0x0FFFFFFFUL;
  return NORFlash_Write(&g_loader_norflash, offset, buffer, size) ==
                 NORFlash_OK
             ? MEM_OK
             : MEM_FAIL;
}

MEM_STATUS memory_masserase(void)
{
  return NORFlash_EraseChip(&g_loader_norflash) == NORFlash_OK
             ? MEM_OK
             : MEM_FAIL;
}

MEM_STATUS memory_sectorerase(uint32_t start, uint32_t end,
                              uint32_t sector_size)
{
  uint32_t offset = start & 0x0FFFFFFFUL;
  uint32_t last = end & 0x0FFFFFFFUL;

  while (offset <= last)
  {
    if (NORFlash_EraseSector(&g_loader_norflash, offset, sector_size) !=
        NORFlash_OK)
    {
      return MEM_FAIL;
    }
    offset += sector_size;
  }

  return MEM_OK;
}

MEM_STATUS memory_mapmode(MEM_MAPSTAT state)
{
  if (state == MEM_MAPENABLE)
  {
    g_loader_init_state = g_loader_state;
  }
  g_loader_map_state = state == MEM_MAPENABLE ? 20 : 30;
  g_loader_state = g_loader_map_state;
  NORFlash_StatusTypeDef status =
      state == MEM_MAPENABLE
          ? NORFlash_EnableMemoryMappedMode(&g_loader_norflash)
          : NORFlash_DisableMemoryMappedMode(&g_loader_norflash);
  g_loader_hal_state = hxspi2.State;
  g_loader_hal_error = hxspi2.ErrorCode;
  g_loader_map_state = status == NORFlash_OK
                           ? (state == MEM_MAPENABLE ? 21 : 31)
                           : (state == MEM_MAPENABLE ? -20 : -30);
  g_loader_state = g_loader_map_state;
  loader_debug_result_breakpoint();
  return status == NORFlash_OK ? MEM_OK : MEM_FAIL;
}

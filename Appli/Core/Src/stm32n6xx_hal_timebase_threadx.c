#include "stm32n6xx_hal.h"
#include "tx_api.h"

HAL_StatusTypeDef HAL_InitTick(uint32_t TickPriority)
{
  UNUSED(TickPriority);
  return HAL_OK;
}

uint32_t HAL_GetTick(void)
{
  return (uint32_t)tx_time_get();
}

void HAL_Delay(uint32_t Delay)
{
  if (Delay == 0U)
  {
    return;
  }

  tx_thread_sleep((ULONG)Delay);
}

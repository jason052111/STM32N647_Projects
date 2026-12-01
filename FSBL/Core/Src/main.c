#include "main.h"
#include "sys.h"
#include "aps256xx.h"
#include "extmem_manager.h"
#include <stdbool.h>

XSPI_HandleTypeDef hxspi1;
XSPI_HandleTypeDef hxspi2;

volatile int32_t g_fsbl_state;
volatile uint32_t g_fsbl_flash_clock_hz;

static void MX_GPIO_Init(void);
static bool MX_XSPI1_Init(void);
static bool MX_XSPI2_Init(void);
static bool PSRAM_EnableMemoryMappedMode(void);

int main(void)
{
  SCB_EnableICache();
  SCB_EnableDCache();

  HAL_Init();
  g_fsbl_state = 1;

  sys_clock_config_debug();
  SystemCoreClockUpdate();
  HAL_InitTick(TICK_INT_PRIORITY);

  __HAL_RCC_SYSCFG_CLK_ENABLE();
  HAL_SYSCFG_EnableVDDIO2CompensationCell();
  HAL_SYSCFG_EnableVDDIO3CompensationCell();

  MX_GPIO_Init();

  if (!MX_XSPI1_Init())
  {
    g_fsbl_state = -1;
    Error_Handler();
  }

  if (!PSRAM_EnableMemoryMappedMode())
  {
    g_fsbl_state = -2;
    Error_Handler();
  }
  g_fsbl_state = 2;

  if (!MX_XSPI2_Init())
  {
    g_fsbl_state = -3;
    Error_Handler();
  }

  g_fsbl_flash_clock_hz =
      HAL_RCCEx_GetPeriphCLKFreq(RCC_PERIPHCLK_XSPI2);
  MX_EXTMEM_MANAGER_Init();
  g_fsbl_state = 3;

  if (BOOT_Application() != BOOT_OK)
  {
    g_fsbl_state = -5;
    Error_Handler();
  }

  Error_Handler();
}

static bool MX_XSPI1_Init(void)
{
  XSPIM_CfgTypeDef manager = {0};

  hxspi1.Instance = XSPI1;
  hxspi1.Init.FifoThresholdByte = 8;
  hxspi1.Init.MemoryMode = HAL_XSPI_SINGLE_MEM;
  hxspi1.Init.MemoryType = HAL_XSPI_MEMTYPE_APMEM_16BITS;
  hxspi1.Init.MemorySize = HAL_XSPI_SIZE_256MB;
  hxspi1.Init.ChipSelectHighTimeCycle = 5;
  hxspi1.Init.FreeRunningClock = HAL_XSPI_FREERUNCLK_DISABLE;
  hxspi1.Init.ClockMode = HAL_XSPI_CLOCK_MODE_0;
  hxspi1.Init.WrapSize = HAL_XSPI_WRAP_NOT_SUPPORTED;
  hxspi1.Init.ClockPrescaler = 3;
  hxspi1.Init.SampleShifting = HAL_XSPI_SAMPLE_SHIFT_NONE;
  hxspi1.Init.DelayHoldQuarterCycle = HAL_XSPI_DHQC_ENABLE;
  hxspi1.Init.ChipSelectBoundary = HAL_XSPI_BONDARYOF_16KB;
  hxspi1.Init.MaxTran = 0;
  hxspi1.Init.Refresh = 396;
  hxspi1.Init.MemorySelect = HAL_XSPI_CSSEL_NCS1;

  if (HAL_XSPI_Init(&hxspi1) != HAL_OK)
  {
    return false;
  }

  manager.nCSOverride = HAL_XSPI_CSSEL_OVR_NCS1;
  manager.IOPort = HAL_XSPIM_IOPORT_1;
  manager.Req2AckTime = 1;
  return HAL_XSPIM_Config(&hxspi1, &manager,
                          HAL_XSPI_TIMEOUT_DEFAULT_VALUE) == HAL_OK;
}

static bool MX_XSPI2_Init(void)
{
  XSPIM_CfgTypeDef manager = {0};

  hxspi2.Instance = XSPI2;
  hxspi2.Init.FifoThresholdByte = 4;
  hxspi2.Init.MemoryMode = HAL_XSPI_SINGLE_MEM;
  hxspi2.Init.MemoryType = HAL_XSPI_MEMTYPE_MACRONIX;
  hxspi2.Init.MemorySize = HAL_XSPI_SIZE_1GB;
  hxspi2.Init.ChipSelectHighTimeCycle = 1;
  hxspi2.Init.FreeRunningClock = HAL_XSPI_FREERUNCLK_DISABLE;
  hxspi2.Init.ClockMode = HAL_XSPI_CLOCK_MODE_0;
  hxspi2.Init.WrapSize = HAL_XSPI_WRAP_NOT_SUPPORTED;
  hxspi2.Init.ClockPrescaler = 0;
  hxspi2.Init.SampleShifting = HAL_XSPI_SAMPLE_SHIFT_NONE;
  hxspi2.Init.DelayHoldQuarterCycle = HAL_XSPI_DHQC_DISABLE;
  hxspi2.Init.ChipSelectBoundary = HAL_XSPI_BONDARYOF_NONE;
  hxspi2.Init.MaxTran = 0;
  hxspi2.Init.Refresh = 0;
  hxspi2.Init.MemorySelect = HAL_XSPI_CSSEL_NCS1;

  if (HAL_XSPI_Init(&hxspi2) != HAL_OK)
  {
    return false;
  }

  manager.nCSOverride = HAL_XSPI_CSSEL_OVR_NCS1;
  manager.IOPort = HAL_XSPIM_IOPORT_2;
  manager.Req2AckTime = 1;
  return HAL_XSPIM_Config(&hxspi2, &manager,
                          HAL_XSPI_TIMEOUT_DEFAULT_VALUE) == HAL_OK;
}

static bool PSRAM_EnableMemoryMappedMode(void)
{
  uint8_t value[2] = {0};
  uint32_t start_tick;

  if (APS256XX_WriteReg(&hxspi1, APS256XX_MR0_ADDRESS, 0x30U) !=
      APS256XX_OK)
  {
    return false;
  }
  if ((APS256XX_ReadReg(&hxspi1, APS256XX_MR0_ADDRESS, value, 6U) !=
       APS256XX_OK) || (value[0] != 0x30U))
  {
    return false;
  }

  if (APS256XX_WriteReg(&hxspi1, APS256XX_MR4_ADDRESS, 0x20U) !=
      APS256XX_OK)
  {
    return false;
  }
  if ((APS256XX_ReadReg(&hxspi1, APS256XX_MR4_ADDRESS, value, 6U) !=
       APS256XX_OK) || (value[0] != 0x20U))
  {
    return false;
  }

  if (APS256XX_WriteReg(&hxspi1, APS256XX_MR8_ADDRESS, 0x4BU) !=
      APS256XX_OK)
  {
    return false;
  }
  if ((APS256XX_ReadReg(&hxspi1, APS256XX_MR8_ADDRESS, value, 6U) !=
       APS256XX_OK) || (value[0] != 0x4BU))
  {
    return false;
  }

  if (HAL_XSPI_SetClockPrescaler(&hxspi1, 0U) != HAL_OK)
  {
    return false;
  }

  start_tick = HAL_GetTick();
  while ((hxspi1.Instance->SR & XSPI_SR_BUSY) != 0U)
  {
    if ((HAL_GetTick() - start_tick) >= 100U)
    {
      return false;
    }
  }

  return APS256XX_EnableMemoryMappedMode(&hxspi1, 7U, 7U, 1U, 0U) ==
         APS256XX_OK;
}

static void MX_GPIO_Init(void)
{
  __HAL_RCC_GPIOP_CLK_ENABLE();
  __HAL_RCC_GPIOO_CLK_ENABLE();
  __HAL_RCC_GPION_CLK_ENABLE();
}

void Error_Handler(void)
{
  __disable_irq();
  while (1)
  {
  }
}


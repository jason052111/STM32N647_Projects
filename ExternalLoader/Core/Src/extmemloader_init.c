#include "extmemloader_init.h"
#include "sys.h"
#include "norflash.h"

XSPI_HandleTypeDef hxspi2;
NORFlash_ObjectTypeDef g_loader_norflash;

volatile int32_t g_loader_state;
volatile int32_t g_loader_init_state;
volatile int32_t g_loader_map_state;
volatile uint32_t g_loader_flash_clock_hz;
volatile uint32_t g_loader_hal_state;
volatile uint32_t g_loader_hal_error;

static uint32_t MX_XSPI2_Init(void);

uint32_t extmemloader_Init(void)
{
  XSPIM_CfgTypeDef manager = {0};

  g_loader_state = 1;
  SystemInit();
  g_loader_state = 2;
  __disable_irq();
  SCB_EnableICache();
  SCB_EnableDCache();
  g_loader_state = 3;

  if (HAL_Init() != HAL_OK)
  {
    g_loader_state = -4;
    return 0U;
  }

  g_loader_state = 5;
  sys_clock_config_debug();
  g_loader_state = 6;
  SystemCoreClockUpdate();
  (void)HAL_InitTick(TICK_INT_PRIORITY);

  __HAL_RCC_SYSCFG_CLK_ENABLE();
  HAL_SYSCFG_EnableVDDIO3CompensationCell();
  g_loader_state = 7;

  if (MX_XSPI2_Init() == 0U)
  {
    g_loader_state = -8;
    g_loader_hal_state = hxspi2.State;
    g_loader_hal_error = hxspi2.ErrorCode;
    return 0U;
  }
  g_loader_state = 8;

  manager.nCSOverride = HAL_XSPI_CSSEL_OVR_NCS1;
  manager.IOPort = HAL_XSPIM_IOPORT_2;
  manager.Req2AckTime = 1;
  if (HAL_XSPIM_Config(&hxspi2, &manager,
                       HAL_XSPI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
  {
    g_loader_state = -9;
    g_loader_hal_state = hxspi2.State;
    g_loader_hal_error = hxspi2.ErrorCode;
    return 0U;
  }
  g_loader_state = 9;

  g_loader_flash_clock_hz =
      HAL_RCCEx_GetPeriphCLKFreq(RCC_PERIPHCLK_XSPI2);
  g_loader_state = 10;
  if (NORFlash_Init(&g_loader_norflash, &hxspi2,
                    g_loader_flash_clock_hz) !=
      NORFlash_OK)
  {
    g_loader_state = -11;
    g_loader_hal_state = hxspi2.State;
    g_loader_hal_error = hxspi2.ErrorCode;
    return 0U;
  }

  g_loader_state = 11;
  return 1U;
}

static uint32_t MX_XSPI2_Init(void)
{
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

  return HAL_XSPI_Init(&hxspi2) == HAL_OK ? 1U : 0U;
}

void Error_Handler(void)
{
  g_loader_state = -99;
  g_loader_init_state = -99;
  while (1)
  {
  }
}

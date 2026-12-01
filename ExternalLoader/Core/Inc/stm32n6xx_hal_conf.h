#ifndef STM32N6XX_HAL_CONF_H
#define STM32N6XX_HAL_CONF_H

#ifdef __cplusplus
extern "C" {
#endif

#define HAL_MODULE_ENABLED
#define HAL_CORTEX_MODULE_ENABLED
#define HAL_DMA_MODULE_ENABLED
#define HAL_EXTI_MODULE_ENABLED
#define HAL_GPIO_MODULE_ENABLED
#define HAL_PWR_MODULE_ENABLED
#define HAL_RCC_MODULE_ENABLED
#define HAL_XSPI_MODULE_ENABLED

#define HSE_VALUE              48000000UL
#define HSE_STARTUP_TIMEOUT    100UL
#define LSE_VALUE              32768UL
#define LSE_STARTUP_TIMEOUT    5000UL
#define MSI_VALUE              4000000UL
#define HSI_VALUE              64000000UL
#define LSI_VALUE              32000UL
#define EXTERNAL_CLOCK_VALUE   12288000UL
#define VDD_VALUE              3300UL
#define TICK_INT_PRIORITY      0x0FU
#define USE_RTOS               0U
#define PREFETCH_ENABLE        0U
#define USE_HAL_ADC_REGISTER_CALLBACKS 0U
#define USE_HAL_XSPI_REGISTER_CALLBACKS 0U

#ifdef USE_FULL_ASSERT
#define assert_param(expr) ((expr) ? (void)0U : assert_failed((uint8_t *)__FILE__, __LINE__))
void assert_failed(uint8_t *file, uint32_t line);
#else
#define assert_param(expr) ((void)0U)
#endif

#include "stm32n6xx_hal_rcc.h"
#include "stm32n6xx_hal_rcc_ex.h"
#include "stm32n6xx_hal_gpio.h"
#include "stm32n6xx_hal_dma.h"
#include "stm32n6xx_hal_cortex.h"
#include "stm32n6xx_hal_exti.h"
#include "stm32n6xx_hal_pwr.h"
#include "stm32n6xx_hal_pwr_ex.h"
#include "stm32n6xx_hal_xspi.h"

#ifdef __cplusplus
}
#endif

#endif

/**
  ******************************************************************************
  * @file    ewl_conf.h
  * @brief   STM32N657 video encoder wrapper configuration.
  ******************************************************************************
  */

#ifndef EWL_CONF_H
#define EWL_CONF_H

#ifdef __cplusplus
extern "C" {
#endif

#define EWL_USE_MALLOC_MM       0
#define EWL_USE_FREERTOS_MM     1
#define EWL_USE_THREADX_MM      2
#define EWL_USE_STM32MPM_MM     3
#define EWL_USER_MM             4

/* app_uvc_stream.c owns a fixed PSRAM arena for the encoder. */
#define EWL_ALLOC_API           EWL_USER_MM

#define EWL_USE_POLLING_SYNC    0
#define EWL_USE_FREERTOS_SYNC   1
#define EWL_USE_THREADX_SYNC    2
#define EWL_USER_SYNC           4

/* Polling avoids adding another RTOS synchronization path around VENC. */
#define EWL_SYNC_API            EWL_USE_POLLING_SYNC

#define ALIGNMENT_INCR          8UL
#define MEM_CHUNKS              32

#ifdef USE_FULL_ASSERT
#define assert_param(expr) ((expr) ? (void)0U : assert_failed((uint8_t *)__FILE__, __LINE__))
void assert_failed(uint8_t *file, uint32_t line);
#else
#define assert_param(expr) ((void)0U)
#endif

#ifdef __cplusplus
}
#endif

#endif

/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "sys.h"
#include "aps256xx.h"

#include "rgblcd.h"
#include "imx335.h"
#include "norflash.h"
#include "tx_api.h"
#include "tx_initialize.h"
#include "stm32n6xx_ll_bus.h"
#include "fd.h"
#include "centerface_postprocess.h"
#include "ll_aton_runtime.h"
#include "npu_cache.h"
#include "app.h"
#include <stdio.h>
#include <stdbool.h>
#include <string.h>

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

DCMIPP_HandleTypeDef hdcmipp;

DMA2D_HandleTypeDef hdma2d;

LTDC_HandleTypeDef hltdc;

XSPI_HandleTypeDef hxspi1;
XSPI_HandleTypeDef hxspi2;

RAMCFG_HandleTypeDef hramcfg_SRAM3;
RAMCFG_HandleTypeDef hramcfg_SRAM4;
RAMCFG_HandleTypeDef hramcfg_SRAM5;
RAMCFG_HandleTypeDef hramcfg_SRAM6;

/* USER CODE BEGIN PV */
/* The standalone layout reserves the lower PSRAM area for FaceID work buffers,
 * matching 991. The LCD/camera buffer starts at 0x91400000. */
#ifdef CAMERA_IN_SRAM
static uint16_t g_camera_framebuf[800 * 480] __attribute__((aligned(32)));
#define CAMERA_FRAMEBUF_BYTES sizeof(g_camera_framebuf)
#elif defined(APP_XIP_FROM_FLASH)
#define g_camera_framebuf ((uint16_t *)0x91400000UL)
#define CAMERA_FRAMEBUF_BYTES (800U * 480U * 2U)
#else
#define g_camera_framebuf ((uint16_t *)0x90000000UL)
#define CAMERA_FRAMEBUF_BYTES (800U * 480U * 2U)
#endif

#define THREAD_STACK_SIZE 4096U
#define AI_THREAD_STACK_SIZE 8192U
#define FLASH_READ_TEST_SIZE 16U
#define FLASH_HIGH_TEST_ADDRESS 0x07000000U
#define FD_INPUT_WIDTH 128U
#define FD_INPUT_HEIGHT 128U
#define FD_INPUT_PLANE_SIZE (FD_INPUT_WIDTH * FD_INPUT_HEIGHT)
#define CAMERA_WIDTH 800U
#define CAMERA_HEIGHT 480U
#define CAMERA_CROP_SIZE 480U
#define CAMERA_CROP_X ((CAMERA_WIDTH - CAMERA_CROP_SIZE) / 2U)
#define MODEL_RAM_ADDRESS 0x91000000UL
#define MODEL_FLASH_HEADER_ADDRESS 0x07000000UL
#define MODEL_FLASH_DATA_ADDRESS 0x07001000UL
#define MODEL_FLASH_MAGIC 0x46444D31UL
#define MODEL_FLASH_VERSION 1UL
#define MODEL_DATA_SIZE 2030881UL
#define MODEL_DATA_FNV1A 0xBF28F1F5UL
#define MODEL_IO_CHUNK_SIZE 4096U
#define MODEL_FLASH_REGION_SIZE \
  ((MODEL_FLASH_DATA_ADDRESS - MODEL_FLASH_HEADER_ADDRESS) + MODEL_DATA_SIZE)
#define FD_OUTPUT_BUFFER_SIZE \
  (LL_ATON_FD_OUT_1_SIZE_BYTES + LL_ATON_FD_OUT_2_SIZE_BYTES + \
   LL_ATON_FD_OUT_3_SIZE_BYTES + LL_ATON_FD_OUT_4_SIZE_BYTES)

static TX_THREAD g_flash_thread;
static TX_THREAD g_ai_thread;
static TX_THREAD g_worker_thread;
static uint8_t g_flash_thread_stack[THREAD_STACK_SIZE] __attribute__((aligned(8)));
static uint8_t g_ai_thread_stack[AI_THREAD_STACK_SIZE] __attribute__((aligned(8)));
static uint8_t g_worker_thread_stack[THREAD_STACK_SIZE] __attribute__((aligned(8)));
static NORFlash_ObjectTypeDef g_norflash;

LL_ATON_DECLARE_NAMED_NN_INSTANCE_AND_INTERFACE(fd);

static uint8_t g_fd_input_buffer[LL_ATON_FD_IN_1_SIZE_BYTES]
    __attribute__((aligned(32)));
static uint8_t g_fd_output_buffer[FD_OUTPUT_BUFFER_SIZE]
    __attribute__((aligned(32)));
static uint8_t g_model_io_buffer[MODEL_IO_CHUNK_SIZE]
    __attribute__((aligned(32)));

typedef struct
{
  uint32_t magic;
  uint32_t version;
  uint32_t data_address;
  uint32_t data_size;
  uint32_t fnv1a;
} model_flash_header_t;

volatile uint32_t g_threadx_flash_heartbeat;
volatile uint32_t g_threadx_worker_heartbeat;
volatile int32_t g_flash_test_state;
volatile uint8_t g_flash_jedec_id[3];
volatile uint32_t g_flash_clock_hz;
volatile uint32_t g_flash_hal_state;
volatile uint32_t g_flash_hal_error;
volatile uint32_t g_flash_size_bytes;
volatile uint32_t g_flash_sector_size;
volatile uint32_t g_flash_page_size;
volatile uint32_t g_flash_high_test_address = FLASH_HIGH_TEST_ADDRESS;
volatile uint8_t g_flash_low_address_data[FLASH_READ_TEST_SIZE];
volatile uint8_t g_flash_high_address_data[FLASH_READ_TEST_SIZE];
volatile int32_t g_camera_test_state;
volatile uint32_t g_camera_frame_count;
volatile int32_t g_npu_test_state;
volatile uint32_t g_npu_inference_count;
volatile float g_fd_heatmap_max;
centerface_result_t g_fd_result;
volatile int32_t g_model_storage_state;
volatile uint32_t g_model_storage_source;
volatile uint32_t g_model_storage_progress;
volatile uint32_t g_model_storage_checksum;
volatile uint32_t g_model_flash_header_address = MODEL_FLASH_HEADER_ADDRESS;
volatile uint32_t g_model_flash_data_address = MODEL_FLASH_DATA_ADDRESS;
volatile int32_t g_991_port_state;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
static void MX_GPIO_Init(void);
static void MX_XSPI1_Init(void);
static bool MX_XSPI2_Init(void);
static void MX_DMA2D_Init(void);
static void MX_LTDC_Init(void);
static void MX_DCMIPP_Init(void);
static void MX_RAMCFG_Init(void);
static void SystemIsolation_Config(void);
/* USER CODE BEGIN PFP */
static void Configure_APMemory(void);
static void flash_thread_entry(ULONG thread_input);
static void ai_thread_entry(ULONG thread_input);
static void worker_thread_entry(ULONG thread_input);
static void flash_read_only_test(void);
static bool camera_lcd_start(void);
static void npu_config(void);
static void iac_config(void);
static void npu_cache_config(void);
static void low_power_clock_config(void);
static void mpu_config(void);
static void fd_prepare_input_from_rgb565(const uint16_t *src);
static void fd_run_smoke_test(void);
static void fd_draw_results(void);
static bool model_weights_prepare(void);
static bool model_flash_read(uint32_t address, uint8_t *data, uint32_t size);
static uint32_t model_fnv1a_update(uint32_t hash, const uint8_t *data,
                                  uint32_t size);
static void model_weights_staging_hook(void) __attribute__((noinline));

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

extern uint32_t __snoncacheable;
extern uint32_t __enoncacheable;

static void mpu_config(void)
{
  MPU_Attributes_InitTypeDef attributes = {0};
  MPU_Region_InitTypeDef region = {0};

  attributes.Number = MPU_ATTRIBUTES_NUMBER0;
  attributes.Attributes = MPU_NOT_CACHEABLE;
  HAL_MPU_ConfigMemoryAttributes(&attributes);

  region.Enable = MPU_REGION_ENABLE;
  region.Number = MPU_REGION_NUMBER0;
  region.BaseAddress = (uint32_t)&__snoncacheable;
  region.LimitAddress = (uint32_t)&__enoncacheable - 1U;
  region.AttributesIndex = MPU_ATTRIBUTES_NUMBER0;
  region.AccessPermission = MPU_REGION_ALL_RW;
  region.DisableExec = MPU_INSTRUCTION_ACCESS_ENABLE;
  region.DisablePrivExec = MPU_PRIV_INSTRUCTION_ACCESS_ENABLE;
  region.IsShareable = MPU_ACCESS_NOT_SHAREABLE;
  HAL_MPU_ConfigRegion(&region);

  HAL_MPU_Enable(MPU_PRIVILEGED_DEFAULT);
}

static void npu_config(void)
{
  __HAL_RCC_NPU_CLK_ENABLE();
  __HAL_RCC_NPU_FORCE_RESET();
  __HAL_RCC_NPU_RELEASE_RESET();
}

static void iac_config(void)
{
  __HAL_RCC_IAC_CLK_ENABLE();
  __HAL_RCC_IAC_FORCE_RESET();
  __HAL_RCC_IAC_RELEASE_RESET();
}

static void npu_cache_config(void)
{
  npu_cache_enable();
}

static void low_power_clock_config(void)
{
  LL_BUS_EnableClockLowPower(~0U);
  LL_MEM_EnableClockLowPower(~0U);
  LL_AHB1_GRP1_EnableClockLowPower(~0U);
  LL_AHB2_GRP1_EnableClockLowPower(~0U);
  LL_AHB3_GRP1_EnableClockLowPower(~0U);
  LL_AHB4_GRP1_EnableClockLowPower(~0U);
  LL_AHB5_GRP1_EnableClockLowPower(~0U);
  LL_APB1_GRP1_EnableClockLowPower(~0U);
  LL_APB1_GRP2_EnableClockLowPower(~0U);
  LL_APB2_GRP1_EnableClockLowPower(~0U);
  LL_APB4_GRP1_EnableClockLowPower(~0U);
  LL_APB4_GRP2_EnableClockLowPower(~0U);
  LL_APB5_GRP1_EnableClockLowPower(~0U);
  LL_MISC_EnableClockLowPower(~0U);
}

static uint32_t model_fnv1a_update(uint32_t hash, const uint8_t *data,
                                  uint32_t size)
{
  for (uint32_t index = 0U; index < size; index++)
  {
    hash ^= data[index];
    hash *= 16777619U;
  }

  return hash;
}

static bool model_flash_read(uint32_t address, uint8_t *data, uint32_t size)
{
  while (size > 0U)
  {
    uint16_t chunk = (size > MODEL_IO_CHUNK_SIZE)
                         ? MODEL_IO_CHUNK_SIZE
                         : (uint16_t)size;

    if (NORFlash_XSPI_CommandSendAddressReadData(
            &g_norflash.XSPIObject, g_norflash.Command.MapRead.Command,
            address, data, chunk) != NORFlash_XSPI_OK)
    {
      return false;
    }

    address += chunk;
    data += chunk;
    size -= chunk;
  }

  return true;
}

static void model_weights_staging_hook(void)
{
  __asm volatile ("nop");
}

static bool model_weights_prepare(void)
{
#if defined(APP_XIP_FROM_FLASH)
  /* FSBL has already mapped XSPI2. The generated Release network reads its
   * constants directly from 0x70200000, so no PSRAM copy is needed. */
  g_model_storage_state = 5;
  g_model_storage_source = 3U;
  g_model_storage_progress = MODEL_DATA_SIZE;
  g_model_storage_checksum = MODEL_DATA_FNV1A;
  return true;
#else
  model_flash_header_t header = {0};
  model_flash_header_t verify_header = {0};
  uint8_t *model_ram = (uint8_t *)MODEL_RAM_ADDRESS;
  uint32_t hash = 2166136261U;
  uint32_t offset;

  g_model_storage_state = 1;
  g_model_storage_source = 0U;
  g_model_storage_progress = 0U;
  g_model_storage_checksum = 0U;

  if (!model_flash_read(MODEL_FLASH_HEADER_ADDRESS,
                        (uint8_t *)&header, sizeof(header)))
  {
    g_model_storage_state = -1;
    return false;
  }

  if ((header.magic == MODEL_FLASH_MAGIC) &&
      (header.version == MODEL_FLASH_VERSION) &&
      (header.data_address == MODEL_FLASH_DATA_ADDRESS) &&
      (header.data_size == MODEL_DATA_SIZE) &&
      (header.fnv1a == MODEL_DATA_FNV1A))
  {
    g_model_storage_state = 4;
    g_model_storage_source = 1U;

    for (offset = 0U; offset < MODEL_DATA_SIZE; offset += MODEL_IO_CHUNK_SIZE)
    {
      uint32_t chunk = MODEL_DATA_SIZE - offset;
      if (chunk > MODEL_IO_CHUNK_SIZE)
      {
        chunk = MODEL_IO_CHUNK_SIZE;
      }

      if (!model_flash_read(MODEL_FLASH_DATA_ADDRESS + offset,
                            model_ram + offset, chunk))
      {
        g_model_storage_state = -7;
        return false;
      }

      hash = model_fnv1a_update(hash, model_ram + offset, chunk);
      g_model_storage_progress = offset + chunk;
      tx_thread_sleep(1U);
    }

    SCB_CleanDCache_by_Addr((uint32_t *)model_ram,
                            (int32_t)MODEL_DATA_SIZE);
    g_model_storage_checksum = hash;
    if (hash != MODEL_DATA_FNV1A)
    {
      g_model_storage_state = -8;
      return false;
    }

    g_model_storage_state = 5;
    return true;
  }

  for (offset = 0U; offset < MODEL_FLASH_REGION_SIZE;
       offset += MODEL_IO_CHUNK_SIZE)
  {
    uint32_t chunk = MODEL_FLASH_REGION_SIZE - offset;
    if (chunk > MODEL_IO_CHUNK_SIZE)
    {
      chunk = MODEL_IO_CHUNK_SIZE;
    }

    if (!model_flash_read(MODEL_FLASH_HEADER_ADDRESS + offset,
                          g_model_io_buffer, chunk))
    {
      g_model_storage_state = -1;
      return false;
    }

    for (uint32_t index = 0U; index < chunk; index++)
    {
      if (g_model_io_buffer[index] != 0xFFU)
      {
        g_model_storage_state = -2;
        return false;
      }
    }

    g_model_storage_progress = offset + chunk;
    tx_thread_sleep(1U);
  }

  g_model_storage_state = 2;
  g_model_storage_progress = 0U;
  model_weights_staging_hook();

  SCB_InvalidateDCache_by_Addr((uint32_t *)model_ram,
                               (int32_t)MODEL_DATA_SIZE);
  hash = model_fnv1a_update(2166136261U, model_ram, MODEL_DATA_SIZE);
  g_model_storage_checksum = hash;
  if (hash != MODEL_DATA_FNV1A)
  {
    g_model_storage_state = -3;
    return false;
  }

  g_model_storage_state = 3;
  for (offset = 0U; offset < MODEL_DATA_SIZE; offset += MODEL_IO_CHUNK_SIZE)
  {
    uint32_t chunk = MODEL_DATA_SIZE - offset;
    if (chunk > MODEL_IO_CHUNK_SIZE)
    {
      chunk = MODEL_IO_CHUNK_SIZE;
    }

    if (NORFlash_Write(&g_norflash, MODEL_FLASH_DATA_ADDRESS + offset,
                       model_ram + offset, chunk) != NORFlash_OK)
    {
      g_model_storage_state = -4;
      return false;
    }

    if (!model_flash_read(MODEL_FLASH_DATA_ADDRESS + offset,
                          g_model_io_buffer, chunk))
    {
      g_model_storage_state = -5;
      return false;
    }

    if (memcmp(model_ram + offset, g_model_io_buffer, chunk) != 0)
    {
      g_model_storage_state = -6;
      return false;
    }

    g_model_storage_progress = offset + chunk;
    tx_thread_sleep(1U);
  }

  header.magic = MODEL_FLASH_MAGIC;
  header.version = MODEL_FLASH_VERSION;
  header.data_address = MODEL_FLASH_DATA_ADDRESS;
  header.data_size = MODEL_DATA_SIZE;
  header.fnv1a = MODEL_DATA_FNV1A;

  if (NORFlash_Write(&g_norflash, MODEL_FLASH_HEADER_ADDRESS,
                     (const uint8_t *)&header, sizeof(header)) != NORFlash_OK)
  {
    g_model_storage_state = -9;
    return false;
  }

  if (!model_flash_read(MODEL_FLASH_HEADER_ADDRESS,
                        (uint8_t *)&verify_header, sizeof(verify_header)) ||
      (memcmp(&header, &verify_header, sizeof(header)) != 0))
  {
    g_model_storage_state = -10;
    return false;
  }

  g_model_storage_source = 2U;
  g_model_storage_state = 5;
  return true;
#endif
}

static void fd_prepare_input_from_rgb565(const uint16_t *src)
{
  for (uint32_t y = 0U; y < FD_INPUT_HEIGHT; y++)
  {
    uint32_t src_y = (y * CAMERA_CROP_SIZE) / FD_INPUT_HEIGHT;

    for (uint32_t x = 0U; x < FD_INPUT_WIDTH; x++)
    {
      uint32_t src_x = CAMERA_CROP_X
                       + (x * CAMERA_CROP_SIZE) / FD_INPUT_WIDTH;
      uint16_t pixel = src[src_y * CAMERA_WIDTH + src_x];
      uint32_t dst_index = y * FD_INPUT_WIDTH + x;
      uint32_t r5 = (pixel >> 11) & 0x1FU;
      uint32_t g6 = (pixel >> 5) & 0x3FU;
      uint32_t b5 = pixel & 0x1FU;

      g_fd_input_buffer[dst_index] =
          (uint8_t)((r5 * 255U + 15U) / 31U);
      g_fd_input_buffer[FD_INPUT_PLANE_SIZE + dst_index] =
          (uint8_t)((g6 * 255U + 31U) / 63U);
      g_fd_input_buffer[2U * FD_INPUT_PLANE_SIZE + dst_index] =
          (uint8_t)((b5 * 255U + 15U) / 31U);
    }
  }
}

static void fd_run_smoke_test(void)
{
  fd_prepare_input_from_rgb565(g_camera_framebuf);

  SCB_CleanDCache_by_Addr((uint32_t *)g_fd_input_buffer,
                          (int32_t)sizeof(g_fd_input_buffer));
  SCB_InvalidateDCache_by_Addr((uint32_t *)g_fd_output_buffer,
                              (int32_t)sizeof(g_fd_output_buffer));

  if (LL_ATON_Set_User_Input_Buffer_fd(
          0, g_fd_input_buffer, LL_ATON_FD_IN_1_SIZE_BYTES)
      != LL_ATON_User_IO_NOERROR)
  {
    Error_Handler();
  }

  if (LL_ATON_Set_User_Output_Buffer_fd(
          0, g_fd_output_buffer, LL_ATON_FD_OUT_1_SIZE_BYTES)
      != LL_ATON_User_IO_NOERROR)
  {
    Error_Handler();
  }

  if (LL_ATON_Set_User_Output_Buffer_fd(
          1,
          g_fd_output_buffer + LL_ATON_FD_OUT_1_SIZE_BYTES,
          LL_ATON_FD_OUT_2_SIZE_BYTES) != LL_ATON_User_IO_NOERROR)
  {
    Error_Handler();
  }

  if (LL_ATON_Set_User_Output_Buffer_fd(
          2,
          g_fd_output_buffer + LL_ATON_FD_OUT_1_SIZE_BYTES
                             + LL_ATON_FD_OUT_2_SIZE_BYTES,
          LL_ATON_FD_OUT_3_SIZE_BYTES) != LL_ATON_User_IO_NOERROR)
  {
    Error_Handler();
  }

  if (LL_ATON_Set_User_Output_Buffer_fd(
          3,
          g_fd_output_buffer + LL_ATON_FD_OUT_1_SIZE_BYTES
                             + LL_ATON_FD_OUT_2_SIZE_BYTES
                             + LL_ATON_FD_OUT_3_SIZE_BYTES,
          LL_ATON_FD_OUT_4_SIZE_BYTES) != LL_ATON_User_IO_NOERROR)
  {
    Error_Handler();
  }

  g_npu_test_state = 2;
  LL_ATON_RT_Main(&NN_Instance_fd);

  SCB_InvalidateDCache_by_Addr((uint32_t *)g_fd_output_buffer,
                              (int32_t)sizeof(g_fd_output_buffer));

  float *scale = (float *)g_fd_output_buffer;
  float *landmarks = (float *)(g_fd_output_buffer
                               + LL_ATON_FD_OUT_1_SIZE_BYTES);
  float *heatmap = (float *)(g_fd_output_buffer
                             + LL_ATON_FD_OUT_1_SIZE_BYTES
                             + LL_ATON_FD_OUT_2_SIZE_BYTES);
  float *offset = (float *)(g_fd_output_buffer
                            + LL_ATON_FD_OUT_1_SIZE_BYTES
                            + LL_ATON_FD_OUT_2_SIZE_BYTES
                            + LL_ATON_FD_OUT_3_SIZE_BYTES);

  g_fd_heatmap_max = heatmap[0];
  for (uint32_t i = 1U;
       i < LL_ATON_FD_OUT_3_SIZE_BYTES / sizeof(float);
       i++)
  {
    if (heatmap[i] > g_fd_heatmap_max)
    {
      g_fd_heatmap_max = heatmap[i];
    }
  }

  centerface_postprocess(scale, landmarks, heatmap, offset, &g_fd_result);
  g_npu_inference_count++;
  g_npu_test_state = 3;
}

static void fd_draw_results(void)
{
  for (uint32_t i = 0U; i < g_fd_result.count; i++)
  {
    const centerface_face_t *face = &g_fd_result.faces[i];
    float left = face->x_center - face->width * 0.5f;
    float top = face->y_center - face->height * 0.5f;
    float right = face->x_center + face->width * 0.5f;
    float bottom = face->y_center + face->height * 0.5f;
    uint32_t x1 = CAMERA_CROP_X + (uint32_t)(left * CAMERA_CROP_SIZE);
    uint32_t y1 = (uint32_t)(top * CAMERA_CROP_SIZE);
    uint32_t x2 = CAMERA_CROP_X + (uint32_t)(right * CAMERA_CROP_SIZE);
    uint32_t y2 = (uint32_t)(bottom * CAMERA_CROP_SIZE);

    if (x1 >= CAMERA_WIDTH) x1 = CAMERA_WIDTH - 1U;
    if (x2 >= CAMERA_WIDTH) x2 = CAMERA_WIDTH - 1U;
    if (y1 >= CAMERA_HEIGHT) y1 = CAMERA_HEIGHT - 1U;
    if (y2 >= CAMERA_HEIGHT) y2 = CAMERA_HEIGHT - 1U;

    for (uint32_t thickness = 0U;
         thickness < 3U && x1 + thickness <= x2
         && y1 + thickness <= y2;
         thickness++)
    {
      for (uint32_t x = x1 + thickness; x <= x2 - thickness; x++)
      {
        g_camera_framebuf[(y1 + thickness) * CAMERA_WIDTH + x] = RED;
        g_camera_framebuf[(y2 - thickness) * CAMERA_WIDTH + x] = RED;
      }

      for (uint32_t y = y1 + thickness; y <= y2 - thickness; y++)
      {
        g_camera_framebuf[y * CAMERA_WIDTH + x1 + thickness] = RED;
        g_camera_framebuf[y * CAMERA_WIDTH + x2 - thickness] = RED;
      }
    }
  }

  SCB_CleanDCache_by_Addr((uint32_t *)g_camera_framebuf,
                          (int32_t)CAMERA_FRAMEBUF_BYTES);
}

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */


  mpu_config();

  /* Enable the CPU Cache */

  /* Enable I-Cache---------------------------------------------------------*/
  SCB_EnableICache();

  /* Enable D-Cache---------------------------------------------------------*/
  SCB_EnableDCache();

  /* MCU Configuration--------------------------------------------------------*/
  SystemCoreClockUpdate();
  HAL_Init();

  /* USER CODE BEGIN Init */
  _tx_initialize_kernel_setup();
  tx_kernel_enter();
  /* USER CODE END Init */

  Error_Handler();
}

static void MX_RAMCFG_Init(void)
{
  hramcfg_SRAM3.Instance = RAMCFG_SRAM3_AXI;
  if (HAL_RAMCFG_Init(&hramcfg_SRAM3) != HAL_OK)
  {
    Error_Handler();
  }

  hramcfg_SRAM4.Instance = RAMCFG_SRAM4_AXI;
  if (HAL_RAMCFG_Init(&hramcfg_SRAM4) != HAL_OK)
  {
    Error_Handler();
  }

  hramcfg_SRAM5.Instance = RAMCFG_SRAM5_AXI;
  if (HAL_RAMCFG_Init(&hramcfg_SRAM5) != HAL_OK)
  {
    Error_Handler();
  }

  hramcfg_SRAM6.Instance = RAMCFG_SRAM6_AXI;
  if (HAL_RAMCFG_Init(&hramcfg_SRAM6) != HAL_OK)
  {
    Error_Handler();
  }

  HAL_RAMCFG_EnableAXISRAM(&hramcfg_SRAM3);
  HAL_RAMCFG_EnableAXISRAM(&hramcfg_SRAM4);
  HAL_RAMCFG_EnableAXISRAM(&hramcfg_SRAM5);
  HAL_RAMCFG_EnableAXISRAM(&hramcfg_SRAM6);
}

/**
  * @brief DCMIPP Initialization Function
  * @param None
  * @retval None
  */
static void MX_DCMIPP_Init(void)
{

  /* USER CODE BEGIN DCMIPP_Init 0 */

  /* USER CODE END DCMIPP_Init 0 */

  DCMIPP_CSI_PIPE_ConfTypeDef pCSI_PipeConfig = {0};
  DCMIPP_CSI_ConfTypeDef pCSI_Config = {0};
  DCMIPP_PipeConfTypeDef pPipeConfig = {0};

  /* USER CODE BEGIN DCMIPP_Init 1 */

  /* USER CODE END DCMIPP_Init 1 */
  hdcmipp.Instance = DCMIPP;
  if (HAL_DCMIPP_Init(&hdcmipp) != HAL_OK)
  {
    Error_Handler();
  }

  /** Pipe 1 Config
  */
  pCSI_PipeConfig.DataTypeMode = DCMIPP_DTMODE_DTIDA;
  pCSI_PipeConfig.DataTypeIDA = DCMIPP_DT_RAW10;
  pCSI_PipeConfig.DataTypeIDB = DCMIPP_DT_RAW10;
  if (HAL_DCMIPP_CSI_PIPE_SetConfig(&hdcmipp, DCMIPP_PIPE1, &pCSI_PipeConfig) != HAL_OK)
  {
    Error_Handler();
  }
  pCSI_Config.PHYBitrate = DCMIPP_CSI_PHY_BT_1600;
  pCSI_Config.DataLaneMapping = DCMIPP_CSI_PHYSICAL_DATA_LANES;
  pCSI_Config.NumberOfLanes = DCMIPP_CSI_TWO_DATA_LANES;
  HAL_DCMIPP_CSI_SetConfig(&hdcmipp, &pCSI_Config);
  pPipeConfig.FrameRate = DCMIPP_FRAME_RATE_ALL;
  pPipeConfig.PixelPipePitch = 1600;
  pPipeConfig.PixelPackerFormat = DCMIPP_PIXEL_PACKER_FORMAT_RGB565_1;
  if (HAL_DCMIPP_PIPE_SetConfig(&hdcmipp, DCMIPP_PIPE1, &pPipeConfig) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_DCMIPP_CSI_SetVCConfig(&hdcmipp, 0U, DCMIPP_CSI_DT_BPP10) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN DCMIPP_Init 2 */

  /* USER CODE END DCMIPP_Init 2 */

}

/**
  * @brief DMA2D Initialization Function
  * @param None
  * @retval None
  */
static void MX_DMA2D_Init(void)
{

  /* USER CODE BEGIN DMA2D_Init 0 */

  /* USER CODE END DMA2D_Init 0 */

  /* USER CODE BEGIN DMA2D_Init 1 */

  /* USER CODE END DMA2D_Init 1 */
  hdma2d.Instance = DMA2D;
  hdma2d.Init.Mode = DMA2D_M2M_PFC;
  hdma2d.Init.ColorMode = DMA2D_OUTPUT_RGB565;
  hdma2d.Init.OutputOffset = 0;
  hdma2d.LayerCfg[1].InputOffset = 0;
  hdma2d.LayerCfg[1].InputColorMode = DMA2D_INPUT_RGB565;
  hdma2d.LayerCfg[1].AlphaMode = DMA2D_NO_MODIF_ALPHA;
  hdma2d.LayerCfg[1].InputAlpha = 255;
  if (HAL_DMA2D_Init(&hdma2d) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_DMA2D_ConfigLayer(&hdma2d, 1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN DMA2D_Init 2 */

  /* USER CODE END DMA2D_Init 2 */

}

/**
  * @brief LTDC Initialization Function
  * @param None
  * @retval None
  */
static void MX_LTDC_Init(void)
{

  /* USER CODE BEGIN LTDC_Init 0 */

  /* USER CODE END LTDC_Init 0 */

  LTDC_LayerCfgTypeDef pLayerCfg = {0};

  /* USER CODE BEGIN LTDC_Init 1 */

  /* USER CODE END LTDC_Init 1 */
  hltdc.Instance = LTDC;
  hltdc.Init.HSPolarity = LTDC_HSPOLARITY_AL;
  hltdc.Init.VSPolarity = LTDC_VSPOLARITY_AL;
  hltdc.Init.DEPolarity = LTDC_DEPOLARITY_AL;
  hltdc.Init.PCPolarity = LTDC_PCPOLARITY_IPC;
  hltdc.Init.HorizontalSync = 0;
  hltdc.Init.VerticalSync = 0;
  hltdc.Init.AccumulatedHBP = 40;
  hltdc.Init.AccumulatedVBP = 8;
  hltdc.Init.AccumulatedActiveW = 520;
  hltdc.Init.AccumulatedActiveH = 280;
  hltdc.Init.TotalWidth = 525;
  hltdc.Init.TotalHeigh = 288;
  hltdc.Init.Backcolor.Blue = 0;
  hltdc.Init.Backcolor.Green = 0;
  hltdc.Init.Backcolor.Red = 0;
  if (HAL_LTDC_Init(&hltdc) != HAL_OK)
  {
    Error_Handler();
  }
  pLayerCfg.WindowX0 = 0;
  pLayerCfg.WindowX1 = 480;
  pLayerCfg.WindowY0 = 0;
  pLayerCfg.WindowY1 = 272;
  pLayerCfg.PixelFormat = LTDC_PIXEL_FORMAT_RGB565;
  pLayerCfg.Alpha = 255;
  pLayerCfg.Alpha0 = 0;
  pLayerCfg.BlendingFactor1 = LTDC_BLENDING_FACTOR1_CA;
  pLayerCfg.BlendingFactor2 = LTDC_BLENDING_FACTOR2_CA;
  pLayerCfg.FBStartAdress = 0;
  pLayerCfg.ImageWidth = 480;
  pLayerCfg.ImageHeight = 272;
  pLayerCfg.Backcolor.Blue = 0;
  pLayerCfg.Backcolor.Green = 0;
  pLayerCfg.Backcolor.Red = 0;
  if (HAL_LTDC_ConfigLayer(&hltdc, &pLayerCfg, 0) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN LTDC_Init 2 */

  /* USER CODE END LTDC_Init 2 */

}

/**
  * @brief RIF Initialization Function
  * @param None
  * @retval None
  */
  static void SystemIsolation_Config(void)
{

  /* USER CODE BEGIN RIF_Init 0 */

  /* USER CODE END RIF_Init 0 */

  /* set all required IPs as secure privileged */
  __HAL_RCC_RIFSC_CLK_ENABLE();

  /*RIMC configuration*/
  RIMC_MasterConfig_t RIMC_master = {0};
  RIMC_master.MasterCID = RIF_CID_1;
  RIMC_master.SecPriv = RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_PRIV;
  HAL_RIF_RIMC_ConfigMasterAttributes(RIF_MASTER_INDEX_DCMIPP, &RIMC_master);

  HAL_RIF_RIMC_ConfigMasterAttributes(RIF_MASTER_INDEX_DMA2D, &RIMC_master);

  HAL_RIF_RIMC_ConfigMasterAttributes(RIF_MASTER_INDEX_LTDC1, &RIMC_master);

  HAL_RIF_RIMC_ConfigMasterAttributes(RIF_MASTER_INDEX_LTDC2, &RIMC_master);

  HAL_RIF_RIMC_ConfigMasterAttributes(RIF_MASTER_INDEX_NPU, &RIMC_master);

  HAL_RIF_RIMC_ConfigMasterAttributes(RIF_MASTER_INDEX_VENC, &RIMC_master);

  HAL_RIF_RIMC_ConfigMasterAttributes(RIF_MASTER_INDEX_OTG1, &RIMC_master);

  /*RISUP configuration*/
  HAL_RIF_RISC_SetSlaveSecureAttributes(RIF_RISC_PERIPH_INDEX_I2C2 , RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_PRIV);
  HAL_RIF_RISC_SetSlaveSecureAttributes(RIF_RISC_PERIPH_INDEX_XSPI1 , RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_PRIV);
  HAL_RIF_RISC_SetSlaveSecureAttributes(RIF_RISC_PERIPH_INDEX_XSPI2 , RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_PRIV);
  HAL_RIF_RISC_SetSlaveSecureAttributes(RIF_RISC_PERIPH_INDEX_XSPIM , RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_PRIV);
  HAL_RIF_RISC_SetSlaveSecureAttributes(RIF_RISC_PERIPH_INDEX_DCMIPP , RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_PRIV);
  HAL_RIF_RISC_SetSlaveSecureAttributes(RIF_RISC_PERIPH_INDEX_DMA2D , RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_PRIV);
  HAL_RIF_RISC_SetSlaveSecureAttributes(RIF_RISC_PERIPH_INDEX_LTDC , RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_PRIV);
  HAL_RIF_RISC_SetSlaveSecureAttributes(RIF_RISC_PERIPH_INDEX_LTDCL1 , RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_PRIV);
  HAL_RIF_RISC_SetSlaveSecureAttributes(RIF_RISC_PERIPH_INDEX_LTDCL2 , RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_PRIV);
  HAL_RIF_RISC_SetSlaveSecureAttributes(RIF_RISC_PERIPH_INDEX_CSI , RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_PRIV);
  HAL_RIF_RISC_SetSlaveSecureAttributes(RIF_RISC_PERIPH_INDEX_NPU, RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_PRIV);
  HAL_RIF_RISC_SetSlaveSecureAttributes(RIF_RISC_PERIPH_INDEX_VENC, RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_PRIV);
  HAL_RIF_RISC_SetSlaveSecureAttributes(RIF_RISC_PERIPH_INDEX_OTG1HS, RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_PRIV);

  /* RIF-Aware IPs Config */

  /* set up PWR configuration */
  HAL_PWR_ConfigAttributes(PWR_ITEM_0,PWR_SEC_NPRIV);

  /* set up GPIO configuration */
  HAL_GPIO_ConfigPinAttributes(GPIOA,GPIO_PIN_0,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOA,GPIO_PIN_1,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOA,GPIO_PIN_2,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOA,GPIO_PIN_3,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOA,GPIO_PIN_4,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOA,GPIO_PIN_5,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOA,GPIO_PIN_8,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOA,GPIO_PIN_9,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOA,GPIO_PIN_10,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOA,GPIO_PIN_11,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOB,GPIO_PIN_10,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOB,GPIO_PIN_11,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOB,GPIO_PIN_12,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOB,GPIO_PIN_14,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOB,GPIO_PIN_15,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(USER1_GPIO_Port,USER1_Pin,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(TAMP_GPIO_Port,TAMP_Pin,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOD,GPIO_PIN_4,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOD,GPIO_PIN_14,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOF,GPIO_PIN_6,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOG,GPIO_PIN_0,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOG,GPIO_PIN_6,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOG,GPIO_PIN_9,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOG,GPIO_PIN_10,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOG,GPIO_PIN_11,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOG,GPIO_PIN_13,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOH,GPIO_PIN_4,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPION,GPIO_PIN_0,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPION,GPIO_PIN_1,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPION,GPIO_PIN_2,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPION,GPIO_PIN_3,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPION,GPIO_PIN_4,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPION,GPIO_PIN_5,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPION,GPIO_PIN_6,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPION,GPIO_PIN_8,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPION,GPIO_PIN_9,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPION,GPIO_PIN_10,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPION,GPIO_PIN_11,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOO,GPIO_PIN_0,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOO,GPIO_PIN_2,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOO,GPIO_PIN_3,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOO,GPIO_PIN_4,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOP,GPIO_PIN_0,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOP,GPIO_PIN_1,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOP,GPIO_PIN_2,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOP,GPIO_PIN_3,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOP,GPIO_PIN_4,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOP,GPIO_PIN_5,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOP,GPIO_PIN_6,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOP,GPIO_PIN_7,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOP,GPIO_PIN_8,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOP,GPIO_PIN_9,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOP,GPIO_PIN_10,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOP,GPIO_PIN_11,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOP,GPIO_PIN_12,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOP,GPIO_PIN_13,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOP,GPIO_PIN_14,GPIO_PIN_SEC|GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOP,GPIO_PIN_15,GPIO_PIN_SEC|GPIO_PIN_NPRIV);

  /* USER CODE BEGIN RIF_Init 1 */

  /* USER CODE END RIF_Init 1 */
  /* USER CODE BEGIN RIF_Init 2 */

  /* USER CODE END RIF_Init 2 */

}

/**
  * @brief XSPI1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_XSPI1_Init(void)
{

  /* USER CODE BEGIN XSPI1_Init 0 */

  /* USER CODE END XSPI1_Init 0 */

  XSPIM_CfgTypeDef sXspiManagerCfg = {0};

  /* USER CODE BEGIN XSPI1_Init 1 */

  /* USER CODE END XSPI1_Init 1 */
  /* XSPI1 parameter configuration*/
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
    Error_Handler();
  }
  sXspiManagerCfg.nCSOverride = HAL_XSPI_CSSEL_OVR_NCS1;
  sXspiManagerCfg.IOPort = HAL_XSPIM_IOPORT_1;
  sXspiManagerCfg.Req2AckTime = 1;
  if (HAL_XSPIM_Config(&hxspi1, &sXspiManagerCfg, HAL_XSPI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN XSPI1_Init 2 */

  /* USER CODE END XSPI1_Init 2 */

}

/**
  * @brief XSPI2 Initialization Function
  * @retval true when both XSPI2 and XSPIM are configured
  */
static bool MX_XSPI2_Init(void)
{
  XSPIM_CfgTypeDef sXspiManagerCfg = {0};

  g_flash_test_state = 10;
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
    g_flash_test_state = -1;
    return false;
  }

  sXspiManagerCfg.nCSOverride = HAL_XSPI_CSSEL_OVR_NCS1;
  sXspiManagerCfg.IOPort = HAL_XSPIM_IOPORT_2;
  sXspiManagerCfg.Req2AckTime = 1;
  if (HAL_XSPIM_Config(&hxspi2, &sXspiManagerCfg,
                       HAL_XSPI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
  {
    g_flash_test_state = -2;
    return false;
  }

  g_flash_test_state = 2;
  return true;
}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOP_CLK_ENABLE();
  __HAL_RCC_GPIOO_CLK_ENABLE();
  __HAL_RCC_GPIOG_CLK_ENABLE();
  __HAL_RCC_GPIOF_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOQ_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOD, CAM_I2C_SCL_Pin|CAM_I2C_SDA_Pin, GPIO_PIN_SET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(CSI_PWREN_GPIO_Port, CSI_PWREN_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(CSI_NRST_GPIO_Port, CSI_NRST_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_3, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOG, GPIO_PIN_10, GPIO_PIN_SET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_SET);

  /*Configure GPIO pins : CAM_I2C_SCL_Pin CAM_I2C_SDA_Pin */
  GPIO_InitStruct.Pin = CAM_I2C_SCL_Pin|CAM_I2C_SDA_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_OD;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

  /*Configure GPIO pin : CSI_PWREN_Pin */
  GPIO_InitStruct.Pin = CSI_PWREN_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  HAL_GPIO_Init(CSI_PWREN_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : CSI_NRST_Pin */
  GPIO_InitStruct.Pin = CSI_NRST_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  HAL_GPIO_Init(CSI_NRST_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : PA3 PA4 */
  GPIO_InitStruct.Pin = GPIO_PIN_3|GPIO_PIN_4;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pin : PG10 */
  GPIO_InitStruct.Pin = GPIO_PIN_10;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_PULLDOWN;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOG, &GPIO_InitStruct);

  /* USER1 is PC13 with an external 10 kOhm pull-down; pressed level is high. */
  GPIO_InitStruct.Pin = USER1_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(USER1_GPIO_Port, &GPIO_InitStruct);

  /* TAMP is PQ2 with an external 10 kOhm pull-down; pressed level is high. */
  GPIO_InitStruct.Pin = TAMP_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(TAMP_GPIO_Port, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */
VOID tx_application_define(VOID *first_unused_memory)
{
  (void)first_unused_memory;

  if (tx_thread_create(&g_flash_thread, "991 bootstrap", flash_thread_entry, 0,
                       g_flash_thread_stack, sizeof(g_flash_thread_stack),
                       TX_MAX_PRIORITIES - 1, TX_MAX_PRIORITIES - 1,
                       10, TX_AUTO_START) != TX_SUCCESS)
  {
    Error_Handler();
  }
}

static void flash_thread_entry(ULONG thread_input)
{
#if !defined(APP_XIP_FROM_FLASH)
  uint32_t start_tick;
#endif
  (void)thread_input;
  g_991_port_state = 1;

#if defined(APP_XIP_FROM_FLASH)
  /* FSBL already mapped PSRAM and NOR. XSPI2 must not be reinitialized while
   * this application is executing from it. */
  SystemCoreClockUpdate();
  SysTick->LOAD = (SystemCoreClock / TX_TIMER_TICKS_PER_SECOND) - 1U;
  SysTick->VAL = 0U;

  MX_GPIO_Init();
  MX_DMA2D_Init();
  MX_LTDC_Init();
  MX_RAMCFG_Init();
  SystemIsolation_Config();
  npu_config();
  iac_config();
  npu_cache_config();
  low_power_clock_config();

#else
  sys_clock_config_debug();
  SystemCoreClockUpdate();
  SysTick->LOAD = (SystemCoreClock / TX_TIMER_TICKS_PER_SECOND) - 1U;
  SysTick->VAL = 0U;

  __HAL_RCC_SYSCFG_CLK_ENABLE();
  HAL_SYSCFG_EnableVDDIO2CompensationCell();
  HAL_SYSCFG_EnableVDDIO3CompensationCell();

  MX_GPIO_Init();
  if (MX_XSPI2_Init())
  {
    MX_XSPI1_Init();
    MX_DMA2D_Init();
    MX_LTDC_Init();
    MX_RAMCFG_Init();
    SystemIsolation_Config();
    npu_config();
    iac_config();
    npu_cache_config();
    low_power_clock_config();
    flash_read_only_test();
    if (g_flash_test_state != 6)
    {
      g_991_port_state = -4;
      return;
    }

    Configure_APMemory();
    if (HAL_XSPI_SetClockPrescaler(&hxspi1, 0U) != HAL_OK)
    {
      g_991_port_state = -5;
      return;
    }
    start_tick = HAL_GetTick();
    while ((hxspi1.Instance->SR & XSPI_SR_BUSY) != 0U)
    {
      if ((HAL_GetTick() - start_tick) >= 100U)
      {
        g_991_port_state = -6;
        return;
      }
    }
    if (APS256XX_EnableMemoryMappedMode(&hxspi1, 7U, 7U, 1U, 0U) !=
        APS256XX_OK)
    {
      g_991_port_state = -7;
      return;
    }
    if (NORFlash_EnableMemoryMappedMode(&g_norflash) != NORFlash_OK)
    {
      g_991_port_state = -8;
      return;
    }
  }
  else
  {
    g_991_port_state = -2;
    return;
  }
#endif

  g_991_port_state = 2;
  rgblcd_init();
  g_991_port_state = 3;
  app_run();

  if (g_991_app_state != 4)
  {
    g_991_port_state = -3;
    Error_Handler();
  }

  g_991_port_state = 4;
  for (;;)
  {
    tx_thread_sleep(TX_TIMER_TICKS_PER_SECOND);
  }
}

static void ai_thread_entry(ULONG thread_input)
{
  ULONG capture_start_tick;

  (void)thread_input;
  g_npu_test_state = 1;

  while ((g_camera_test_state != 5) || (g_model_storage_state != 5))
  {
    if (g_camera_test_state < 0)
    {
      g_npu_test_state = -1;
      return;
    }
    if (g_model_storage_state < 0)
    {
      g_npu_test_state = -4;
      return;
    }
    tx_thread_sleep(1U);
  }

  for (;;)
  {
    capture_start_tick = tx_time_get();
    while (imx335_get_capture_frame_count() < 1U)
    {
      if ((tx_time_get() - capture_start_tick) >
          TX_TIMER_TICKS_PER_SECOND)
      {
        g_npu_test_state = -3;
        return;
      }
      tx_thread_sleep(1U);
    }

    imx335_stop_capture();
    SCB_InvalidateDCache_by_Addr((uint32_t *)g_camera_framebuf,
                                (int32_t)CAMERA_FRAMEBUF_BYTES);
    fd_run_smoke_test();
    fd_draw_results();

    tx_thread_sleep(30U);

    if (imx335_start_capture((uint32_t)g_camera_framebuf) != 0U)
    {
      g_npu_test_state = -2;
      return;
    }
  }
}

static void worker_thread_entry(ULONG thread_input)
{
  (void)thread_input;

  for (;;)
  {
    g_threadx_worker_heartbeat++;
    tx_thread_sleep(10U);
  }
}

static void flash_read_only_test(void)
{
  uint8_t jedec_id[3] = {0};
  uint8_t low_data_first[FLASH_READ_TEST_SIZE] = {0};
  uint8_t low_data_second[FLASH_READ_TEST_SIZE] = {0};
  uint8_t high_data_first[FLASH_READ_TEST_SIZE] = {0};
  uint8_t high_data_second[FLASH_READ_TEST_SIZE] = {0};
  NORFlash_InformationTypeDef flash_info = {0};
  uint32_t index;

  g_flash_clock_hz = HAL_RCCEx_GetPeriphCLKFreq(RCC_PERIPHCLK_XSPI2);
  NORFlash_XSPI_Init(&g_norflash.XSPIObject, &hxspi2);

  if (NORFlash_XSPI_SetClock(&g_norflash.XSPIObject, g_flash_clock_hz,
                             10000000U, NULL) != NORFlash_XSPI_OK)
  {
    g_flash_test_state = -3;
    return;
  }

  NORFlash_Reset(&g_norflash);
  HAL_Delay(10U);

  if (NORFlash_XSPI_CommandRead(&g_norflash.XSPIObject, 0x9FU,
                                jedec_id, sizeof(jedec_id)) != NORFlash_XSPI_OK)
  {
    g_flash_test_state = -4;
    return;
  }

  g_flash_jedec_id[0] = jedec_id[0];
  g_flash_jedec_id[1] = jedec_id[1];
  g_flash_jedec_id[2] = jedec_id[2];
  g_flash_test_state = 3;

  if ((jedec_id[0] != 0xC2U) || (jedec_id[1] != 0x25U) ||
      (jedec_id[2] != 0x3BU))
  {
    g_flash_test_state = -5;
    return;
  }

  g_flash_test_state = 4;
  if (NORFlash_Init(&g_norflash, &hxspi2, g_flash_clock_hz) != NORFlash_OK)
  {
    g_flash_test_state = -6;
    return;
  }

  if (NORFlash_GetMemInfo(&g_norflash, &flash_info) != NORFlash_OK)
  {
    g_flash_test_state = -7;
    return;
  }

  g_flash_size_bytes = flash_info.FlashSize;
  g_flash_sector_size = flash_info.SectorSize;
  g_flash_page_size = flash_info.PageSize;

  if ((flash_info.FlashSize != 0x08000000U) ||
      (flash_info.SectorSize != 0x00001000U) ||
      (flash_info.PageSize != 0x00000100U))
  {
    g_flash_test_state = -8;
    return;
  }

  g_flash_test_state = 5;

  if (NORFlash_XSPI_CommandSendAddressReadData(
          &g_norflash.XSPIObject, g_norflash.Command.MapRead.Command,
          0U, low_data_first, sizeof(low_data_first)) != NORFlash_XSPI_OK)
  {
    g_flash_test_state = -9;
    return;
  }

  if (NORFlash_XSPI_CommandSendAddressReadData(
          &g_norflash.XSPIObject, g_norflash.Command.MapRead.Command,
          0U, low_data_second, sizeof(low_data_second)) != NORFlash_XSPI_OK)
  {
    g_flash_test_state = -9;
    return;
  }

  if (memcmp(low_data_first, low_data_second, sizeof(low_data_first)) != 0)
  {
    g_flash_test_state = -10;
    return;
  }

  if (NORFlash_XSPI_CommandSendAddressReadData(
          &g_norflash.XSPIObject, g_norflash.Command.MapRead.Command,
          FLASH_HIGH_TEST_ADDRESS, high_data_first,
          sizeof(high_data_first)) != NORFlash_XSPI_OK)
  {
    g_flash_test_state = -11;
    return;
  }

  if (NORFlash_XSPI_CommandSendAddressReadData(
          &g_norflash.XSPIObject, g_norflash.Command.MapRead.Command,
          FLASH_HIGH_TEST_ADDRESS, high_data_second,
          sizeof(high_data_second)) != NORFlash_XSPI_OK)
  {
    g_flash_test_state = -11;
    return;
  }

  if (memcmp(high_data_first, high_data_second, sizeof(high_data_first)) != 0)
  {
    g_flash_test_state = -12;
    return;
  }

  for (index = 0U; index < FLASH_READ_TEST_SIZE; index++)
  {
    g_flash_low_address_data[index] = low_data_first[index];
    g_flash_high_address_data[index] = high_data_first[index];
  }

  g_flash_test_state = 6;
}

static bool camera_lcd_start(void)
{
  uint32_t start_tick;

  g_camera_test_state = 1;
#if !defined(APP_XIP_FROM_FLASH)
  Configure_APMemory();

  if (HAL_XSPI_SetClockPrescaler(&hxspi1, 0U) != HAL_OK)
  {
    g_camera_test_state = -1;
    return false;
  }

  start_tick = HAL_GetTick();
  while ((hxspi1.Instance->SR & XSPI_SR_BUSY) != 0U)
  {
    if ((HAL_GetTick() - start_tick) >= 100U)
    {
      g_camera_test_state = -2;
      return false;
    }
  }

  if (APS256XX_EnableMemoryMappedMode(&hxspi1, 7U, 7U, 1U, 0U) !=
      APS256XX_OK)
  {
    g_camera_test_state = -3;
    return false;
  }
#else
  (void)start_tick;
#endif

  g_camera_test_state = 2;
  rgblcd_init();
  g_camera_test_state = 3;

  if (imx335_init() != 0U)
  {
    g_camera_test_state = -4;
    return false;
  }

  g_camera_test_state = 4;
  SCB_CleanInvalidateDCache_by_Addr(g_camera_framebuf,
                                    CAMERA_FRAMEBUF_BYTES);

  if (imx335_start_capture((uint32_t)g_camera_framebuf) != 0)
  {
    g_camera_test_state = -5;
    return false;
  }

  if (HAL_LTDC_SetAddress(&hltdc, (uint32_t)g_camera_framebuf, 0U) != HAL_OK)
  {
    g_camera_test_state = -6;
    return false;
  }

  g_camera_test_state = 5;
  return true;
}

static void Configure_APMemory(void)
{
  /* MR0 register for read and write */
  uint8_t regR_MR0[2]={0};
  uint8_t regR_MR4[2]={0};

  /* MR8 register for read and write */
  uint8_t regR_MR8[2]={0};

  /*Read Latency */
  uint8_t latency=6;

  /* Configure Read Latency and drive Strength */
  if (APS256XX_WriteReg(&hxspi1, APS256XX_MR0_ADDRESS, 0x30) != HAL_OK) Error_Handler();

  /* Check MR0 configuration */
  if (APS256XX_ReadReg(&hxspi1, APS256XX_MR0_ADDRESS, regR_MR0, latency) != HAL_OK) Error_Handler();

  /* Check MR0 configuration */
  if (regR_MR0[0] != 0x30) Error_Handler() ;

  /* Configure Write Latency */
  if (APS256XX_WriteReg(&hxspi1, APS256XX_MR4_ADDRESS, 0x20) != HAL_OK) Error_Handler();

  /* Check MR4 configuration */ /* To configure AP memory, Write Latency=7 up to 200MHz */
  if (APS256XX_ReadReg(&hxspi1, APS256XX_MR4_ADDRESS, regR_MR4, latency) != HAL_OK) Error_Handler();

  if (regR_MR4[0] != 0x20) Error_Handler();

  /* Configure Burst Length */ /* To configure AP memory Burst Type */
  if (APS256XX_WriteReg(&hxspi1, APS256XX_MR8_ADDRESS, 0x4B) != HAL_OK) Error_Handler();

  /* Check MR8 configuration */
  if (APS256XX_ReadReg(&hxspi1, APS256XX_MR8_ADDRESS, regR_MR8, 6) != HAL_OK) Error_Handler();

  if (regR_MR8[0] != 0x4B) Error_Handler() ;
}

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */

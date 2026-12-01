/**
  ******************************************************************************
  * @file    app_uvc_stream.c
  * @brief   Stream the completed 800x480 RGB565 camera buffers as YUY2 UVC.
  ******************************************************************************
  */

#include "app_uvc_stream.h"

#include "app_config.h"
#include "app_lcd.h"
#include "stm32n6xx_hal.h"
#include "tx_api.h"
#include "uvcl.h"

#define UVC_FPS                    5U
#define UVC_THREAD_STACK_SIZE      8192U
#define UVC_YUY2_FRAME_SIZE        (LCD_BG_WIDTH * LCD_BG_HEIGHT * 2U)

static TX_THREAD uvc_thread;
static UCHAR uvc_thread_stack[UVC_THREAD_STACK_SIZE] __attribute__((aligned(8)));
static uint8_t uvc_yuy2_buffer[UVC_YUY2_FRAME_SIZE]
    __attribute__((aligned(32))) __attribute__((section(".EXTRAM")));

static UVCL_Callbacks_t uvc_callbacks;
static volatile uint32_t uvc_frame_flying;
static volatile uint32_t uvc_record_requested;
static volatile uint32_t uvc_record_duration_ms;
static volatile uint32_t uvc_record_start_ms;

volatile int32_t g_991_uvc_state;
volatile uint32_t g_991_uvc_stream_active;
volatile uint32_t g_991_uvc_frame_count;
volatile uint32_t g_991_uvc_drop_count;
volatile uint32_t g_991_uvc_encode_error_count;
volatile uint32_t g_991_uvc_last_frame_size;
volatile uint32_t g_991_uvc_last_encode_ms;
volatile uint32_t g_991_uvc_first_frame_nal_mask;
volatile uint32_t g_991_uvc_last_frame_nal_mask;
volatile uint32_t g_991_uvc_last_intra_nal_mask;
volatile uint32_t g_991_uvc_header_retry_count;
volatile int32_t g_991_uvc_record_state;
volatile uint32_t g_991_uvc_record_request_count;
volatile uint32_t g_991_uvc_record_frame_count;
volatile uint32_t g_991_uvc_record_remaining_ms;
volatile uint32_t g_991_uvc_active_count;
volatile uint32_t g_991_uvc_inactive_count;

static VOID app_uvc_thread_entry(ULONG input);

static uint8_t app_uvc_clamp_u8(int32_t value)
{
    if (value < 0)
    {
        return 0U;
    }
    if (value > 255)
    {
        return 255U;
    }
    return (uint8_t)value;
}

static void app_uvc_rgb565_to_yuy2(const uint16_t *src, uint8_t *dst,
                                    uint32_t pixel_count)
{
    uint32_t pixel;

    for (pixel = 0U; pixel < pixel_count; pixel += 2U)
    {
        uint16_t p0 = src[pixel];
        uint16_t p1 = src[pixel + 1U];
        int32_t r0 = (int32_t)((p0 >> 11U) & 0x1FU);
        int32_t g0 = (int32_t)((p0 >> 5U) & 0x3FU);
        int32_t b0 = (int32_t)(p0 & 0x1FU);
        int32_t r1 = (int32_t)((p1 >> 11U) & 0x1FU);
        int32_t g1 = (int32_t)((p1 >> 5U) & 0x3FU);
        int32_t b1 = (int32_t)(p1 & 0x1FU);

        r0 = (r0 << 3) | (r0 >> 2);
        g0 = (g0 << 2) | (g0 >> 4);
        b0 = (b0 << 3) | (b0 >> 2);
        r1 = (r1 << 3) | (r1 >> 2);
        g1 = (g1 << 2) | (g1 >> 4);
        b1 = (b1 << 3) | (b1 >> 2);
        int32_t ravg = (r0 + r1 + 1) / 2;
        int32_t gavg = (g0 + g1 + 1) / 2;
        int32_t bavg = (b0 + b1 + 1) / 2;
        int32_t y0 = ((66 * r0 + 129 * g0 + 25 * b0 + 128) >> 8) + 16;
        int32_t y1 = ((66 * r1 + 129 * g1 + 25 * b1 + 128) >> 8) + 16;
        int32_t u = ((-38 * ravg - 74 * gavg + 112 * bavg + 128) >> 8) + 128;
        int32_t v = ((112 * ravg - 94 * gavg - 18 * bavg + 128) >> 8) + 128;

        dst[0] = app_uvc_clamp_u8(y0);
        dst[1] = app_uvc_clamp_u8(u);
        dst[2] = app_uvc_clamp_u8(y1);
        dst[3] = app_uvc_clamp_u8(v);
        dst += 4;
    }
}

static void app_uvc_streaming_active(struct uvcl_callbacks *callbacks,
                                     UVCL_StreamConf_t stream)
{
    (void)callbacks;
    (void)stream;
    g_991_uvc_active_count++;
    g_991_uvc_stream_active = 1U;
    g_991_uvc_state = 5;
}

static void app_uvc_streaming_inactive(struct uvcl_callbacks *callbacks)
{
    (void)callbacks;
    g_991_uvc_inactive_count++;
    g_991_uvc_stream_active = 0U;
    uvc_frame_flying = 0U;
    if (uvc_record_requested != 0U)
    {
        if (uvc_record_start_ms == 0U)
        {
            g_991_uvc_record_frame_count = 0U;
            g_991_uvc_record_remaining_ms = uvc_record_duration_ms;
            g_991_uvc_record_state = 1;
        }
        else
        {
            uvc_record_requested = 0U;
            uvc_record_start_ms = 0U;
            g_991_uvc_record_remaining_ms = 0U;
            g_991_uvc_record_state = 3;
        }
    }
    g_991_uvc_state = 4;
}

static void app_uvc_frame_release(struct uvcl_callbacks *callbacks, void *frame)
{
    (void)callbacks;
    (void)frame;
    uvc_frame_flying = 0U;
}

int32_t app_uvc_stream_start(void)
{
    UINT status;

    g_991_uvc_state = 1;
    status = tx_thread_create(&uvc_thread, "YUY2 UVC", app_uvc_thread_entry, 0,
                              uvc_thread_stack, sizeof(uvc_thread_stack),
                              TX_MAX_PRIORITIES - 5, TX_MAX_PRIORITIES - 5,
                              1, TX_AUTO_START);
    if (status != TX_SUCCESS)
    {
        g_991_uvc_state = -1;
        return -1;
    }

    return 0;
}

int32_t app_uvc_record_request(uint32_t duration_ms)
{
    if (duration_ms == 0U)
    {
        return -1;
    }

    if (uvc_record_requested != 0U)
    {
        return -2;
    }

    uvc_record_duration_ms = duration_ms;
    uvc_record_start_ms = 0U;
    uvc_record_requested = 1U;
    g_991_uvc_record_frame_count = 0U;
    g_991_uvc_record_remaining_ms = duration_ms;
    g_991_uvc_encode_error_count = 0U;
    g_991_uvc_drop_count = 0U;
    g_uvcl_packet_submit_count = 0U;
    g_uvcl_payload_done_count = 0U;
    g_991_uvc_record_request_count++;
    g_991_uvc_record_state = 1;

    return 0;
}

static VOID app_uvc_thread_entry(ULONG input)
{
    UVCL_Conf_t uvc_config = {0};
    uint32_t sleep_ticks;
    uint32_t next_frame_tick = 0U;

    (void)input;
    g_991_uvc_state = 2;

    uvc_config.streams_nb = 1;
    uvc_config.streams[0].payload_type = UVCL_PAYLOAD_UNCOMPRESSED_YUY2;
    uvc_config.streams[0].width = LCD_BG_WIDTH;
    uvc_config.streams[0].height = LCD_BG_HEIGHT;
    uvc_config.streams[0].fps = UVC_FPS;
    uvc_config.streams[0].dwMaxVideoFrameSize = UVC_YUY2_FRAME_SIZE;
    uvc_config.is_immediate_mode = 0;

    uvc_callbacks.streaming_active = app_uvc_streaming_active;
    uvc_callbacks.streaming_inactive = app_uvc_streaming_inactive;
    uvc_callbacks.frame_release = app_uvc_frame_release;
    if (UVCL_Init(USB1_OTG_HS, &uvc_config, &uvc_callbacks) != 0)
    {
        g_991_uvc_state = -3;
        return;
    }

    g_991_uvc_state = 4;
    sleep_ticks = TX_TIMER_TICKS_PER_SECOND / UVC_FPS;
    if (sleep_ticks == 0U)
    {
        sleep_ticks = 1U;
    }

    for (;;)
    {
        uint32_t start_tick;
        uint8_t *camera_frame;

        if ((g_991_uvc_stream_active == 0U)
            || (uvc_record_requested == 0U)
            || (uvc_frame_flying != 0U))
        {
            tx_thread_sleep(1U);
            continue;
        }

        if ((uvc_record_start_ms != 0U)
            && ((HAL_GetTick() - uvc_record_start_ms)
                >= uvc_record_duration_ms))
        {
            uvc_record_requested = 0U;
            uvc_record_start_ms = 0U;
            g_991_uvc_record_remaining_ms = 0U;
            g_991_uvc_record_state = 3;
            continue;
        }

        camera_frame = app_lcd_get_display_buffer();
        start_tick = HAL_GetTick();
        app_uvc_rgb565_to_yuy2((const uint16_t *)camera_frame,
                               uvc_yuy2_buffer,
                               LCD_BG_WIDTH * LCD_BG_HEIGHT);
        g_991_uvc_last_encode_ms = HAL_GetTick() - start_tick;
        g_991_uvc_last_frame_size = UVC_YUY2_FRAME_SIZE;
        uvc_frame_flying = 1U;
        if (UVCL_ShowFrame(uvc_yuy2_buffer, UVC_YUY2_FRAME_SIZE) == 0)
        {
            uint32_t now_ms = HAL_GetTick();

            if (uvc_record_start_ms == 0U)
            {
                uvc_record_start_ms = now_ms;
                next_frame_tick = tx_time_get();
                g_991_uvc_record_state = 2;
            }

            g_991_uvc_frame_count++;
            g_991_uvc_record_frame_count++;
            if ((now_ms - uvc_record_start_ms) < uvc_record_duration_ms)
            {
                g_991_uvc_record_remaining_ms =
                    uvc_record_duration_ms - (now_ms - uvc_record_start_ms);
            }
            else
            {
                g_991_uvc_record_remaining_ms = 0U;
            }
        }
        else
        {
            uvc_frame_flying = 0U;
            g_991_uvc_drop_count++;
        }

        next_frame_tick += sleep_ticks;
        if ((int32_t)(next_frame_tick - tx_time_get()) > 0)
        {
            tx_thread_sleep(next_frame_tick - tx_time_get());
        }
        else
        {
            next_frame_tick = tx_time_get();
        }
    }
}

void HAL_PCD_MspInit(PCD_HandleTypeDef *hpcd)
{
    if (hpcd->Instance != USB1_OTG_HS)
    {
        return;
    }

    __HAL_RCC_PWR_CLK_ENABLE();
    HAL_PWREx_EnableVddUSBVMEN();
    while (__HAL_PWR_GET_FLAG(PWR_FLAG_USB33RDY) == 0U)
    {
    }
    HAL_PWREx_EnableVddUSB();

    __HAL_RCC_USB1_OTG_HS_CLK_ENABLE();
    USB1_HS_PHYC->USBPHYC_CR &= ~(0x7U << 4U);
    USB1_HS_PHYC->USBPHYC_CR |= (0x2U << 4U);
    __HAL_RCC_USB1_OTG_HS_PHY_CLK_ENABLE();

    HAL_NVIC_SetPriority(USB1_OTG_HS_IRQn, 7U, 0U);
    HAL_NVIC_EnableIRQ(USB1_OTG_HS_IRQn);
}

/**
 ****************************************************************************************************
 * @file        app.c
 * @author      正点原子团队(ALIENTEK)
 * @version     V1.0
 * @date        2025-01-13
 * @brief       app.c文件
 * @license     Copyright (c) 2020-2032, 广州市星翼电子科技有限公司
 ****************************************************************************************************
 * @attention
 *
 * 实验平台:正点原子 N647开发板
 * 在线视频:www.yuanzige.com
 * 技术论坛:www.openedv.com
 * 公司网址:www.alientek.com
 * 购买地址:openedv.taobao.com
 *
 ****************************************************************************************************
 */

#include "app.h"
#include "main.h"
#include "app_config.h"
#include "app_utils.h"
#include "app_lcd.h"
#include "app_camera.h"
#include "app_bqueue.h"
#include "app_cpuload.h"
#include "app_postprocess.h"
#include "app_guest.h"
#include "app_usb_cdc.h"
#include "tx_api.h"
#include "cmw_camera.h"
#include "ll_aton_runtime.h"
#include "face_detect.h"
#include "faceid.h"
#include "face_gallery.h"
#include <stdio.h>
#include <math.h>

typedef struct {
    int32_t nb_detect;
    od_pp_outBuffer_t detects[AI_FD_PP_MAX_BOXES_LIMIT];
    char names[AI_FD_PP_MAX_BOXES_LIMIT][FACE_GALLERY_NAME_SIZE];
    int32_t enroll_state;
    uint32_t enroll_sample_count;
    uint32_t nn_period_ms;
    uint32_t inf_ms;
    uint32_t pp_ms;
    uint32_t disp_ms;
} app_display_info_t;

typedef struct {
    TX_SEMAPHORE update;
    TX_MUTEX lock;
    app_display_info_t info;
} app_display_t;

#define FACEID_INPUT_WIDTH      112
#define FACEID_INPUT_HEIGHT     112
#define FACEID_INPUT_CHANNELS   3
#define USER1_DEBOUNCE_MS       150U
#define USER1_LONG_PRESS_MS      2000U
#define FACE_RECOGNITION_THRESHOLD 0.75f
#define FACEID_EMBEDDING_SIZE   (LL_ATON_FACEID_OUT_1_SIZE_BYTES / sizeof(float32_t))

typedef struct {
    uint8_t b;
    uint8_t g;
    uint8_t r;
} app_bgr888_t;

typedef struct {
    od_pp_outBuffer_t detection;
    float32_t landmarks[FACE_NB_LANDMARKS * 2];
    float32_t embedding[FACEID_EMBEDDING_SIZE];
    int32_t embedding_valid;
    float32_t brightness;
    float32_t contrast;
    float32_t sharpness;
} app_face_result_t;

typedef struct {
    uint32_t frame_id;
    int32_t nb_faces;
    app_face_result_t faces[AI_FD_PP_MAX_BOXES_LIMIT];
} app_nn_result_t;

_Static_assert(sizeof(app_bgr888_t) == FACEID_INPUT_CHANNELS, "Unexpected BGR888 pixel size");
_Static_assert(FACEID_INPUT_WIDTH * FACEID_INPUT_HEIGHT * FACEID_INPUT_CHANNELS == LL_ATON_FACEID_IN_1_SIZE_BYTES, "FaceID input dimensions do not match generated model");
_Static_assert(sizeof(app_nn_result_t) <= NN_BUFFER_OUT_SIZE, "app_nn_result_t does not fit in nn_output_buffers");
_Static_assert(FACE_GALLERY_EMBEDDING_SIZE == FACEID_EMBEDDING_SIZE, "Gallery and FaceID embedding dimensions do not match");
_Static_assert(APP_GUEST_EMBEDDING_SIZE == FACEID_EMBEDDING_SIZE, "Guest and FaceID embedding dimensions do not match");

static TX_SEMAPHORE isp_semaphore;

static void app_camera_display_pipe_vsync_cb(void);
static void app_camera_display_pipe_frame_cb(void);
static void app_camera_nn_pipe_frame_cb(void);
static void app_camera_bgr_to_rgb_chw(const uint8_t *src, uint8_t *dst);
static int32_t  app_face_align_to_chw(const uint8_t *src_data, const float landmarks[FACE_NB_LANDMARKS * 2], uint8_t *dst);
static int32_t app_embedding_l2_normalize(float32_t embedding[FACEID_EMBEDDING_SIZE]);
static float32_t app_embedding_cosine_similarity(const float32_t a[FACEID_EMBEDDING_SIZE], const float32_t b[FACEID_EMBEDDING_SIZE]);
static const char *app_face_recognize(const float32_t embedding[FACEID_EMBEDDING_SIZE], float32_t *best_similarity);

static TX_THREAD nn_thread;
static UCHAR nn_thread_stack[4096];
static TX_THREAD pp_thread;
static UCHAR pp_thread_stack[4096];
static TX_THREAD dp_thread;
static UCHAR dp_thread_stack[4096];
static TX_THREAD isp_thread;
static UCHAR isp_thread_stack[4096];

static VOID nn_thread_entry(ULONG id);
static VOID pp_thread_entry(ULONG id);
static VOID dp_thread_entry(ULONG id);
static VOID isp_thread_entry(ULONG id);

static app_display_t display;

LL_ATON_DECLARE_NAMED_NN_INSTANCE_AND_INTERFACE(fd);
LL_ATON_DECLARE_NAMED_NN_INSTANCE_AND_INTERFACE(faceid);
static uint8_t nn_input_buffers[2][NN_WIDTH * NN_HEIGHT * NN_BPP] __attribute__((aligned(32))) __attribute__((section(".EXTRAM")));
static uint8_t fd_input_buffer[LL_ATON_FD_IN_1_SIZE_BYTES] __attribute__((aligned(32)));
static uint8_t faceid_input_buffer[LL_ATON_FACEID_IN_1_SIZE_BYTES] __attribute__((aligned(32)));
static float faceid_output_buffer[LL_ATON_FACEID_OUT_1_SIZE_BYTES / sizeof(float)] __attribute__((aligned(32)));
static app_bqueue_t nn_input_queue;
static uint8_t nn_output_buffers[2][ALIGN_VALUE(NN_BUFFER_OUT_SIZE, 32)] __attribute__((aligned(32)));
static app_bqueue_t nn_output_queue;

static app_cpuload_t cpuload;

volatile int32_t g_991_app_state;
volatile uint32_t g_991_display_frame_count;
volatile uint32_t g_991_nn_frame_count;
volatile uint32_t g_991_inference_count;
volatile uint32_t g_991_inference_ms;
volatile int32_t g_991_detection_count;
volatile uint32_t g_991_user1_button_state;
volatile uint32_t g_991_tamp_button_state;
volatile float g_991_recognition_similarity = -1.0f;
volatile int32_t g_991_recognition_state;

static void app_display_network_output(app_display_info_t *display_info);

void app_run(void)
{
    g_991_app_state = 1;
    app_lcd_init();
    g_991_app_state = 2;
    app_bqueue_init(&nn_input_queue, 2, (uint8_t *[2]){nn_input_buffers[0], nn_input_buffers[1]});
    app_bqueue_init(&nn_output_queue, 2, (uint8_t *[2]){nn_output_buffers[0], nn_output_buffers[1]});
    (void)LL_ATON_Set_User_Input_Buffer_faceid(0, faceid_input_buffer, sizeof(faceid_input_buffer));
    (void)LL_ATON_Set_User_Output_Buffer_faceid(0, faceid_output_buffer, sizeof(faceid_output_buffer));
    app_cpuload_init(&cpuload);
    app_guest_init();
    if (app_camera_init(app_camera_display_pipe_vsync_cb, app_camera_display_pipe_frame_cb, NULL, app_camera_nn_pipe_frame_cb) != 0)
    {
        g_991_app_state = -3;
        return;
    }
    g_991_app_state = 3;

    tx_semaphore_create(&isp_semaphore, NULL, 0);
    tx_semaphore_create(&display.update, NULL, 0);
    tx_mutex_create(&display.lock, NULL, TX_INHERIT);

    if (app_camera_display_pipe_start(app_lcd_get_bg_buffer(), CMW_MODE_CONTINUOUS) != 0)
    {
        g_991_app_state = -4;
        return;
    }

    tx_thread_create(&nn_thread, "NN Thread", nn_thread_entry, 0, nn_thread_stack, sizeof(nn_thread_stack), TX_MAX_PRIORITIES - 3, TX_MAX_PRIORITIES - 3, 10, TX_AUTO_START);
    tx_thread_create(&pp_thread, "PP Thread", pp_thread_entry, 0, pp_thread_stack, sizeof(pp_thread_stack), TX_MAX_PRIORITIES - 2, TX_MAX_PRIORITIES - 2, 10, TX_AUTO_START);
    tx_thread_create(&dp_thread, "DP Thread", dp_thread_entry, 0, dp_thread_stack, sizeof(dp_thread_stack), TX_MAX_PRIORITIES - 2, TX_MAX_PRIORITIES - 2, 10, TX_AUTO_START);
    tx_thread_create(&isp_thread, "ISP Thread", isp_thread_entry, 0, isp_thread_stack, sizeof(isp_thread_stack), TX_MAX_PRIORITIES - 4, TX_MAX_PRIORITIES - 4, 10, TX_AUTO_START);
    (void)app_usb_cdc_start();
    g_991_app_state = 4;
}

static void app_camera_display_pipe_vsync_cb(void)
{
    tx_semaphore_put(&isp_semaphore);
}

static void app_camera_display_pipe_frame_cb(void)
{
    g_991_display_frame_count++;
    app_lcd_switch_bg_buffer();
    app_camera_display_pipe_set_address(app_lcd_get_bg_buffer());
}

static void app_camera_nn_pipe_frame_cb(void)
{
    uint8_t *buffer;

    g_991_nn_frame_count++;

    buffer = app_bqueue_get_free(&nn_input_queue, 0);
    if (buffer != NULL)
    {
        app_camera_nn_pipe_set_address(buffer);
        app_bqueue_put_ready(&nn_input_queue);
    }
}

static void app_camera_bgr_to_rgb_chw(const uint8_t *src, uint8_t *dst)
{
    const uint32_t plane_size = NN_WIDTH * NN_HEIGHT;

    for (uint32_t i = 0; i < plane_size; i++)
    {
        dst[i] = src[3 * i + 2];
        dst[plane_size + i] = src[3 * i + 1];
        dst[2 * plane_size + i] = src[3 * i];
    }
}

static int32_t app_face_align_to_chw(const uint8_t *src_data, const float landmarks[FACE_NB_LANDMARKS * 2], uint8_t *dst)
{
  static const float canonical[FACE_NB_LANDMARKS][2] = {
    {38.2946f, 51.6963f}, {73.5318f, 51.5014f},
    {56.0252f, 71.7366f}, {41.5493f, 92.3655f},
    {70.7299f, 92.2041f}
  };
  float src_mean_x = 0.0f, src_mean_y = 0.0f;
  float dst_mean_x = 0.0f, dst_mean_y = 0.0f;
  float dot = 0.0f, cross = 0.0f, norm = 0.0f;

  for (int i = 0; i < FACE_NB_LANDMARKS; i++) {
    src_mean_x += landmarks[2 * i] * NN_WIDTH;
    src_mean_y += landmarks[2 * i + 1] * NN_HEIGHT;
    dst_mean_x += canonical[i][0];
    dst_mean_y += canonical[i][1];
  }
  src_mean_x /= FACE_NB_LANDMARKS;
  src_mean_y /= FACE_NB_LANDMARKS;
  dst_mean_x /= FACE_NB_LANDMARKS;
  dst_mean_y /= FACE_NB_LANDMARKS;

  for (int i = 0; i < FACE_NB_LANDMARKS; i++) {
    float sx = landmarks[2 * i] * NN_WIDTH - src_mean_x;
    float sy = landmarks[2 * i + 1] * NN_HEIGHT - src_mean_y;
    float dx = canonical[i][0] - dst_mean_x;
    float dy = canonical[i][1] - dst_mean_y;
    dot += sx * dx + sy * dy;
    cross += sx * dy - sy * dx;
    norm += sx * sx + sy * sy;
  }
  if (norm < 1.0f)
    return -1;

  float a = dot / norm;
  float b = cross / norm;
  float tx = dst_mean_x - a * src_mean_x + b * src_mean_y;
  float ty = dst_mean_y - b * src_mean_x - a * src_mean_y;
  float transform_norm = a * a + b * b;
  if (transform_norm < 1.0e-6f)
    return -1;

  const app_bgr888_t *src = (const app_bgr888_t *)src_data;
  const int plane_size = FACEID_INPUT_WIDTH * FACEID_INPUT_HEIGHT;
  for (int y = 0; y < FACEID_INPUT_HEIGHT; y++) {
    for (int x = 0; x < FACEID_INPUT_WIDTH; x++) {
      float ux = (float)x - tx;
      float uy = (float)y - ty;
      float src_x = (a * ux + b * uy) / transform_norm;
      float src_y = (-b * ux + a * uy) / transform_norm;
      int out_idx = y * FACEID_INPUT_WIDTH + x;

      if (src_x < 0.0f || src_y < 0.0f ||
          src_x > (float)(NN_WIDTH - 1) || src_y > (float)(NN_HEIGHT - 1)) {
        dst[out_idx] = 0;
        dst[plane_size + out_idx] = 0;
        dst[2 * plane_size + out_idx] = 0;
        continue;
      }

      int x0 = (int)src_x;
      int y0 = (int)src_y;
      int32_t x1 = (x0 + 1 < NN_WIDTH) ? x0 + 1 : NN_WIDTH - 1;
      int32_t y1 = (y0 + 1 < NN_HEIGHT) ? y0 + 1 : NN_HEIGHT - 1;
      float wx = src_x - (float)x0;
      float wy = src_y - (float)y0;
      const app_bgr888_t p00 = src[y0 * NN_WIDTH + x0];
      const app_bgr888_t p10 = src[y0 * NN_WIDTH + x1];
      const app_bgr888_t p01 = src[y1 * NN_WIDTH + x0];
      const app_bgr888_t p11 = src[y1 * NN_WIDTH + x1];
#define BILERP_CHANNEL(channel) \
      ((1.0f - wy) * ((1.0f - wx) * p00.channel + wx * p10.channel) + \
       wy * ((1.0f - wx) * p01.channel + wx * p11.channel))
      dst[out_idx] = (uint8_t)(BILERP_CHANNEL(r) + 0.5f);
      dst[plane_size + out_idx] = (uint8_t)(BILERP_CHANNEL(g) + 0.5f);
      dst[2 * plane_size + out_idx] = (uint8_t)(BILERP_CHANNEL(b) + 0.5f);
#undef BILERP_CHANNEL
    }
  }
  return 0;
}

static int32_t app_embedding_l2_normalize(float32_t embedding[FACEID_EMBEDDING_SIZE])
{
    float32_t norm_sq = 0.0f;

    for (int32_t i = 0; i < FACEID_EMBEDDING_SIZE; i++)
    {
        norm_sq += embedding[i] * embedding[i];
    }

    if (!isfinite(norm_sq) || norm_sq < 1.0e-12f)
    {
        return -1;
    }

    float32_t inv_norm = 1.0f / sqrtf(norm_sq);

    for (int32_t i = 0; i < FACEID_EMBEDDING_SIZE; i++)
    {
        embedding[i] *= inv_norm;
    }

    return 0;
}

static float32_t app_embedding_cosine_similarity(const float32_t a[FACEID_EMBEDDING_SIZE], const float32_t b[FACEID_EMBEDDING_SIZE])
{
    float32_t similarity = 0.0f;

    for (int32_t i = 0; i < FACEID_EMBEDDING_SIZE; i++)
    {
        similarity += a[i] * b[i];
    }

    return similarity;
}

static const char *app_face_recognize(
    const float32_t embedding[FACEID_EMBEDDING_SIZE],
    float32_t *best_similarity)
{
    const char *name = "unknown";

    *best_similarity = -1.0f;

    for (uint32_t i = 0; i < g_face_gallery_count; i++)
    {
        float32_t similarity =
            app_embedding_cosine_similarity(
                g_face_gallery[i].embedding,
                embedding);

        if (similarity > *best_similarity)
        {
            *best_similarity = similarity;
            name = g_face_gallery[i].name;
        }
    }

    float32_t guest_similarity = app_guest_best_similarity(embedding);
    if (guest_similarity > *best_similarity)
    {
        *best_similarity = guest_similarity;
        name = "guest";
    }

    if (*best_similarity < FACE_RECOGNITION_THRESHOLD)
    {
        name = "unknown";
    }

    return name;
}

static VOID nn_thread_entry(ULONG id)
{
    uint8_t *nn_pipe_dst;
    uint8_t *capture_buffer;
    uint8_t *output_buffer;
    uint32_t nn_period[2];
    uint32_t nn_period_ms;
    uint32_t time_stamp;
    uint32_t inf_ms;

    app_nn_result_t *nn_result;
    uint32_t frame_id = 0;
    int32_t i;

    centerface_pp_static_param_t pp_params;
    void *fd_outputs[FD_OUT_NUM];
    od_pp_outBuffer_t pp_boxes[AI_FD_PP_MAX_BOXES_LIMIT];

    struct {
        od_pp_out_t boxes;
        float32_t landmarks[AI_FD_PP_MAX_BOXES_LIMIT]
                        [FACE_NB_LANDMARKS * 2];
    } pp_output;

    uint32_t pp_start;
    uint32_t pp_ms;

    app_postprocess_init(&pp_params);
    pp_output.boxes.pOutBuff = pp_boxes;

    nn_period[1] = HAL_GetTick();

    nn_pipe_dst = app_bqueue_get_free(&nn_input_queue, 0);

    if ((nn_pipe_dst == NULL) || (app_camera_nn_pipe_start(nn_pipe_dst, CMW_MODE_CONTINUOUS) != 0))
    {
        g_991_app_state = -5;
        return;
    }

    while (1)
    {
        nn_period[0] = nn_period[1];
        nn_period[1] = HAL_GetTick();
        nn_period_ms = nn_period[1] - nn_period[0];

        capture_buffer = app_bqueue_get_ready(&nn_input_queue);
        output_buffer = app_bqueue_get_free(&nn_output_queue, 1);

        SCB_InvalidateDCache_by_Addr((uint32_t *)capture_buffer, ALIGN_VALUE(NN_WIDTH * NN_HEIGHT * NN_BPP, 32));
        app_camera_bgr_to_rgb_chw(capture_buffer, fd_input_buffer);
        SCB_CleanDCache_by_Addr((uint32_t *)fd_input_buffer, ALIGN_VALUE(LL_ATON_FD_IN_1_SIZE_BYTES, 32));

        time_stamp = HAL_GetTick();
        LL_ATON_Set_User_Input_Buffer_fd(0, fd_input_buffer, LL_ATON_FD_IN_1_SIZE_BYTES);
        SCB_InvalidateDCache_by_Addr((uint32_t *)output_buffer, ALIGN_VALUE(NN_BUFFER_OUT_SIZE, 32));
        LL_ATON_Set_User_Output_Buffer_fd(0, output_buffer, LL_ATON_FD_OUT_1_SIZE_BYTES);
        LL_ATON_Set_User_Output_Buffer_fd(1, output_buffer + LL_ATON_FD_OUT_1_SIZE_BYTES, LL_ATON_FD_OUT_2_SIZE_BYTES);
        LL_ATON_Set_User_Output_Buffer_fd(2, output_buffer + LL_ATON_FD_OUT_1_SIZE_BYTES + LL_ATON_FD_OUT_2_SIZE_BYTES, LL_ATON_FD_OUT_3_SIZE_BYTES);
        LL_ATON_Set_User_Output_Buffer_fd(3, output_buffer + LL_ATON_FD_OUT_1_SIZE_BYTES + LL_ATON_FD_OUT_2_SIZE_BYTES + LL_ATON_FD_OUT_3_SIZE_BYTES, LL_ATON_FD_OUT_4_SIZE_BYTES);
        LL_ATON_RT_Main(&NN_Instance_fd);
        inf_ms = HAL_GetTick() - time_stamp;
        g_991_inference_ms = inf_ms;
        g_991_inference_count++;

        fd_outputs[FD_OUT_SCALE] = output_buffer;
        fd_outputs[FD_OUT_LANDMARKS] = output_buffer + LL_ATON_FD_OUT_1_SIZE_BYTES;
        fd_outputs[FD_OUT_HEATMAP] = output_buffer + LL_ATON_FD_OUT_1_SIZE_BYTES + LL_ATON_FD_OUT_2_SIZE_BYTES;
        fd_outputs[FD_OUT_OFFSET] = output_buffer + LL_ATON_FD_OUT_1_SIZE_BYTES + LL_ATON_FD_OUT_2_SIZE_BYTES + LL_ATON_FD_OUT_3_SIZE_BYTES;

        pp_output.boxes.nb_detect = 0;

        pp_start = HAL_GetTick();
        app_postprocess_run(fd_outputs, FD_OUT_NUM, &pp_output, &pp_params);
        pp_ms = HAL_GetTick() - pp_start;

        nn_result = (app_nn_result_t *)output_buffer;
        nn_result->frame_id = frame_id++;
        nn_result->nb_faces = pp_output.boxes.nb_detect;
        g_991_detection_count = nn_result->nb_faces;

        for (i = 0; i < nn_result->nb_faces; i++)
        {
            nn_result->faces[i].detection =
                pp_output.boxes.pOutBuff[i];
            nn_result->faces[i].embedding_valid = 0;
            nn_result->faces[i].brightness = 0.0f;
            nn_result->faces[i].contrast = 0.0f;
            nn_result->faces[i].sharpness = 0.0f;

            for (int32_t j = 0; j < FACE_NB_LANDMARKS * 2; j++)
            {
                nn_result->faces[i].landmarks[j] =
                    pp_output.landmarks[i][j];
            }

            if (app_face_align_to_chw(capture_buffer, nn_result->faces[i].landmarks, faceid_input_buffer) != 0)
            {
                continue;
            }

            if (app_guest_is_enrolling())
            {
                app_guest_measure_aligned_face(
                    faceid_input_buffer,
                    &nn_result->faces[i].brightness,
                    &nn_result->faces[i].contrast,
                    &nn_result->faces[i].sharpness);
            }

            SCB_CleanDCache_by_Addr((uint32_t *)faceid_input_buffer, ALIGN_VALUE(LL_ATON_FACEID_IN_1_SIZE_BYTES, 32));

            SCB_InvalidateDCache_by_Addr((uint32_t *)faceid_output_buffer, ALIGN_VALUE(LL_ATON_FACEID_OUT_1_SIZE_BYTES, 32));

            LL_ATON_RT_Main(&NN_Instance_faceid);

            SCB_InvalidateDCache_by_Addr((uint32_t *)faceid_output_buffer, ALIGN_VALUE(LL_ATON_FACEID_OUT_1_SIZE_BYTES, 32));

            for (int32_t j = 0; j < FACEID_EMBEDDING_SIZE; j++)
            {
                nn_result->faces[i].embedding[j] = faceid_output_buffer[j];
            }

            nn_result->faces[i].embedding_valid = 1;
        }

        app_bqueue_put_free(&nn_input_queue);
        app_bqueue_put_ready(&nn_output_queue);

        tx_mutex_get(&display.lock, TX_WAIT_FOREVER);
        display.info.inf_ms = inf_ms;
        display.info.nn_period_ms = nn_period_ms;
        display.info.pp_ms = pp_ms;
        tx_mutex_put(&display.lock);
    }
}

static VOID pp_thread_entry(ULONG id)
{
    GPIO_PinState user1_previous = USER1_RELEASED_STATE;
    GPIO_PinState user1_current;
    GPIO_PinState tamp_previous = TAMP_RELEASED_STATE;
    GPIO_PinState tamp_current;
    static int32_t user1_press_seen = 0;
    static uint32_t user1_last_press_ms = 0U;
    static uint32_t user1_press_start_ms = 0U;
    static int32_t user1_press_active = 0;
    static uint32_t tamp_last_press_ms = 0U;
    static uint32_t tamp_press_start_ms = 0U;
    static int32_t tamp_press_active = 0;

    uint8_t *output_buffer;
    app_nn_result_t *nn_result;
    app_guest_face_t guest_face;
    int32_t i;
    const char *face_names[AI_FD_PP_MAX_BOXES_LIMIT];
    float32_t face_similarities[AI_FD_PP_MAX_BOXES_LIMIT];

    while (1)
    {
        output_buffer = app_bqueue_get_ready(&nn_output_queue);
        nn_result = (app_nn_result_t *)output_buffer;

        user1_current = HAL_GPIO_ReadPin(USER1_GPIO_Port, USER1_Pin);
        tamp_current = HAL_GPIO_ReadPin(TAMP_GPIO_Port, TAMP_Pin);
        g_991_user1_button_state = (uint32_t)user1_current;
        g_991_tamp_button_state = (uint32_t)tamp_current;

        if ((user1_previous == USER1_RELEASED_STATE)
            && (user1_current == USER1_PRESSED_STATE))
        {
            uint32_t press_ms = HAL_GetTick();

            if ((user1_press_seen == 0)
                || ((press_ms - user1_last_press_ms)
                    >= USER1_DEBOUNCE_MS))
            {
                user1_press_seen = 1;
                user1_last_press_ms = press_ms;
                user1_press_start_ms = press_ms;
                user1_press_active = 1;
            }
        }
        else if ((user1_previous == USER1_PRESSED_STATE)
                 && (user1_current == USER1_RELEASED_STATE)
                 && (user1_press_active != 0))
        {
            uint32_t press_duration_ms =
                HAL_GetTick() - user1_press_start_ms;

            user1_press_active = 0;

            if (press_duration_ms >= USER1_LONG_PRESS_MS)
            {
                app_guest_clear();
                printf("GUEST CLEARED\r\n");
            }
            else if (press_duration_ms >= 50U)
            {
                app_guest_enrollment_start();
            }
        }

        user1_previous = user1_current;

        if ((tamp_previous == TAMP_RELEASED_STATE)
            && (tamp_current == TAMP_PRESSED_STATE))
        {
            uint32_t press_ms = HAL_GetTick();

            if ((tamp_press_active == 0)
                && ((press_ms - tamp_last_press_ms) >= USER1_DEBOUNCE_MS))
            {
                tamp_last_press_ms = press_ms;
                tamp_press_start_ms = press_ms;
                tamp_press_active = 1;
            }
        }
        else if ((tamp_previous == TAMP_PRESSED_STATE)
                 && (tamp_current == TAMP_RELEASED_STATE)
                 && (tamp_press_active != 0))
        {
            uint32_t press_duration_ms =
                HAL_GetTick() - tamp_press_start_ms;

            tamp_press_active = 0;
            if (press_duration_ms >= 50U)
            {
                int32_t export_status = app_guest_export();
                printf("GUEST EXPORT status=%ld usb=%ld\r\n",
                       (long)export_status,
                       (long)g_991_usb_cdc_state);
            }
        }

        tamp_previous = tamp_current;

        for (i = 0; i < nn_result->nb_faces; i++)
        {
            if ((nn_result->faces[i].embedding_valid != 0)
                && (app_embedding_l2_normalize(
                        nn_result->faces[i].embedding) != 0))
            {
                nn_result->faces[i].embedding_valid = 0;
            }
        }

        if (nn_result->nb_faces == 1)
        {
            guest_face.confidence = nn_result->faces[0].detection.conf;
            guest_face.x_center = nn_result->faces[0].detection.x_center;
            guest_face.y_center = nn_result->faces[0].detection.y_center;
            guest_face.width = nn_result->faces[0].detection.width;
            guest_face.height = nn_result->faces[0].detection.height;
            guest_face.landmarks = nn_result->faces[0].landmarks;
            guest_face.embedding = nn_result->faces[0].embedding;
            guest_face.embedding_valid = nn_result->faces[0].embedding_valid;
            guest_face.brightness = nn_result->faces[0].brightness;
            guest_face.contrast = nn_result->faces[0].contrast;
            guest_face.sharpness = nn_result->faces[0].sharpness;
            app_guest_process_frame(HAL_GetTick(), nn_result->nb_faces,
                                    &guest_face);
        }
        else
        {
            app_guest_process_frame(HAL_GetTick(), nn_result->nb_faces, NULL);
        }

        g_991_recognition_similarity = -1.0f;
        g_991_recognition_state = 0;

        for (i = 0; i < nn_result->nb_faces; i++)
        {
            face_names[i] = "unknown";
            face_similarities[i] = -1.0f;

            if (nn_result->faces[i].embedding_valid != 0)
            {
                face_names[i] =
                    app_face_recognize(
                        nn_result->faces[i].embedding,
                        &face_similarities[i]);

                if (i == 0)
                {
                    g_991_recognition_similarity =
                        face_similarities[i];
                    g_991_recognition_state =
                        (face_similarities[i] >=
                         FACE_RECOGNITION_THRESHOLD)
                            ? 2
                            : 1;
                }
            }
        }

        tx_mutex_get(&display.lock, TX_WAIT_FOREVER);
        display.info.nb_detect = nn_result->nb_faces;

        for (i = 0; i < nn_result->nb_faces; i++)
        {
            display.info.detects[i] = nn_result->faces[i].detection;

            snprintf(display.info.names[i], FACE_GALLERY_NAME_SIZE, "%s", face_names[i]);
        }

        display.info.enroll_state = g_991_enroll_state;
        display.info.enroll_sample_count = g_991_enroll_sample_count;

        tx_mutex_put(&display.lock);

        if (!app_guest_is_enrolling()
            && ((g_face_gallery_count > 0U) || (g_991_guest_valid != 0))
            && ((nn_result->frame_id % 30U) == 0U))
        {
            for (i = 0; i < nn_result->nb_faces; i++)
            {
                if (nn_result->faces[i].embedding_valid != 0)
                {
                    printf(
                        "FACEID face=%ld name=%s similarity=%.6f\r\n",
                        (long)i,
                        face_names[i],
                        face_similarities[i]);
                }
            }
        }

        app_bqueue_put_free(&nn_output_queue);
        tx_semaphore_ceiling_put(&display.update, 1);
    }
}

static VOID dp_thread_entry(ULONG id)
{
    uint32_t disp_ms = 0;
    app_display_info_t display_info;
    uint32_t time_stamp;

    while (1)
    {
        tx_semaphore_get(&display.update, TX_WAIT_FOREVER);
        tx_mutex_get(&display.lock, TX_WAIT_FOREVER);
        display_info = display.info;
        tx_mutex_put(&display.lock);
        display_info.disp_ms = disp_ms;

        time_stamp = HAL_GetTick();
        app_display_network_output(&display_info);
        disp_ms = HAL_GetTick() - time_stamp;
    }
}

static VOID isp_thread_entry(ULONG id)
{
    while (1)
    {
        tx_semaphore_get(&isp_semaphore, TX_WAIT_FOREVER);

        app_camera_isp_update();
    }
}

static uint8_t app_clamp_point(int32_t *x, int32_t *y)
{
    int32_t xi;
    int32_t yi;

    xi = *x;
    yi = *y;

    if (*x < 0)
    {
        *x = 0;
    }

    if (*y < 0)
    {
        *y = 0;
    }

    if (*x >= LCD_BG_WIDTH)
    {
        *x = LCD_BG_WIDTH - 1;
    }

    if (*y >= LCD_BG_HEIGHT)
    {
        *y = LCD_BG_HEIGHT - 1;
    }

    return (xi != *x) || (yi != *y);
}

static void app_display_detection(od_pp_outBuffer_t *detect, const char *name)
{
    int32_t xc;
    int32_t yc;
    int32_t x0;
    int32_t y0;
    int32_t x1;
    int32_t y1;
    int32_t w;
    int32_t h;

    xc = (int32_t)(LCD_BG_WIDTH * detect->x_center);
    yc = (int32_t)(LCD_BG_HEIGHT * detect->y_center);
    w = (int32_t)(LCD_BG_WIDTH * detect->width);
    h = (int32_t)(LCD_BG_HEIGHT * detect->height);

    x0 = xc - (w + 1) / 2;
    y0 = yc - (h + 1) / 2;
    x1 = xc + (w + 1) / 2;
    y1 = yc + (h + 1) / 2;

    app_clamp_point(&x0, &y0);
    app_clamp_point(&x1, &y1);

    UTIL_LCD_DrawRect(x0, y0, x1 - x0, y1 - y0, UTIL_LCD_COLOR_GREEN);
    UTIL_LCDEx_PrintfAt(x0, y0, LEFT_MODE, name);
}

static void app_display_network_output(app_display_info_t *display_info)
{
    float cpuload_one_second;
    uint8_t line_nb = 0;
    int32_t i;

    app_lcd_draw_area_update();

    UTIL_LCD_FillRect(0, 0, LCD_FG_WIDTH, LCD_FG_HEIGHT, 0x00000000);

    app_cpuload_update(&cpuload);
    app_cpuload_get_info(&cpuload, NULL, &cpuload_one_second, NULL);

    UTIL_LCDEx_PrintfAt(0, LINE(line_nb), RIGHT_MODE, "CPU load");
    line_nb += 1;
    UTIL_LCDEx_PrintfAt(0, LINE(line_nb), RIGHT_MODE, "%.1f%%", cpuload_one_second);
    line_nb += 2;
    UTIL_LCDEx_PrintfAt(0, LINE(line_nb), RIGHT_MODE, "Inference");
    line_nb += 1;
    UTIL_LCDEx_PrintfAt(0, LINE(line_nb), RIGHT_MODE, "%ums", display_info->inf_ms);
    line_nb += 2;
    UTIL_LCDEx_PrintfAt(0, LINE(line_nb), RIGHT_MODE, "FPS");
    line_nb += 1;
    UTIL_LCDEx_PrintfAt(0, LINE(line_nb), RIGHT_MODE, "%.2f", 1000.0 / display_info->nn_period_ms);
    line_nb += 2;
    UTIL_LCDEx_PrintfAt(0, LINE(line_nb), RIGHT_MODE, "Peoples");
    line_nb += 1;
    UTIL_LCDEx_PrintfAt(0, LINE(line_nb), RIGHT_MODE, "%u", display_info->nb_detect);

    line_nb += 2;

    if (display_info->enroll_state == 1)
    {
        uint32_t guide_color = UTIL_LCD_COLOR_YELLOW;

        if (g_991_enroll_quality_state == APP_GUEST_QUALITY_ACCEPTED)
        {
            guide_color = UTIL_LCD_COLOR_GREEN;
        }
        else if ((g_991_enroll_quality_state != APP_GUEST_QUALITY_HOLD_STILL)
                 && (g_991_enroll_quality_state != APP_GUEST_QUALITY_IDLE))
        {
            guide_color = UTIL_LCD_COLOR_RED;
        }

        UTIL_LCD_DrawRect(260, 55, 280, 370, guide_color);
        UTIL_LCDEx_PrintfAt(0, LINE(line_nb), RIGHT_MODE, "%s",
                           app_guest_pose_label(g_991_enroll_pose));
        line_nb += 1;
        UTIL_LCDEx_PrintfAt(0, LINE(line_nb), RIGHT_MODE, "%u/%u",
                           display_info->enroll_sample_count,
                           APP_GUEST_SAMPLE_TARGET);
        line_nb += 1;
        UTIL_LCDEx_PrintfAt(0, LINE(line_nb), RIGHT_MODE, "%s",
                           app_guest_quality_label(
                               g_991_enroll_quality_state));
    }
    else if (display_info->enroll_state == 2)
    {
        UTIL_LCDEx_PrintfAt(0, LINE(line_nb), RIGHT_MODE, "Guest ready");
    }
    else if (display_info->enroll_state < 0)
    {
        UTIL_LCDEx_PrintfAt(0, LINE(line_nb), RIGHT_MODE, "Enroll failed");
    }

    line_nb += 2;
    if (g_991_guest_export_state == 1)
    {
        UTIL_LCDEx_PrintfAt(0, LINE(line_nb), RIGHT_MODE, "Exporting");
    }
    else if (g_991_guest_export_state == 2)
    {
        UTIL_LCDEx_PrintfAt(0, LINE(line_nb), RIGHT_MODE, "Export done");
    }
    else if (g_991_guest_export_state < 0)
    {
        UTIL_LCDEx_PrintfAt(0, LINE(line_nb), RIGHT_MODE,
                           "Export %ld USB %ld/%ld",
                           (long)g_991_guest_export_state,
                           (long)g_991_usb_cdc_state,
                           (long)g_991_usb_cdc_ready_reason);
    }

    for (i = 0; i < display_info->nb_detect; i++)
    {
        app_display_detection(&display_info->detects[i], display_info->names[i]);
    }

    app_lcd_draw_area_commit();
}

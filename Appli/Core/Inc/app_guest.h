#ifndef APP_GUEST_H
#define APP_GUEST_H

#include <stdint.h>

#define APP_GUEST_EMBEDDING_SIZE 128U
#define APP_GUEST_TEMPLATE_COUNT 3U
#define APP_GUEST_SAMPLE_TARGET  16U

typedef enum
{
    APP_GUEST_POSE_FRONT = 0,
    APP_GUEST_POSE_LEFT = 1,
    APP_GUEST_POSE_RIGHT = 2
} app_guest_pose_t;

typedef enum
{
    APP_GUEST_QUALITY_IDLE = 0,
    APP_GUEST_QUALITY_NO_FACE = 1,
    APP_GUEST_QUALITY_MULTIPLE_FACES = 2,
    APP_GUEST_QUALITY_LOW_CONFIDENCE = 3,
    APP_GUEST_QUALITY_POSITION = 4,
    APP_GUEST_QUALITY_SIZE = 5,
    APP_GUEST_QUALITY_ANGLE = 6,
    APP_GUEST_QUALITY_TOO_DARK = 7,
    APP_GUEST_QUALITY_TOO_BRIGHT = 8,
    APP_GUEST_QUALITY_LOW_CONTRAST = 9,
    APP_GUEST_QUALITY_BLUR = 10,
    APP_GUEST_QUALITY_HOLD_STILL = 11,
    APP_GUEST_QUALITY_ACCEPTED = 12,
    APP_GUEST_QUALITY_READY = 13
} app_guest_quality_t;

typedef struct
{
    float confidence;
    float x_center;
    float y_center;
    float width;
    float height;
    const float *landmarks;
    const float *embedding;
    int32_t embedding_valid;
    float brightness;
    float contrast;
    float sharpness;
} app_guest_face_t;

void app_guest_init(void);
void app_guest_enrollment_start(void);
void app_guest_clear(void);
int32_t app_guest_is_enrolling(void);
void app_guest_measure_aligned_face(const uint8_t *rgb_chw,
                                    float *brightness,
                                    float *contrast,
                                    float *sharpness);
void app_guest_process_frame(uint32_t now_ms,
                             int32_t face_count,
                             const app_guest_face_t *face);
float app_guest_best_similarity(const float *embedding);
int32_t app_guest_export(void);
const char *app_guest_pose_label(int32_t pose);
const char *app_guest_quality_label(int32_t quality);

extern volatile int32_t g_991_enroll_state;
extern volatile uint32_t g_991_enroll_sample_count;
extern volatile uint32_t g_991_enroll_capture_pending;
extern volatile int32_t g_991_enroll_quality_state;
extern volatile int32_t g_991_enroll_pose;
extern volatile uint32_t g_991_enroll_front_count;
extern volatile uint32_t g_991_enroll_left_count;
extern volatile uint32_t g_991_enroll_right_count;
extern volatile float g_991_enroll_brightness;
extern volatile float g_991_enroll_contrast;
extern volatile float g_991_enroll_sharpness;
extern volatile float g_991_enroll_yaw;
extern volatile int32_t g_991_guest_valid;
extern volatile int32_t g_991_guest_export_state;
extern float g_991_enroll_embedding[APP_GUEST_EMBEDDING_SIZE];
extern float g_991_guest_embeddings[APP_GUEST_TEMPLATE_COUNT]
                                    [APP_GUEST_EMBEDDING_SIZE];

#endif

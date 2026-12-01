#include "app_guest.h"

#include "app_usb_cdc.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define APP_GUEST_FRONT_TARGET          8U
#define APP_GUEST_LEFT_TARGET           4U
#define APP_GUEST_RIGHT_TARGET          4U
#define APP_GUEST_STABLE_FRAMES         3U
#define APP_GUEST_SAMPLE_INTERVAL_MS    450U
#define APP_GUEST_OUTLIER_THRESHOLD     0.65f
#define APP_GUEST_MIN_CONFIDENCE        0.55f
#define APP_GUEST_MIN_SHARPNESS         1.50f
#define APP_GUEST_EXPORT_LINE_SIZE      3072U

static float enrollment_samples[APP_GUEST_SAMPLE_TARGET]
                               [APP_GUEST_EMBEDDING_SIZE];
static float finalized_templates[APP_GUEST_TEMPLATE_COUNT]
                                [APP_GUEST_EMBEDDING_SIZE];
static char export_line[APP_GUEST_EXPORT_LINE_SIZE];
static uint32_t accepted_count;
static uint32_t stable_count;
static uint32_t last_accept_ms;
static int32_t last_pose = -1;
static float last_x;
static float last_y;
static float last_width;
static float last_yaw;
static float side_one_sign;

volatile int32_t g_991_enroll_state;
volatile uint32_t g_991_enroll_sample_count;
volatile uint32_t g_991_enroll_capture_pending;
volatile int32_t g_991_enroll_quality_state;
volatile int32_t g_991_enroll_pose;
volatile uint32_t g_991_enroll_front_count;
volatile uint32_t g_991_enroll_left_count;
volatile uint32_t g_991_enroll_right_count;
volatile float g_991_enroll_brightness;
volatile float g_991_enroll_contrast;
volatile float g_991_enroll_sharpness;
volatile float g_991_enroll_yaw;
volatile int32_t g_991_guest_valid;
volatile int32_t g_991_guest_export_state;
float g_991_enroll_embedding[APP_GUEST_EMBEDDING_SIZE];
float g_991_guest_embeddings[APP_GUEST_TEMPLATE_COUNT]
                            [APP_GUEST_EMBEDDING_SIZE];

static int32_t app_guest_normalize(float *embedding)
{
    float norm_sq = 0.0f;

    for (uint32_t i = 0U; i < APP_GUEST_EMBEDDING_SIZE; i++)
    {
        norm_sq += embedding[i] * embedding[i];
    }

    if (!isfinite(norm_sq) || (norm_sq < 1.0e-12f))
    {
        return -1;
    }

    float inv_norm = 1.0f / sqrtf(norm_sq);
    for (uint32_t i = 0U; i < APP_GUEST_EMBEDDING_SIZE; i++)
    {
        embedding[i] *= inv_norm;
    }

    return 0;
}

static float app_guest_similarity(const float *a, const float *b)
{
    float similarity = 0.0f;

    for (uint32_t i = 0U; i < APP_GUEST_EMBEDDING_SIZE; i++)
    {
        similarity += a[i] * b[i];
    }

    return similarity;
}

static app_guest_pose_t app_guest_expected_pose(void)
{
    if (accepted_count < APP_GUEST_FRONT_TARGET)
    {
        return APP_GUEST_POSE_FRONT;
    }
    if (accepted_count < (APP_GUEST_FRONT_TARGET + APP_GUEST_LEFT_TARGET))
    {
        return APP_GUEST_POSE_LEFT;
    }
    return APP_GUEST_POSE_RIGHT;
}

static int32_t app_guest_evaluate_quality(const app_guest_face_t *face,
                                          app_guest_pose_t expected_pose,
                                          float *yaw_out)
{
    const float *landmarks = face->landmarks;
    float eye_dx;
    float eye_dy;
    float eye_distance;
    float eye_mid_x;
    float yaw;
    float roll;

    if ((face->embedding_valid == 0) || (landmarks == NULL)
        || (face->embedding == NULL))
    {
        return APP_GUEST_QUALITY_LOW_CONFIDENCE;
    }

    if (!isfinite(face->confidence)
        || (face->confidence < APP_GUEST_MIN_CONFIDENCE))
    {
        return APP_GUEST_QUALITY_LOW_CONFIDENCE;
    }

    if ((face->width < 0.22f) || (face->height < 0.28f)
        || (face->width > 0.72f) || (face->height > 0.86f)
        || ((face->x_center - face->width * 0.5f) < 0.02f)
        || ((face->x_center + face->width * 0.5f) > 0.98f)
        || ((face->y_center - face->height * 0.5f) < 0.02f)
        || ((face->y_center + face->height * 0.5f) > 0.98f))
    {
        return APP_GUEST_QUALITY_SIZE;
    }

    if ((fabsf(face->x_center - 0.5f) > 0.15f)
        || (fabsf(face->y_center - 0.5f) > 0.16f))
    {
        return APP_GUEST_QUALITY_POSITION;
    }

    eye_dx = landmarks[2] - landmarks[0];
    eye_dy = landmarks[3] - landmarks[1];
    eye_distance = sqrtf(eye_dx * eye_dx + eye_dy * eye_dy);
    if (!isfinite(eye_distance) || (eye_distance < 0.08f))
    {
        return APP_GUEST_QUALITY_ANGLE;
    }

    roll = atan2f(eye_dy, eye_dx) * 57.2957795f;
    eye_mid_x = (landmarks[0] + landmarks[2]) * 0.5f;
    yaw = (landmarks[4] - eye_mid_x) / eye_distance;
    *yaw_out = yaw;

    if (!isfinite(roll) || !isfinite(yaw) || (fabsf(roll) > 15.0f)
        || (fabsf(yaw) > 0.38f))
    {
        return APP_GUEST_QUALITY_ANGLE;
    }

    if (((expected_pose == APP_GUEST_POSE_FRONT) && (fabsf(yaw) > 0.11f))
        || ((expected_pose == APP_GUEST_POSE_LEFT)
            && ((fabsf(yaw) < 0.06f) || (fabsf(yaw) > 0.35f)
                || ((side_one_sign != 0.0f)
                    && ((yaw * side_one_sign) < 0.06f))))
        || ((expected_pose == APP_GUEST_POSE_RIGHT)
            && ((side_one_sign == 0.0f)
                || ((yaw * side_one_sign) > -0.06f)
                || (fabsf(yaw) > 0.35f))))
    {
        return APP_GUEST_QUALITY_ANGLE;
    }

    if (face->brightness < 38.0f)
    {
        return APP_GUEST_QUALITY_TOO_DARK;
    }
    if (face->brightness > 220.0f)
    {
        return APP_GUEST_QUALITY_TOO_BRIGHT;
    }
    if (face->contrast < 12.0f)
    {
        return APP_GUEST_QUALITY_LOW_CONTRAST;
    }
    if (face->sharpness < APP_GUEST_MIN_SHARPNESS)
    {
        return APP_GUEST_QUALITY_BLUR;
    }

    return APP_GUEST_QUALITY_ACCEPTED;
}

static int32_t app_guest_finalize_pose(uint32_t template_index,
                                       uint32_t first,
                                       uint32_t count,
                                       uint32_t minimum_kept)
{
    uint32_t kept = 0U;
    float *centroid = finalized_templates[template_index];

    memset(centroid, 0, APP_GUEST_EMBEDDING_SIZE * sizeof(float));
    for (uint32_t sample = first; sample < (first + count); sample++)
    {
        for (uint32_t i = 0U; i < APP_GUEST_EMBEDDING_SIZE; i++)
        {
            centroid[i] += enrollment_samples[sample][i];
        }
    }
    if (app_guest_normalize(centroid) != 0)
    {
        return -1;
    }

    float initial_centroid[APP_GUEST_EMBEDDING_SIZE];
    memcpy(initial_centroid, centroid, sizeof(initial_centroid));
    memset(centroid, 0, APP_GUEST_EMBEDDING_SIZE * sizeof(float));

    for (uint32_t sample = first; sample < (first + count); sample++)
    {
        if (app_guest_similarity(initial_centroid,
                                 enrollment_samples[sample])
            < APP_GUEST_OUTLIER_THRESHOLD)
        {
            continue;
        }

        kept++;
        for (uint32_t i = 0U; i < APP_GUEST_EMBEDDING_SIZE; i++)
        {
            centroid[i] += enrollment_samples[sample][i];
        }
    }

    if ((kept < minimum_kept) || (app_guest_normalize(centroid) != 0))
    {
        return -1;
    }

    return 0;
}

static int32_t app_guest_finalize(void)
{
    if ((app_guest_finalize_pose(0U, 0U, APP_GUEST_FRONT_TARGET, 5U) != 0)
        || (app_guest_finalize_pose(1U, APP_GUEST_FRONT_TARGET,
                                    APP_GUEST_LEFT_TARGET, 2U) != 0)
        || (app_guest_finalize_pose(2U,
                                    APP_GUEST_FRONT_TARGET
                                        + APP_GUEST_LEFT_TARGET,
                                    APP_GUEST_RIGHT_TARGET, 2U) != 0))
    {
        return -1;
    }

    memcpy(g_991_guest_embeddings, finalized_templates,
           sizeof(g_991_guest_embeddings));
    memcpy(g_991_enroll_embedding, finalized_templates[0],
           sizeof(g_991_enroll_embedding));
    __asm volatile ("" ::: "memory");
    g_991_guest_valid = 1;
    return 0;
}

void app_guest_init(void)
{
    app_guest_clear();
    g_991_guest_export_state = 0;
}

void app_guest_enrollment_start(void)
{
    memset(enrollment_samples, 0, sizeof(enrollment_samples));
    accepted_count = 0U;
    stable_count = 0U;
    last_accept_ms = 0U;
    last_pose = -1;
    side_one_sign = 0.0f;
    g_991_enroll_state = 1;
    g_991_enroll_sample_count = 0U;
    g_991_enroll_capture_pending = 1U;
    g_991_enroll_quality_state = APP_GUEST_QUALITY_HOLD_STILL;
    g_991_enroll_pose = APP_GUEST_POSE_FRONT;
    g_991_enroll_front_count = 0U;
    g_991_enroll_left_count = 0U;
    g_991_enroll_right_count = 0U;
    g_991_guest_export_state = 0;
    printf("GUEST ENROLL START: front=8 left=4 right=4\r\n");
}

void app_guest_clear(void)
{
    memset(g_991_guest_embeddings, 0, sizeof(g_991_guest_embeddings));
    memset(g_991_enroll_embedding, 0, sizeof(g_991_enroll_embedding));
    accepted_count = 0U;
    stable_count = 0U;
    last_pose = -1;
    side_one_sign = 0.0f;
    g_991_guest_valid = 0;
    g_991_enroll_state = 0;
    g_991_enroll_sample_count = 0U;
    g_991_enroll_capture_pending = 0U;
    g_991_enroll_quality_state = APP_GUEST_QUALITY_IDLE;
    g_991_enroll_pose = APP_GUEST_POSE_FRONT;
    g_991_enroll_front_count = 0U;
    g_991_enroll_left_count = 0U;
    g_991_enroll_right_count = 0U;
}

int32_t app_guest_is_enrolling(void)
{
    return g_991_enroll_state == 1;
}

static float app_guest_luma_at(const uint8_t *rgb_chw, uint32_t index,
                               uint32_t plane_size)
{
    return (77.0f * rgb_chw[index]
            + 150.0f * rgb_chw[plane_size + index]
            + 29.0f * rgb_chw[2U * plane_size + index])
           / 256.0f;
}

void app_guest_measure_aligned_face(const uint8_t *rgb_chw,
                                    float *brightness,
                                    float *contrast,
                                    float *sharpness)
{
    const uint32_t width = 112U;
    const uint32_t height = 112U;
    const uint32_t count = width * height;
    float sum = 0.0f;
    float sum_sq = 0.0f;
    float edge_sum = 0.0f;
    uint32_t edge_count = 0U;

    for (uint32_t y = 0U; y < height; y++)
    {
        for (uint32_t x = 0U; x < width; x++)
        {
            uint32_t index = y * width + x;
            float luma = app_guest_luma_at(rgb_chw, index, count);
            sum += luma;
            sum_sq += luma * luma;

            if ((x > 0U) && (y > 0U))
            {
                float left = app_guest_luma_at(rgb_chw, index - 1U, count);
                float above = app_guest_luma_at(rgb_chw, index - width, count);
                edge_sum += fabsf(luma - left) + fabsf(luma - above);
                edge_count += 2U;
            }
        }
    }

    *brightness = sum / (float)count;
    float variance = sum_sq / (float)count
                     - (*brightness * *brightness);
    *contrast = (variance > 0.0f) ? sqrtf(variance) : 0.0f;
    *sharpness = (edge_count > 0U) ? edge_sum / (float)edge_count : 0.0f;
}

void app_guest_process_frame(uint32_t now_ms,
                             int32_t face_count,
                             const app_guest_face_t *face)
{
    app_guest_pose_t expected_pose;
    float yaw = 0.0f;
    int32_t quality;

    if (!app_guest_is_enrolling())
    {
        return;
    }

    expected_pose = app_guest_expected_pose();
    g_991_enroll_pose = expected_pose;

    if ((face_count <= 0) || (face == NULL))
    {
        g_991_enroll_quality_state = APP_GUEST_QUALITY_NO_FACE;
        stable_count = 0U;
        return;
    }
    if (face_count != 1)
    {
        g_991_enroll_quality_state = APP_GUEST_QUALITY_MULTIPLE_FACES;
        stable_count = 0U;
        return;
    }

    g_991_enroll_brightness = face->brightness;
    g_991_enroll_contrast = face->contrast;
    g_991_enroll_sharpness = face->sharpness;
    quality = app_guest_evaluate_quality(face, expected_pose, &yaw);
    g_991_enroll_yaw = yaw;

    if (quality != APP_GUEST_QUALITY_ACCEPTED)
    {
        g_991_enroll_quality_state = quality;
        stable_count = 0U;
        last_pose = expected_pose;
        return;
    }

    if ((last_pose != expected_pose)
        || (fabsf(face->x_center - last_x) > 0.025f)
        || (fabsf(face->y_center - last_y) > 0.025f)
        || (fabsf(face->width - last_width) > 0.04f)
        || (fabsf(yaw - last_yaw) > 0.07f))
    {
        stable_count = 1U;
    }
    else if (stable_count < APP_GUEST_STABLE_FRAMES)
    {
        stable_count++;
    }

    last_pose = expected_pose;
    last_x = face->x_center;
    last_y = face->y_center;
    last_width = face->width;
    last_yaw = yaw;

    if ((stable_count < APP_GUEST_STABLE_FRAMES)
        || ((last_accept_ms != 0U)
            && ((now_ms - last_accept_ms) < APP_GUEST_SAMPLE_INTERVAL_MS)))
    {
        g_991_enroll_quality_state = APP_GUEST_QUALITY_HOLD_STILL;
        return;
    }

    memcpy(enrollment_samples[accepted_count], face->embedding,
           APP_GUEST_EMBEDDING_SIZE * sizeof(float));
    if ((expected_pose == APP_GUEST_POSE_LEFT) && (side_one_sign == 0.0f))
    {
        side_one_sign = (yaw < 0.0f) ? -1.0f : 1.0f;
    }
    accepted_count++;
    last_accept_ms = now_ms;
    stable_count = 0U;
    g_991_enroll_sample_count = accepted_count;
    g_991_enroll_front_count =
        (accepted_count < APP_GUEST_FRONT_TARGET)
            ? accepted_count
            : APP_GUEST_FRONT_TARGET;
    g_991_enroll_left_count =
        (accepted_count <= APP_GUEST_FRONT_TARGET)
            ? 0U
            : ((accepted_count - APP_GUEST_FRONT_TARGET)
                       < APP_GUEST_LEFT_TARGET
                   ? accepted_count - APP_GUEST_FRONT_TARGET
                   : APP_GUEST_LEFT_TARGET);
    g_991_enroll_right_count =
        (accepted_count <= (APP_GUEST_FRONT_TARGET + APP_GUEST_LEFT_TARGET))
            ? 0U
            : accepted_count - APP_GUEST_FRONT_TARGET
                  - APP_GUEST_LEFT_TARGET;
    g_991_enroll_quality_state = APP_GUEST_QUALITY_ACCEPTED;

    printf("GUEST ENROLL sample=%lu/%u pose=%s B=%.1f C=%.1f S=%.1f yaw=%.3f\r\n",
           (unsigned long)accepted_count,
           APP_GUEST_SAMPLE_TARGET,
           app_guest_pose_label(expected_pose),
           (double)face->brightness,
           (double)face->contrast,
           (double)face->sharpness,
           (double)yaw);

    if (accepted_count >= APP_GUEST_SAMPLE_TARGET)
    {
        g_991_enroll_capture_pending = 0U;
        if (app_guest_finalize() == 0)
        {
            g_991_enroll_state = 2;
            g_991_enroll_quality_state = APP_GUEST_QUALITY_READY;
            printf("GUEST ENROLL COMPLETE: 3 RAM templates ready\r\n");
        }
        else
        {
            g_991_enroll_state = -1;
            printf("GUEST ENROLL FAILED: inconsistent samples\r\n");
        }
    }
}

float app_guest_best_similarity(const float *embedding)
{
    float best = -1.0f;

    if ((g_991_guest_valid == 0) || (embedding == NULL))
    {
        return best;
    }

    for (uint32_t i = 0U; i < APP_GUEST_TEMPLATE_COUNT; i++)
    {
        float similarity = app_guest_similarity(
            g_991_guest_embeddings[i], embedding);
        if (similarity > best)
        {
            best = similarity;
        }
    }

    return best;
}

static int32_t app_guest_export_template(uint32_t index, const char *pose)
{
    int used = snprintf(export_line, sizeof(export_line),
                        "FACEID_TEMPLATE,guest,%s,%u",
                        pose, APP_GUEST_EMBEDDING_SIZE);

    if ((used < 0) || ((uint32_t)used >= sizeof(export_line)))
    {
        return -1;
    }

    for (uint32_t i = 0U; i < APP_GUEST_EMBEDDING_SIZE; i++)
    {
        int written = snprintf(export_line + used,
                               sizeof(export_line) - (uint32_t)used,
                               ",%.9g",
                               (double)g_991_guest_embeddings[index][i]);
        if ((written < 0)
            || ((uint32_t)written >= (sizeof(export_line) - (uint32_t)used)))
        {
            return -1;
        }
        used += written;
    }

    if (((uint32_t)used + 2U) >= sizeof(export_line))
    {
        return -1;
    }
    export_line[used++] = '\r';
    export_line[used++] = '\n';

    return app_usb_cdc_write(export_line, (uint32_t)used);
}

int32_t app_guest_export(void)
{
    static const char begin[] = "FACEID_PROFILE,guest,3,128\r\n";
    static const char end[] = "FACEID_PROFILE_END,guest\r\n";

    if (g_991_guest_valid == 0)
    {
        g_991_guest_export_state = -2;
        return -1;
    }
    if (!app_usb_cdc_is_ready())
    {
        g_991_guest_export_state = -3;
        return -1;
    }

    g_991_guest_export_state = 1;
    if ((app_usb_cdc_write(begin, sizeof(begin) - 1U) != 0)
        || (app_guest_export_template(0U, "front") != 0)
        || (app_guest_export_template(1U, "left") != 0)
        || (app_guest_export_template(2U, "right") != 0)
        || (app_usb_cdc_write(end, sizeof(end) - 1U) != 0))
    {
        g_991_guest_export_state = -4;
        return -1;
    }

    g_991_guest_export_state = 2;
    printf("GUEST EXPORT COMPLETE\r\n");
    return 0;
}

const char *app_guest_pose_label(int32_t pose)
{
    switch (pose)
    {
        case APP_GUEST_POSE_FRONT:
            return "FRONT";
        case APP_GUEST_POSE_LEFT:
            return "TURN LEFT";
        case APP_GUEST_POSE_RIGHT:
            return "TURN RIGHT";
        default:
            return "UNKNOWN";
    }
}

const char *app_guest_quality_label(int32_t quality)
{
    switch (quality)
    {
        case APP_GUEST_QUALITY_NO_FACE:
            return "NO FACE";
        case APP_GUEST_QUALITY_MULTIPLE_FACES:
            return "ONE FACE ONLY";
        case APP_GUEST_QUALITY_LOW_CONFIDENCE:
            return "FACE NOT CLEAR";
        case APP_GUEST_QUALITY_POSITION:
            return "MOVE TO FRAME";
        case APP_GUEST_QUALITY_SIZE:
            return "ADJUST DISTANCE";
        case APP_GUEST_QUALITY_ANGLE:
            return "FOLLOW POSE";
        case APP_GUEST_QUALITY_TOO_DARK:
            return "MORE LIGHT";
        case APP_GUEST_QUALITY_TOO_BRIGHT:
            return "LESS LIGHT";
        case APP_GUEST_QUALITY_LOW_CONTRAST:
            return "IMPROVE LIGHT";
        case APP_GUEST_QUALITY_BLUR:
            return "FACE BLURRED";
        case APP_GUEST_QUALITY_HOLD_STILL:
            return "HOLD STILL";
        case APP_GUEST_QUALITY_ACCEPTED:
            return "CAPTURED";
        case APP_GUEST_QUALITY_READY:
            return "GUEST READY";
        default:
            return "READY";
    }
}

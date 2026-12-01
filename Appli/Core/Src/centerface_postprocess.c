#include "centerface_postprocess.h"

#include <math.h>
#include <string.h>

#define FD_GRID_WIDTH       32U
#define FD_GRID_HEIGHT      32U
#define FD_INPUT_SIZE       128.0f
#define FD_STRIDE           4.0f
#define FD_CONF_THRESHOLD   0.5f
#define FD_IOU_THRESHOLD    0.3f

static centerface_face_t candidates[FD_GRID_WIDTH * FD_GRID_HEIGHT];

static float clampf(float value, float low, float high)
{
  if (value < low) return low;
  if (value > high) return high;
  return value;
}

static float face_iou(const centerface_face_t *a,
                      const centerface_face_t *b)
{
  float ax1 = a->x_center - a->width * 0.5f;
  float ay1 = a->y_center - a->height * 0.5f;
  float ax2 = a->x_center + a->width * 0.5f;
  float ay2 = a->y_center + a->height * 0.5f;
  float bx1 = b->x_center - b->width * 0.5f;
  float by1 = b->y_center - b->height * 0.5f;
  float bx2 = b->x_center + b->width * 0.5f;
  float by2 = b->y_center + b->height * 0.5f;

  float ix1 = (ax1 > bx1) ? ax1 : bx1;
  float iy1 = (ay1 > by1) ? ay1 : by1;
  float ix2 = (ax2 < bx2) ? ax2 : bx2;
  float iy2 = (ay2 < by2) ? ay2 : by2;
  float iw = (ix2 > ix1) ? ix2 - ix1 : 0.0f;
  float ih = (iy2 > iy1) ? iy2 - iy1 : 0.0f;
  float intersection = iw * ih;
  float area_a = a->width * a->height;
  float area_b = b->width * b->height;
  float union_area = area_a + area_b - intersection;

  return (union_area > 0.0f) ? intersection / union_area : 0.0f;
}

void centerface_postprocess(const float *scale,
                            const float *landmarks,
                            const float *heatmap,
                            const float *offset,
                            centerface_result_t *result)
{
  uint32_t candidate_count = 0U;
  memset(result, 0, sizeof(*result));

  for (uint32_t row = 0; row < FD_GRID_HEIGHT; row++)
  {
    for (uint32_t col = 0; col < FD_GRID_WIDTH; col++)
    {
      uint32_t cell = row * FD_GRID_WIDTH + col;
      float confidence = heatmap[cell];

      if (confidence < FD_CONF_THRESHOLD) continue;

      float box_h = expf(clampf(scale[cell * 2U], -10.0f, 10.0f))
                    * FD_STRIDE;
      float box_w = expf(clampf(scale[cell * 2U + 1U], -10.0f, 10.0f))
                    * FD_STRIDE;
      float y1 = ((float)row + offset[cell * 2U] + 0.5f)
                 * FD_STRIDE - box_h * 0.5f;
      float x1 = ((float)col + offset[cell * 2U + 1U] + 0.5f)
                 * FD_STRIDE - box_w * 0.5f;
      float x1n = clampf(x1 / FD_INPUT_SIZE, 0.0f, 1.0f);
      float y1n = clampf(y1 / FD_INPUT_SIZE, 0.0f, 1.0f);
      float x2n = clampf((x1 + box_w) / FD_INPUT_SIZE, 0.0f, 1.0f);
      float y2n = clampf((y1 + box_h) / FD_INPUT_SIZE, 0.0f, 1.0f);

      centerface_face_t *face = &candidates[candidate_count++];
      face->x_center = (x1n + x2n) * 0.5f;
      face->y_center = (y1n + y2n) * 0.5f;
      face->width = x2n - x1n;
      face->height = y2n - y1n;
      face->confidence = confidence;

      for (uint32_t k = 0; k < CENTERFACE_LANDMARK_COUNT; k++)
      {
        face->landmarks[k * 2U] =
            clampf((x1 + landmarks[cell * 10U + k * 2U + 1U]
                    * box_w) / FD_INPUT_SIZE, 0.0f, 1.0f);
        face->landmarks[k * 2U + 1U] =
            clampf((y1 + landmarks[cell * 10U + k * 2U]
                    * box_h) / FD_INPUT_SIZE, 0.0f, 1.0f);
      }
    }
  }

  for (uint32_t i = 1U; i < candidate_count; i++)
  {
    centerface_face_t key = candidates[i];
    int32_t j = (int32_t)i - 1;

    while ((j >= 0) && (candidates[j].confidence < key.confidence))
    {
      candidates[j + 1] = candidates[j];
      j--;
    }
    candidates[j + 1] = key;
  }

  for (uint32_t i = 0U;
       i < candidate_count && result->count < CENTERFACE_MAX_FACES;
       i++)
  {
    if (candidates[i].confidence < 0.0f) continue;

    result->faces[result->count++] = candidates[i];

    for (uint32_t j = i + 1U; j < candidate_count; j++)
    {
      if ((candidates[j].confidence >= 0.0f) &&
          (face_iou(&candidates[i], &candidates[j])
           > FD_IOU_THRESHOLD))
      {
        candidates[j].confidence = -1.0f;
      }
    }
  }
}
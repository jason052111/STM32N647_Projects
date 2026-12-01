#ifndef CENTERFACE_POSTPROCESS_H
#define CENTERFACE_POSTPROCESS_H

#include <stdint.h>

#define CENTERFACE_MAX_FACES       10U
#define CENTERFACE_LANDMARK_COUNT   5U

typedef struct
{
  float x_center;
  float y_center;
  float width;
  float height;
  float confidence;
  float landmarks[CENTERFACE_LANDMARK_COUNT * 2U];
} centerface_face_t;

typedef struct
{
  uint32_t count;
  centerface_face_t faces[CENTERFACE_MAX_FACES];
} centerface_result_t;

void centerface_postprocess(
    const float *scale,
    const float *landmarks,
    const float *heatmap,
    const float *offset,
    centerface_result_t *result);

#endif
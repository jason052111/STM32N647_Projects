#ifndef FACE_GALLERY_H
#define FACE_GALLERY_H

#include <stdint.h>

#define FACE_GALLERY_EMBEDDING_SIZE 128U
#define FACE_GALLERY_NAME_SIZE      32U

typedef struct
{
    char name[FACE_GALLERY_NAME_SIZE];
    float embedding[FACE_GALLERY_EMBEDDING_SIZE];
} face_gallery_entry_t;

extern const face_gallery_entry_t g_face_gallery[];
extern const uint32_t g_face_gallery_count;

#endif
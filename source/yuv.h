// DSi Open Camera - YUV422 -> RGB conversion (own integer implementation)
#ifndef YUV_H
#define YUV_H

#include "app.h"
#include "filters.h"

// Convert a 256x192 (or w x h) YUV422 camera frame to RGB565.
// Applies geometric filter (mirror/wave) via source remapping and a
// color filter per pixel. animFrame drives the wave animation.
void yuv422ToRgb565(const u16 *yuv, u16 *dst, int w, int h,
                    FilterType filter, int animFrame);

// Convert a full capture frame (640x480) to packed RGB888 for JPEG encoding.
void yuv422ToRgb888(const u16 *yuv, u8 *dst, int w, int h);

#endif // YUV_H

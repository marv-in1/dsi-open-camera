// DSi Open Camera - conversion/filtering of camera frames
#ifndef YUV_H
#define YUV_H

#include "app.h"
#include "filters.h"

// Preview frames (MCUREG_APT_SEQ_CMD_PREVIEW) are delivered as RGB565 by the
// DSi camera hardware (libnds sets CAM_CNT_FORMAT_RGB for preview mode).
// Apply geometric filters (mirror/wave) by source remapping and the selected
// color filter per pixel. src and dst must not overlap (use a scratch buffer).
void previewProcess(const u16 *src, u16 *dst, int w, int h,
                    FilterType filter, int animFrame);

// Full capture frames (MCUREG_APT_SEQ_CMD_CAPTURE) are delivered as YUV422
// (libnds sets CAM_CNT_FORMAT_YUV for capture mode). Convert to packed RGB888
// for JPEG encoding.
void yuv422ToRgb888(const u16 *yuv, u8 *dst, int w, int h);

#endif // YUV_H

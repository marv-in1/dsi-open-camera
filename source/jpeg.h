// DSi Open Camera - clean-room baseline JPEG encoder (ITU-T T.81 Annex K tables)
// 8-bit, 4:4:4 (no chroma subsampling), fixed-point integer DCT (no FPU needed).
#ifndef JPEG_H
#define JPEG_H

#include "app.h"

// Encode an RGB888 image (w*h*3 bytes) as baseline JPEG.
// quality: 1..100 (100 = best). Returns bytes written, or 0 on error.
int jpegEncodeRgb(const u8 *rgb, int w, int h, int quality,
                  u8 *out, int outMax);

#endif // JPEG_H

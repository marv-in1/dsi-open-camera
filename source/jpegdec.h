// DSi Open Camera - clean-room baseline JPEG decoder.
// Decodes exactly what our encoder produces: baseline DCT, 8-bit,
// 3 components with 1x1 sampling (4:4:4). Used for the album viewer.
#ifndef JPEGDEC_H
#define JPEGDEC_H

#include "app.h"

// Decode a baseline JPEG into RGB888 (caller provides w*h*3 buffer, with
// w/h set to the image size on return). Returns 0 on success, -1 on error.
int jpegDecodeRgb(const u8 *data, int len, u8 *rgbOut, int *w, int *h);

#endif // JPEGDEC_H

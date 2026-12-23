// DSi Open Camera - blitting helpers (nearest-neighbor scaling)
#ifndef BLIT_H
#define BLIT_H

#include "app.h"

// Draw a scaled RGB888 image into a framebuffer (256x192 RGB565).
void blitRgb888Scaled(u16 *fb, const u8 *src, int sw, int sh,
                      int dx, int dy, int dw, int dh);

// Draw a scaled RGB565 image into a framebuffer.
void blitRgb565Scaled(u16 *fb, const u16 *src, int sw, int sh,
                      int dx, int dy, int dw, int dh);

#endif // BLIT_H

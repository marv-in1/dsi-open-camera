// DSi Open Camera - blitting helpers (nearest-neighbor scaling into the fb)
#ifndef BLIT_H
#define BLIT_H

#include "app.h"

// Draw a scaled RGB888 image into the framebuffer at (dx,dy) size (dw,dh).
void blitRgb888Scaled(const u8 *src, int sw, int sh, int dx, int dy, int dw, int dh);

// Draw a scaled RGB565 image into the framebuffer.
void blitRgb565Scaled(const u16 *src, int sw, int sh, int dx, int dy, int dw, int dh);

#endif // BLIT_H

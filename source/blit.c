// DSi Open Camera - blitting helpers (integer only)
#include "blit.h"
#include "ui.h"

void blitRgb888Scaled(const u8 *src, int sw, int sh, int dx, int dy, int dw, int dh)
{
    u16 *fb = uiFramebuffer();
    for (int y = 0; y < dh; y++) {
        int sy = (y * sh) / dh;
        if (sy >= sh) sy = sh - 1;
        const u8 *srow = src + sy * sw * 3;
        int dyPix = dy + y;
        if (dyPix < 0 || dyPix >= SCREEN_H) continue;
        u16 *drow = fb + dyPix * SCREEN_W;
        for (int x = 0; x < dw; x++) {
            int sx = (x * sw) / dw;
            if (sx >= sw) sx = sw - 1;
            const u8 *p = srow + sx * 3;
            int dxPix = dx + x;
            if (dxPix < 0 || dxPix >= SCREEN_W) continue;
            drow[dxPix] = rgb565(p[0], p[1], p[2]);
        }
    }
}

void blitRgb565Scaled(const u16 *src, int sw, int sh, int dx, int dy, int dw, int dh)
{
    u16 *fb = uiFramebuffer();
    for (int y = 0; y < dh; y++) {
        int sy = (y * sh) / dh;
        if (sy >= sh) sy = sh - 1;
        const u16 *srow = src + sy * sw;
        int dyPix = dy + y;
        if (dyPix < 0 || dyPix >= SCREEN_H) continue;
        u16 *drow = fb + dyPix * SCREEN_W;
        for (int x = 0; x < dw; x++) {
            int sx = (x * sw) / dw;
            if (sx >= sw) sx = sw - 1;
            int dxPix = dx + x;
            if (dxPix < 0 || dxPix >= SCREEN_W) continue;
            drow[dxPix] = srow[sx];
        }
    }
}

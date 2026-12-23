// DSi Open Camera - camera frame processing (integer only, ARM9 has no FPU)
#include "yuv.h"

// small fixed-point sine table for the wave filter (built once)
static s8 g_sinTab[256];
static bool g_sinReady = false;

static void initSin(void)
{
    if (g_sinReady) return;
    for (int i = 0; i < 256; i++) {
        float a = (float)i * 2.0f * 3.14159265f / 256.0f;
        g_sinTab[i] = (s8)(sinf(a) * 100.0f);
    }
    g_sinReady = true;
}

void previewProcess(const u16 *src, u16 *dst, int w, int h,
                    FilterType filter, int animFrame)
{
    initSin();
    bool mirror = (filter == FILTER_MIRROR);
    bool wave   = (filter == FILTER_WAVE);
    bool colorFx = (filter != FILTER_NORMAL && !mirror && !wave);

    for (int y = 0; y < h; y++) {
        int xoff = 0;
        if (wave)
            xoff = (g_sinTab[(y * 3 + animFrame * 6) & 0xFF] * 7) / 100;
        const u16 *srow = src + y * w;
        u16 *drow = dst + y * w;
        for (int x = 0; x < w; x++) {
            int sx = x + xoff;
            if (mirror) sx = w - 1 - x;
            if (wave || mirror) sx = clampi(sx, 0, w - 1);
            u16 px = srow[sx];
            if (colorFx) px = filterPixel(px, filter);
            drow[x] = px | 0x8000; // alpha bit: mandatory for display
        }
    }
}

void yuv422ToRgb888(const u16 *yuv, u8 *dst, int w, int h)
{
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x += 2) {
            const u8 *val = (const u8 *)(yuv + y * w + x);
            int Y1 = val[0];
            int Cb = val[1] - 0x80;
            int Y2 = val[2];
            int Cr = val[3] - 0x80;

            int r1 = clampi(Y1 + Cr + (Cr >> 2) + (Cr >> 3) + (Cr >> 5), 0, 255);
            int g1 = clampi(Y1 - ((Cb >> 2) + (Cb >> 4) + (Cb >> 5)) - ((Cr >> 1) + (Cr >> 3) + (Cr >> 4) + (Cr >> 5)), 0, 255);
            int b1 = clampi(Y1 + Cb + (Cb >> 1) + (Cb >> 2) + (Cb >> 6), 0, 255);
            int r2 = clampi(Y2 + Cr + (Cr >> 2) + (Cr >> 3) + (Cr >> 5), 0, 255);
            int g2 = clampi(Y2 - ((Cb >> 2) + (Cb >> 4) + (Cb >> 5)) - ((Cr >> 1) + (Cr >> 3) + (Cr >> 4) + (Cr >> 5)), 0, 255);
            int b2 = clampi(Y2 + Cb + (Cb >> 1) + (Cb >> 2) + (Cb >> 6), 0, 255);

            u8 *d = dst + (y * w + x) * 3;
            d[0] = (u8)r1; d[1] = (u8)g1; d[2] = (u8)b1;
            d[3] = (u8)r2; d[4] = (u8)g2; d[5] = (u8)b2;
        }
    }
}

// DSi Open Camera - common definitions, theme and shared helpers
// Clean-room implementation. No Nintendo code or assets are used.
#ifndef APP_H
#define APP_H

#include <nds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>
#include <math.h>
#include <sys/stat.h>
#include <dirent.h>
#include <fat.h>

// Screen geometry (main screen, 256x192)
#define SCREEN_W 256
#define SCREEN_H 192

// UI layout
#define TOPBAR_H   26
#define BOTTOMBAR_H 40
#define PREVIEW_Y  TOPBAR_H
#define PREVIEW_H  (SCREEN_H - TOPBAR_H - BOTTOMBAR_H)

// Camera preview is natively 256x192; we letterbox it into the preview area
#define PREV_W 256
#define PREV_H 192

// Photo capture resolution (DSi camera capture mode)
#define PHOTO_W 640
#define PHOTO_H 480

// Storage
#define DCIM_DIR   "/DCIM"
#define PHOTO_DIR  "/DCIM/100DSI00"

// Dark theme (RGB565)
#define COL_BG       0x0B0D   // #161B22-ish background
#define COL_PANEL    0x1694   // panel / bars
#define COL_PANEL_HI 0x2736   // lighter panel edge
#define COL_ACCENT   0x59AF   // #59AEFF accent blue  (approx RGB565)
#define COL_ACCENT2  0x001F   // deep blue
#define COL_TEXT     0xF79E   // near-white
#define COL_MUTED    0x94B3   // muted gray-blue
#define COL_DANGER   0xA50F   // red
#define COL_OK       0x27C3   // green
#define COL_SHUTTER  0xFFFF   // white

static inline u16 rgb565(int r, int g, int b)
{
    return (u16)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

// clamp helper
static inline int clampi(int v, int lo, int hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

#endif // APP_H

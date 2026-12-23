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

// DS native 15-bit framebuffer format: xBBBBBGGGGGRRRRR (BGR555)
static inline u16 dsColor(int r, int g, int b)
{
    // 0x8000: alpha bit — required, otherwise 16bpp bitmap BG pixels are transparent
    return (u16)(0x8000 | ((b & 0xF8) << 7) | ((g & 0xFC) << 2) | (r >> 3));
}

// Dark theme (DS native BGR555)
#define COL_BG       dsColor(0x16, 0x1B, 0x22)  // #161B22 background
#define COL_PANEL    dsColor(0x1A, 0x1F, 0x27)  // panel / bars
#define COL_PANEL_HI dsColor(0x27, 0x31, 0x3E)  // lighter panel edge
#define COL_ACCENT   dsColor(0x59, 0xAE, 0xFF)  // accent blue
#define COL_ACCENT2  dsColor(0x00, 0x00, 0x1F)  // deep blue
#define COL_TEXT     dsColor(0xE8, 0xEC, 0xF1)  // near-white
#define COL_MUTED    dsColor(0x8A, 0x94, 0xA6)  // muted gray-blue
#define COL_DANGER   dsColor(0xFF, 0x5A, 0x5A)  // red
#define COL_OK       dsColor(0x27, 0xC3, 0x6B)  // green
#define COL_SHUTTER  dsColor(0xFF, 0xFF, 0xFF) // white

// clamp helper
static inline int clampi(int v, int lo, int hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

#endif // APP_H

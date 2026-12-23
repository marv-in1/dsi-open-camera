// DSi Open Camera - album implementation (own JPEG decode for thumbnails/view)
#include "album.h"
#include "storage.h"
#include "ui.h"
#include "blit.h"
#include "jpegdec.h"

#define MAX_PHOTOS 256
#define GRID_COLS 4
#define GRID_ROWS 3
#define PER_PAGE (GRID_COLS * GRID_ROWS)
#define THUMB_DW 56
#define THUMB_DH 42

typedef enum { A_GRID, A_VIEW, A_CONFIRM } AlbumState;

static char g_names[MAX_PHOTOS][64];
static int g_count = 0;
static int g_page = 0;
static AlbumState g_state = A_GRID;
static int g_sel = 0; // selected photo index

// cached thumbnails for the current page (RGB565)
static u16 g_thumbs[PER_PAGE][THUMB_DW * THUMB_DH];
static bool g_thumbLoaded[PER_PAGE];

// full-view image buffer
static u8 *g_full = NULL; // 640*480*3
static int g_fullW = 0, g_fullH = 0;
static bool g_fullLoaded = false;

// ---- helpers ----

static void loadPageThumbs(void)
{
    for (int i = 0; i < PER_PAGE; i++) {
        g_thumbLoaded[i] = false;
        int idx = g_page * PER_PAGE + i;
        if (idx >= g_count) continue;

        char path[128];
        // try cached thumbnail first
        storageThumbPath(path, sizeof(path), g_names[idx]);
        FILE *f = fopen(path, "rb");
        u8 *jpg = NULL;
        int jpgLen = 0;
        if (f) {
            fseek(f, 0, SEEK_END); jpgLen = (int)ftell(f); fseek(f, 0, SEEK_SET);
            jpg = (u8 *)malloc(jpgLen);
            if (jpg) { if (fread(jpg, 1, jpgLen, f) != (size_t)jpgLen) { free(jpg); jpg = NULL; } }
            fclose(f);
        }
        if (!jpg) {
            // fallback: decode the full photo
            snprintf(path, sizeof(path), PHOTO_DIR "/%s", g_names[idx]);
            f = fopen(path, "rb");
            if (!f) continue;
            fseek(f, 0, SEEK_END); jpgLen = (int)ftell(f); fseek(f, 0, SEEK_SET);
            jpg = (u8 *)malloc(jpgLen);
            if (jpg) { if (fread(jpg, 1, jpgLen, f) != (size_t)jpgLen) { free(jpg); jpg = NULL; } }
            fclose(f);
        }
        if (!jpg) continue;

        u8 *rgb = (u8 *)malloc(PHOTO_W * PHOTO_H * 3); // room for full-size decode
        int w = 0, h = 0;
        if (jpegDecodeRgb(jpg, jpgLen, rgb, &w, &h) == 0) {
            // downscale into RGB565 thumb
            for (int y = 0; y < THUMB_DH; y++) {
                int sy = (y * h) / THUMB_DH;
                for (int x = 0; x < THUMB_DW; x++) {
                    int sx = (x * w) / THUMB_DW;
                    const u8 *p = rgb + (sy * w + sx) * 3;
                    g_thumbs[i][y * THUMB_DW + x] = dsColor(p[0], p[1], p[2]);
                }
            }
            g_thumbLoaded[i] = true;
        }
        free(rgb);
        free(jpg);
    }
}

static void loadFull(int idx)
{
    char path[128];
    snprintf(path, sizeof(path), PHOTO_DIR "/%s", g_names[idx]);
    FILE *f = fopen(path, "rb");
    if (!f) return;
    fseek(f, 0, SEEK_END);
    int len = (int)ftell(f);
    fseek(f, 0, SEEK_SET);
    u8 *jpg = (u8 *)malloc(len);
    if (!jpg) { fclose(f); return; }
    if (fread(jpg, 1, len, f) != (size_t)len) { free(jpg); fclose(f); return; }
    fclose(f);
    if (!g_full) g_full = (u8 *)malloc(PHOTO_W * PHOTO_H * 3);
    if (!g_full) { free(jpg); return; }
    if (jpegDecodeRgb(jpg, len, g_full, &g_fullW, &g_fullH) == 0) g_fullLoaded = true;
    free(jpg);
}

static void deleteSelected(void)
{
    char path[128];
    snprintf(path, sizeof(path), PHOTO_DIR "/%s", g_names[g_sel]);
    remove(path);
    storageThumbPath(path, sizeof(path), g_names[g_sel]);
    remove(path);
    // shift list
    for (int i = g_sel; i < g_count - 1; i++)
        memcpy(g_names[i], g_names[i + 1], 64);
    g_count--;
    if (g_sel >= g_count) g_sel = g_count - 1;
    if (g_sel < 0) g_sel = 0;
    g_fullLoaded = false;
}

// ---- public ----

void albumEnter(void)
{
    g_count = storageListPhotos(g_names, MAX_PHOTOS);
    g_page = 0;
    g_sel = 0;
    g_state = A_GRID;
    g_fullLoaded = false;
    loadPageThumbs();
}

void albumLeave(void)
{
    if (g_full) { free(g_full); g_full = NULL; }
}

void albumDraw(void)
{
    uiFillRect(0, TOPBAR_H, SCREEN_W, SCREEN_H - TOPBAR_H, COL_BG);

    if (g_count == 0) {
        uiFillTop(0, 0, SCREEN_W, SCREEN_H, COL_BG);
        uiTextCentered(SCREEN_W / 2, 90, "Keine Fotos vorhanden", COL_MUTED, 1);
        uiTextCentered(SCREEN_W / 2, 104, "Im FOTO-Modus aufnehmen", COL_MUTED, 1);
        return;
    }

    if (g_state == A_GRID) {
        // top screen: hint
        uiFillTop(0, 0, SCREEN_W, SCREEN_H, COL_BG);
        uiTextCentered(SCREEN_W / 2, 92, "Foto antippen,", COL_MUTED, 1);
        uiTextCentered(SCREEN_W / 2, 104, "um es oben anzuzeigen", COL_MUTED, 1);
        // grid area
        int areaY = TOPBAR_H + 6;
        int areaH = SCREEN_H - TOPBAR_H - 26;
        int cw = SCREEN_W / GRID_COLS;
        int ch = areaH / GRID_ROWS;
        for (int i = 0; i < PER_PAGE; i++) {
            int idx = g_page * PER_PAGE + i;
            if (idx >= g_count) break;
            int cx = (i % GRID_COLS) * cw;
            int cy = areaY + (i / GRID_COLS) * ch;
            int tx = cx + (cw - THUMB_DW) / 2;
            int ty = cy + (ch - THUMB_DH) / 2 - 4;
            if (g_thumbLoaded[i])
                blitRgb565Scaled(uiFramebuffer(), g_thumbs[i], THUMB_DW, THUMB_DH, tx, ty, THUMB_DW, THUMB_DH);
            else
                uiRoundRect(tx, ty, THUMB_DW, THUMB_DH, 4, COL_PANEL_HI, true);
            uiDrawRect(tx, ty, THUMB_DW, THUMB_DH, COL_PANEL_HI);
            uiTextCentered(cx + cw / 2, ty + THUMB_DH + 2, g_names[idx], COL_MUTED, 1);
        }
        // page bar
        int py = SCREEN_H - 20;
        uiFillRect(0, py, SCREEN_W, 20, COL_PANEL);
        char info[48];
        snprintf(info, sizeof(info), "%d/%d  Seite %d/%d", g_sel + 1, g_count,
                 g_page + 1, (g_count + PER_PAGE - 1) / PER_PAGE);
        uiTextCentered(SCREEN_W / 2, py + 6, info, COL_TEXT, 1);
        if (g_page > 0) uiText(6, py + 6, "<", COL_ACCENT, 1);
        if ((g_page + 1) * PER_PAGE < g_count) uiText(SCREEN_W - 14, py + 6, ">", COL_ACCENT, 1);
    } else if (g_state == A_VIEW) {
        if (g_fullLoaded && g_full) {
            // big photo on the top screen, fit 4:3 into 256x192
            int dw = SCREEN_W, dh = dw * 3 / 4;
            if (dh > SCREEN_H) { dh = SCREEN_H; dw = dh * 4 / 3; }
            int dx = (SCREEN_W - dw) / 2, dy = (SCREEN_H - dh) / 2;
            uiFillTop(0, 0, SCREEN_W, SCREEN_H, COL_BG);
            blitRgb888Scaled(uiTopFramebuffer(), g_full, g_fullW, g_fullH, dx, dy, dw, dh);
            // small preview on the UI screen as well
            blitRgb888Scaled(uiFramebuffer(), g_full, g_fullW, g_fullH,
                             8, TOPBAR_H + 4, 96, 72);
        } else {
            uiTextCentered(SCREEN_W / 2, 90, "Laden...", COL_MUTED, 1);
        }
        // bottom hint bar
        int py = SCREEN_H - 20;
        uiFillRect(0, py, SCREEN_W, 20, COL_PANEL);
        uiTextCentered(SCREEN_W / 2, py + 6, g_names[g_sel], COL_TEXT, 1);
        uiText(6, py + 6, "< Zurueck", COL_ACCENT, 1);
        uiText(SCREEN_W - 52, py + 6, "Loeschen", COL_DANGER, 1);
    } else if (g_state == A_CONFIRM) {
        // dim + dialog
        uiFillRect(0, TOPBAR_H, SCREEN_W, SCREEN_H - TOPBAR_H, COL_BG);
        int dw = 180, dh = 64;
        int dx = (SCREEN_W - dw) / 2, dy = 64;
        uiRoundRect(dx, dy, dw, dh, 10, COL_PANEL, true);
        uiDrawRect(dx, dy, dw, dh, COL_PANEL_HI);
        uiTextCentered(SCREEN_W / 2, dy + 12, "Foto loeschen?", COL_TEXT, 1);
        // JA / NEIN buttons
        uiRoundRect(dx + 16, dy + 36, 64, 20, 6, COL_DANGER, true);
        uiTextCentered(dx + 48, dy + 42, "JA", COL_TEXT, 1);
        uiRoundRect(dx + dw - 80, dy + 36, 64, 20, 6, COL_PANEL_HI, true);
        uiTextCentered(dx + dw - 48, dy + 42, "NEIN", COL_TEXT, 1);
    }
}

void albumTouch(touchPosition *t)
{
    if (g_count == 0) return;

    if (g_state == A_GRID) {
        int areaY = TOPBAR_H + 6;
        int areaH = SCREEN_H - TOPBAR_H - 26;
        int cw = SCREEN_W / GRID_COLS;
        int ch = areaH / GRID_ROWS;
        for (int i = 0; i < PER_PAGE; i++) {
            int idx = g_page * PER_PAGE + i;
            if (idx >= g_count) break;
            int cx = (i % GRID_COLS) * cw;
            int cy = areaY + (i / GRID_COLS) * ch;
            if (uiHit(cx, cy, cw, ch, t)) {
                g_sel = idx;
                g_state = A_VIEW;
                g_fullLoaded = false;
                loadFull(g_sel);
                return;
            }
        }
        int py = SCREEN_H - 20;
        if (t->py >= py) {
            if (g_page > 0 && t->px < 40) {
                g_page--;
                loadPageThumbs();
            } else if ((g_page + 1) * PER_PAGE < g_count && t->px > SCREEN_W - 40) {
                g_page++;
                loadPageThumbs();
            }
        }
    } else if (g_state == A_VIEW) {
        int py = SCREEN_H - 20;
        if (t->py >= py) {
            if (t->px < 90) {
                g_state = A_GRID;
                g_fullLoaded = false;
                loadPageThumbs();
            } else if (t->px > SCREEN_W - 90) {
                g_state = A_CONFIRM;
            }
        }
    } else if (g_state == A_CONFIRM) {
        int dw = 180;
        int dx = (SCREEN_W - dw) / 2, dy = 64;
        if (uiHit(dx + 16, dy + 36, 64, 20, t)) {
            deleteSelected();
            g_state = A_GRID;
            loadPageThumbs();
        } else if (uiHit(dx + dw - 80, dy + 36, 64, 20, t)) {
            g_state = A_VIEW;
        }
    }
}

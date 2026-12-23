// DSi Open Camera - main application
// Clean-room open-source reimplementation of a DSi camera app.
// Target: Nintendo DSi only (DSi mode, both cameras, SD card).
#include "app.h"
#include "ui.h"
#include "cam.h"
#include "yuv.h"
#include "filters.h"
#include "jpeg.h"
#include "storage.h"
#include "video.h"
#include "album.h"

// ---------- static buffers ----------
static u16 g_prevA[PREV_W * PREV_H];
static u16 g_prevB[PREV_W * PREV_H];
static u16 g_photoYuv[PHOTO_W * PHOTO_H];
// big transient buffers live on the heap so static .bss stays < 2 MB
static u8 *g_photoRgb = NULL;   // PHOTO_W*PHOTO_H*3
static u8 *g_jpgBuf = NULL;     // 256 KiB
static u8  g_thumbRgb[THUMB_W * THUMB_H * 3];

static AppMode g_mode = MODE_CAMERA;
static FilterType g_filter = FILTER_NORMAL;
static bool g_recording = false;
static int g_anim = 0;

// ---------- helpers ----------

static void setCpuClockFast(void)
{
    // In DSi mode, SCFG_CLK bit 0 switches the ARM9 to 133 MHz.
    // (Raw register access; libnds exposes no portable wrapper for this.)
    if (isDSiMode()) {
        (*(vu16 *)0x4004010) |= 0x0001;
    }
}

// Process the 256x192 RGB565 preview frame with the current filter, show it
// full-size on the top screen and resampled into the content area of the
// bottom (touch UI) screen.
static void drawPreview(const u16 *frame)
{
    static u16 scratch[PREV_W * PREV_H];
    previewProcess(frame, scratch, PREV_W, PREV_H, g_filter, g_anim);

    u16 *fbTop = uiTopFramebuffer();
    for (int y = 0; y < PREV_H; y++) {
        const u16 *srow = scratch + y * PREV_W;
        u16 *drow = fbTop + y * SCREEN_W;
        for (int x = 0; x < PREV_W; x++) drow[x] = srow[x];
    }

    u16 *fb = uiFramebuffer();
    int dstY = TOPBAR_H;
    int dstH = SCREEN_H - TOPBAR_H;
    for (int y = 0; y < dstH; y++) {
        int sy = (y * PREV_H) / dstH;
        const u16 *srow = scratch + sy * PREV_W;
        u16 *drow = fb + (dstY + y) * SCREEN_W;
        for (int x = 0; x < PREV_W; x++) drow[x] = srow[x];
    }
}

static void savePhoto(void)
{
    if (!storageOk()) {
        uiToast("SD-Karte nicht bereit!");
        return;
    }
    if (!g_photoRgb) g_photoRgb = (u8 *)malloc(PHOTO_W * PHOTO_H * 3);
    if (!g_jpgBuf) g_jpgBuf = (u8 *)malloc(256 * 1024);
    if (!g_photoRgb || !g_jpgBuf) {
        uiToast("Speicherfehler!");
        return;
    }
    uiFlash();
    camCapture(g_photoYuv);
    yuv422ToRgb888(g_photoYuv, g_photoRgb, PHOTO_W, PHOTO_H);

    int num = storageNextNumber("IMG_");
    char path[128];
    storagePhotoPath(path, sizeof(path), num);

    int n = jpegEncodeRgb(g_photoRgb, PHOTO_W, PHOTO_H, 85, g_jpgBuf, 256 * 1024);
    if (n <= 0) {
        uiToast("JPEG-Fehler!");
        return;
    }
    FILE *f = fopen(path, "wb");
    if (!f) {
        uiToast("Speichern fehlgeschlagen!");
        return;
    }
    fwrite(g_jpgBuf, 1, n, f);
    fclose(f);

    // thumbnail (128x96) for the album grid
    for (int y = 0; y < THUMB_H; y++) {
        int sy = (y * PHOTO_H) / THUMB_H;
        for (int x = 0; x < THUMB_W; x++) {
            int sx = (x * PHOTO_W) / THUMB_W;
            const u8 *p = g_photoRgb + (sy * PHOTO_W + sx) * 3;
            u8 *d = g_thumbRgb + (y * THUMB_W + x) * 3;
            d[0] = p[0]; d[1] = p[1]; d[2] = p[2];
        }
    }
    char tname[64];
    snprintf(tname, sizeof(tname), "IMG_%04d.JPG", num);
    char tpath[128];
    storageThumbPath(tpath, sizeof(tpath), tname);
    int tn = jpegEncodeRgb(g_thumbRgb, THUMB_W, THUMB_H, 60, g_jpgBuf, 256 * 1024);
    if (tn > 0) {
        FILE *tf = fopen(tpath, "wb");
        if (tf) { fwrite(g_jpgBuf, 1, tn, tf); fclose(tf); }
    }
    uiToast("Foto gespeichert");
}

static void toggleRecording(void)
{
    if (!g_recording) {
        if (!storageOk()) { uiToast("SD-Karte nicht bereit!"); return; }
        int num = storageNextNumber("MVI_");
        char path[128];
        storageVideoPath(path, sizeof(path), num);
        if (videoStart(path)) {
            g_recording = true;
            uiToast("Aufnahme gestartet");
        } else {
            uiToast("Video-Start fehlgeschlagen!");
        }
    } else {
        int frames = videoStop();
        g_recording = false;
        char msg[48];
        snprintf(msg, sizeof(msg), "Video: %d Frames", frames);
        uiToast(msg);
    }
}

// ---------- input ----------

static void handleCameraTouch(touchPosition *t)
{
    // top bar tabs
    int tabW = 62, gap = 6;
    int total = MODE_COUNT * tabW + (MODE_COUNT - 1) * gap;
    int x = (SCREEN_W - total) / 2;
    if (x < 96) x = 96;
    for (int i = 0; i < MODE_COUNT; i++) {
        if (uiHit(x, 4, tabW, TOPBAR_H - 8, t)) {
            if (i == MODE_VIDEO && g_recording) return; // no switching mid-recording
            if (g_mode == MODE_VIDEO && g_recording) return;
            g_mode = (AppMode)i;
            if (g_mode == MODE_ALBUM) albumEnter();
            return;
        }
        x += tabW + gap;
    }

    int y0 = SCREEN_H - BOTTOMBAR_H;
    // camera switch (left)
    if (uiHit(14, y0 + 8, 24, 24, t)) {
        camSwitch();
        uiToast(camIsInner() ? "Innenkamera" : "Aussenkamera");
        return;
    }
    // shutter (center)
    int cx = SCREEN_W / 2, cy = y0 + BOTTOMBAR_H / 2;
    int dx = t->px - cx, dy = t->py - cy;
    if (dx * dx + dy * dy <= 16 * 16) {
        if (g_mode == MODE_VIDEO) toggleRecording();
        else savePhoto();
        return;
    }
    // filter (right)
    if (uiHit(SCREEN_W - 38, y0 + 8, 24, 24, t)) {
        g_filter = (FilterType)((g_filter + 1) % FILTER_COUNT);
        uiToast(filterName(g_filter));
        return;
    }
}

static void handleKeys(u16 pressed)
{
    if (pressed & KEY_A) {
        if (g_mode == MODE_VIDEO) toggleRecording();
        else if (g_mode == MODE_CAMERA) savePhoto();
    }
    if (pressed & KEY_X) {
        camSwitch();
        uiToast(camIsInner() ? "Innenkamera" : "Aussenkamera");
    }
    if (pressed & KEY_Y) {
        g_filter = (FilterType)((g_filter + 1) % FILTER_COUNT);
        uiToast(filterName(g_filter));
    }
    if (pressed & KEY_B) {
        if (g_mode == MODE_ALBUM) g_mode = MODE_CAMERA;
    }
    if (pressed & KEY_START) {
        g_mode = (g_mode == MODE_ALBUM) ? MODE_CAMERA : MODE_ALBUM;
        if (g_mode == MODE_ALBUM) albumEnter();
    }
    if (pressed & KEY_L) {
        g_mode = MODE_CAMERA;
    }
    if (pressed & KEY_R) {
        if (!g_recording) g_mode = MODE_VIDEO;
    }
}

// ---------- main ----------

int main(void)
{
    uiInit();
    setCpuClockFast();

    if (!isDSiMode()) {
        uiFillRect(0, 0, SCREEN_W, SCREEN_H, COL_BG);
        uiFillTop(0, 0, SCREEN_W, SCREEN_H, COL_BG);
        uiTextCentered(SCREEN_W / 2, 80, "Nur Nintendo DSi!", COL_DANGER, 1);
        uiTextCentered(SCREEN_W / 2, 96, "DSi-Modus erforderlich", COL_MUTED, 1);
        while (true) { swiWaitForVBlank(); }
    }

    bool sd = storageInit();
    if (!camInit()) {
        uiFillRect(0, 0, SCREEN_W, SCREEN_H, COL_BG);
        uiFillTop(0, 0, SCREEN_W, SCREEN_H, COL_BG);
        uiTextCentered(SCREEN_W / 2, 80, "Kamera nicht verfuegbar!", COL_DANGER, 1);
        uiTextCentered(SCREEN_W / 2, 96, "DSi-Modus erforderlich", COL_MUTED, 1);
        while (true) { swiWaitForVBlank(); }
    }
    camPreviewStart(g_prevA, g_prevB);

    uiToast(sd ? "Bereit" : "SD-Karte nicht gefunden");

    touchPosition touch;

    while (true) {
        scanKeys();
        touchRead(&touch);
        u16 pressed = keysDown();
        bool touched = (pressed & KEY_TOUCH) != 0;

        uiBeginFrame();
        g_anim++;

        if (g_mode == MODE_ALBUM) {
            handleKeys(pressed);
            if (touched) albumTouch(&touch);
            albumDraw();
            uiTopBar(g_mode);
        } else {
            // camera / video: live preview
            int done = -1;
            if (camPreviewIdle(&done)) {
                const u16 *frame = (done == 0) ? g_prevA : g_prevB;
                drawPreview(frame);
                if (g_recording) videoFrame(frame);
            }
            handleKeys(pressed);
            if (touched) handleCameraTouch(&touch);

            uiTopBar(g_mode);
            uiBottomBar(g_recording);
            if (g_recording) {
                // REC indicator
                uiCircle(SCREEN_W / 2 + 40, 12, 4, COL_DANGER, true);
                char rec[24];
                int secs = videoFrameCount() / VIDEO_FPS;
                snprintf(rec, sizeof(rec), "REC %02d:%02d", secs / 60, secs % 60);
                uiText(SCREEN_W / 2 + 50, 8, rec, COL_DANGER, 1);
            }
            if (g_mode == MODE_VIDEO && !g_recording) {
                uiTextCentered(SCREEN_W / 2, SCREEN_H - BOTTOMBAR_H - 12,
                               "Tippen zum Starten", COL_MUTED, 1);
            }
        }

        uiDrawToast();
        uiEndFrame();
    }

    return 0;
}

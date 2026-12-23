// DSi Open Camera - video recording implementation
#include "video.h"
#include "avi.h"
#include "yuv.h"
#include "jpeg.h"

#define MIC_BUF_BYTES (16 * 1024) // double buffer: 2 x 8 KiB

static AviWriter *g_avi = NULL;
static u8 *g_rgb = NULL;      // 256*192*3
static u8 *g_jpg = NULL;      // jpeg output buffer
static u8 *g_micBuf = NULL;   // mic double buffer
static volatile int g_micHead = 0, g_micTail = 0; // ring of completed halves
static volatile u32 g_micHalf[8]; // completedBuffer pointer per slot
static volatile u32 g_micLen[8];  // byte length per slot
static int g_vblankCount = 0;
static int g_frames = 0;
static bool g_active = false;

// microphone callback (fires when a half of the double buffer is full)
static void micCallback(void *completedBuffer, int length)
{
    int next = (g_micHead + 1) & 7;
    if (next == g_micTail) return; // ring full, drop
    g_micHalf[g_micHead] = (u32)(uintptr_t)completedBuffer;
    g_micLen[g_micHead] = (u32)length;
    g_micHead = next;
}

// pop one completed mic half; returns false if none pending
static bool micPop(u8 **buf, u32 *len)
{
    if (g_micTail == g_micHead) return false;
    *buf = (u8 *)(uintptr_t)g_micHalf[g_micTail];
    *len = g_micLen[g_micTail];
    g_micTail = (g_micTail + 1) & 7;
    return true;
}

bool videoStart(const char *path)
{
    if (g_active) return false;
    g_rgb = (u8 *)malloc(PREV_W * PREV_H * 3);
    g_jpg = (u8 *)malloc(96 * 1024);
    g_micBuf = (u8 *)malloc(MIC_BUF_BYTES);
    if (!g_rgb || !g_jpg || !g_micBuf) return false;

    g_avi = aviOpen(path, PREV_W, PREV_H, VIDEO_FPS, AUDIO_RATE);
    if (!g_avi) return false;

    g_micHead = g_micTail = 0;
    if (!soundMicRecord(g_micBuf, MIC_BUF_BYTES, MicFormat_12Bit, AUDIO_RATE, micCallback)) {
        aviAbort(g_avi);
        g_avi = NULL;
        return false;
    }
    g_vblankCount = 0;
    g_frames = 0;
    g_active = true;
    return true;
}

bool videoActive(void) { return g_active; }

void videoFrame(const u16 *yuv)
{
    if (!g_active) return;
    g_vblankCount++;

    // drain completed microphone halves into the AVI
    u8 *half;
    u32 hlen;
    while (micPop(&half, &hlen)) {
        aviAddAudio(g_avi, half, (int)hlen);
    }

    // record a video frame every (60 / VIDEO_FPS) vblanks
    int every = 60 / VIDEO_FPS; // 4 -> 15 fps
    if (g_vblankCount % every != 0) return;

    yuv422ToRgb888(yuv, g_rgb, PREV_W, PREV_H);
    int n = jpegEncodeRgb(g_rgb, PREV_W, PREV_H, 70, g_jpg, 96 * 1024);
    if (n > 0) {
        aviAddVideo(g_avi, g_jpg, n);
        g_frames++;
    }
}

int videoFrameCount(void) { return g_frames; }

int videoStop(void)
{
    if (!g_active) return 0;
    g_active = false;
    soundMicOff();
    // flush remaining audio
    u8 *half;
    u32 hlen;
    while (micPop(&half, &hlen)) {
        aviAddAudio(g_avi, half, (int)hlen);
    }
    aviClose(g_avi);
    g_avi = NULL;
    free(g_rgb); g_rgb = NULL;
    free(g_jpg); g_jpg = NULL;
    free(g_micBuf); g_micBuf = NULL;
    int f = g_frames;
    g_frames = 0;
    return f;
}

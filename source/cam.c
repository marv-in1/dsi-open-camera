// DSi Open Camera - camera wrapper implementation
#include "cam.h"

static u8 g_active = CAMERA_OUTER;
static u16 *g_bufs[2] = {NULL, NULL};
static int g_fillIdx = 0;    // buffer currently being filled by DMA
static int g_doneIdx = -1;   // last completed buffer, -1 = none
static bool g_running = false;

bool camInit(void)
{
    if (!isDSiMode()) return false;
    if (!cameraInit()) return false;
    g_active = CAMERA_OUTER;
    if (!cameraSelect(g_active)) return false;
    return true;
}

void camDeinit(void)
{
    cameraStopTransfer();
    cameraDeinit();
}

void camSwitch(void)
{
    camPreviewStop();
    g_active = (g_active == CAMERA_INNER) ? CAMERA_OUTER : CAMERA_INNER;
    cameraSelect(g_active);
    g_doneIdx = -1;
    if (g_running) camPreviewStart(g_bufs[0], g_bufs[1]);
}

bool camIsInner(void) { return g_active == CAMERA_INNER; }

void camPreviewStart(u16 *bufA, u16 *bufB)
{
    g_bufs[0] = bufA;
    g_bufs[1] = bufB;
    g_fillIdx = 0;
    g_doneIdx = -1;
    g_running = true;
    cameraStartTransfer(g_bufs[0], MCUREG_APT_SEQ_CMD_PREVIEW, CAM_NDMA_CHANNEL);
}

// Check if the current transfer finished; if so, mark buffer done and
// immediately re-queue it (after the caller consumed it via camPreviewIdle).
static void camPoll(void)
{
    if (!g_running) return;
    if (!ndmaBusy(CAM_NDMA_CHANNEL) || !cameraTransferActive()) {
        // transfer just finished -> hand buffer to the UI, re-queue the other
        g_doneIdx = g_fillIdx;
        g_fillIdx ^= 1;
        cameraStartTransfer(g_bufs[g_fillIdx], MCUREG_APT_SEQ_CMD_PREVIEW, CAM_NDMA_CHANNEL);
    }
}

bool camPreviewIdle(int *completedIdx)
{
    camPoll();
    if (g_doneIdx >= 0) {
        *completedIdx = g_doneIdx;
        g_doneIdx = -1;
        return true;
    }
    return false;
}

int camPreviewPending(void) { return g_fillIdx; }

void camPreviewStop(void)
{
    g_running = false;
    while (ndmaBusy(CAM_NDMA_CHANNEL)) swiWaitForVBlank();
    cameraStopTransfer();
}

bool camCapture(u16 *buf)
{
    camPreviewStop();
    cameraStartTransfer(buf, MCUREG_APT_SEQ_CMD_CAPTURE, CAM_NDMA_CHANNEL);
    while (ndmaBusy(CAM_NDMA_CHANNEL)) swiWaitForVBlank();
    cameraStopTransfer();
    // restart preview
    if (g_bufs[0]) {
        g_running = true;
        g_doneIdx = -1;
        cameraStartTransfer(g_bufs[0], MCUREG_APT_SEQ_CMD_PREVIEW, CAM_NDMA_CHANNEL);
    }
    return true;
}

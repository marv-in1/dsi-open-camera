// DSi Open Camera - camera wrapper around the BlocksDS/libnds DSi camera API
#ifndef CAM_H
#define CAM_H

#include "app.h"

#define CAM_NDMA_CHANNEL 1

// Init cameras. Must be called in DSi mode. Returns false on failure.
bool camInit(void);
void camDeinit(void);

// Switch between inner and outer camera.
void camSwitch(void);
bool camIsInner(void);

// Start a continuous 256x192 preview transfer into one of the two buffers.
// Call camPreviewIdle() each frame; when it returns true, buffer *idx holds
// a fresh frame and the other buffer can be re-queued.
void camPreviewStart(u16 *bufA, u16 *bufB);
bool camPreviewIdle(int *completedIdx);   // true if a frame completed
int  camPreviewPending(void);             // which buffer the DMA is filling

// Stop preview transfers (needed before a full capture).
void camPreviewStop(void);

// Capture one 640x480 YUV422 frame into buf (640*480 u16). Blocks until done.
bool camCapture(u16 *buf);

#endif // CAM_H

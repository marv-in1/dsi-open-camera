// DSi Open Camera - video recording (MJPEG AVI + PCM microphone audio).
// Technical reference for mic/frame pacing: SNAP(lib) by Snap Camera
// (https://snap-camera.neocities.org/dev/snaplib.md) - 24/14 fps with sound.
// H.264 is not feasible on DSi (no hardware encoder, CPU too weak), so we
// record MJPEG in an AVI container; convert to H.264 on a PC with ffmpeg.
#ifndef VIDEO_H
#define VIDEO_H

#include "app.h"

#define VIDEO_FPS 14
#define AUDIO_RATE 16000

// Start a recording to path (MVI_xxxx.AVI). Returns false on error.
bool videoStart(const char *path);

bool videoActive(void);

// Call once per vblank with the latest 256x192 YUV preview frame.
// Internally paces itself to VIDEO_FPS and interleaves audio chunks.
void videoFrame(const u16 *yuv);

// Stop and finalize the file. Returns frames recorded.
int videoStop(void);

// Frames recorded so far in the current session (for the REC display).
int videoFrameCount(void);

#endif // VIDEO_H

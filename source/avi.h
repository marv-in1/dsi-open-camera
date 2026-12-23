// DSi Open Camera - minimal MJPEG+PCM AVI (RIFF) writer.
// Video: 'MJPG' (our own JPEG frames). Audio: PCM 16-bit mono ('01wb').
// Files play directly in VLC/ffmpeg and convert to H.264 with ffmpeg on a PC.
#ifndef AVI_H
#define AVI_H

#include "app.h"

typedef struct AviWriter AviWriter;

// Open an AVI for recording. fps = video frames per second,
// sampleRate = audio samples per second (16-bit mono PCM).
AviWriter *aviOpen(const char *path, int w, int h, int fps, int sampleRate);

// Append one JPEG frame ('00dc' chunk). Returns false on write error.
bool aviAddVideo(AviWriter *a, const u8 *jpeg, int len);

// Append PCM audio bytes ('01wb' chunk, s16 mono).
bool aviAddAudio(AviWriter *a, const u8 *pcm, int bytes);

// Finalize: patch RIFF sizes, write idx1 index. Returns false on error.
bool aviClose(AviWriter *a);

// Close and delete a broken/aborted recording.
void aviAbort(AviWriter *a);

int aviFrameCount(AviWriter *a);

#endif // AVI_H

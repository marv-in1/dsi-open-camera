// DSi Open Camera - AVI writer implementation (RIFF/MJPEG/PCM)
#include "avi.h"

#define MAX_IDX 8192

struct AviWriter {
    FILE *f;
    char path[128];
    int w, h, fps, sampleRate;
    long riffSizePos, avihPos, moviSizePos, moviDataStart;
    long strhVLenPos, strhALenPos;
    u32 *idx;        // per chunk: fourcc, offset, size
    int idxCount;
    int frames;
    u32 audioBytes;
    bool ok;
};

static void putU32(FILE *f, u32 v)
{
    fputc(v & 0xFF, f); fputc((v >> 8) & 0xFF, f);
    fputc((v >> 16) & 0xFF, f); fputc((v >> 24) & 0xFF, f);
}
static void putU16(FILE *f, u16 v) { fputc(v & 0xFF, f); fputc((v >> 8) & 0xFF, f); }
static void putTag(FILE *f, const char *t) { fwrite(t, 1, 4, f); }

static void writeChunkHeader(FILE *f, const char *id, u32 size)
{
    putTag(f, id);
    putU32(f, size);
}

AviWriter *aviOpen(const char *path, int w, int h, int fps, int sampleRate)
{
    AviWriter *a = (AviWriter *)calloc(1, sizeof(AviWriter));
    if (!a) return NULL;
    a->idx = (u32 *)malloc(MAX_IDX * 3 * sizeof(u32));
    if (!a->idx) { free(a); return NULL; }
    strncpy(a->path, path, sizeof(a->path) - 1);
    a->w = w; a->h = h; a->fps = fps; a->sampleRate = sampleRate;
    a->f = fopen(path, "wb");
    if (!a->f) { free(a->idx); free(a); return NULL; }
    a->ok = true;

    FILE *f = a->f;
    // RIFF header (size patched later)
    putTag(f, "RIFF"); a->riffSizePos = ftell(f); putU32(f, 0); putTag(f, "AVI ");

    // hdrl
    putTag(f, "LIST"); putU32(f, 0); long hdrlSizePos = ftell(f) - 4; putTag(f, "hdrl");
    // avih (56 bytes)
    writeChunkHeader(f, "avih", 56);
    a->avihPos = ftell(f);
    putU32(f, 1000000 / fps);        // dwMicroSecPerFrame
    putU32(f, 0);                    // dwMaxBytesPerSec (patched)
    putU32(f, 0);                    // dwPaddingGranularity
    putU32(f, 0x10);                 // dwFlags: AVIF_HASINDEX
    putU32(f, 0);                    // dwTotalFrames (patched)
    putU32(f, 0);                    // dwInitialFrames
    putU32(f, 2);                    // dwStreams
    putU32(f, w * h * 3);            // dwSuggestedBufferSize
    putU32(f, (u32)w); putU32(f, (u32)h);
    putU32(f, 0); putU32(f, 0); putU32(f, 0); putU32(f, 0);

    // strl: video stream
    putTag(f, "LIST"); putU32(f, 0); long strlVSizePos = ftell(f) - 4; putTag(f, "strl");
    writeChunkHeader(f, "strh", 56);
    putTag(f, "vids"); putTag(f, "MJPG");
    putU32(f, 0); putU16(f, 0); putU16(f, 0); putU32(f, 0);
    putU32(f, 1);                    // dwScale
    putU32(f, (u32)fps);             // dwRate
    putU32(f, 0);                    // dwStart
    a->strhVLenPos = ftell(f); putU32(f, 0); // dwLength (patched)
    putU32(f, w * h * 3);            // dwSuggestedBufferSize
    putU32(f, 0);                    // dwQuality
    putU32(f, 0);                    // dwSampleSize
    putU16(f, 0); putU16(f, 0); putU16(f, (u16)w); putU16(f, (u16)h); // rcFrame
    // strf: BITMAPINFOHEADER
    writeChunkHeader(f, "strf", 40);
    putU32(f, 40); putU32(f, (u32)w); putU32(f, (u32)h);
    putU16(f, 1); putU16(f, 24); putTag(f, "MJPG");
    putU32(f, (u32)(w * h * 3)); putU32(f, 0); putU32(f, 0); putU32(f, 0); putU32(f, 0);
    // patch strl size
    long here = ftell(f);
    fseek(f, strlVSizePos, SEEK_SET); putU32(f, (u32)(here - strlVSizePos - 4)); fseek(f, here, SEEK_SET);

    // strl: audio stream
    putTag(f, "LIST"); putU32(f, 0); long strlASizePos = ftell(f) - 4; putTag(f, "strl");
    writeChunkHeader(f, "strh", 56);
    putTag(f, "auds"); putU32(f, 0);
    putU32(f, 0); putU16(f, 0); putU16(f, 0); putU32(f, 0);
    putU32(f, 2);                    // dwScale = bytes per sample (s16 mono)
    putU32(f, (u32)(sampleRate * 2));// dwRate = bytes per second
    putU32(f, 0);
    a->strhALenPos = ftell(f); putU32(f, 0); // dwLength in samples (patched)
    putU32(f, 4096); putU32(f, 0); putU32(f, 0);
    putU16(f, 0); putU16(f, 0); putU16(f, 0); putU16(f, 0);
    // strf: WAVEFORMATEX
    writeChunkHeader(f, "strf", 18);
    putU16(f, 1);                    // PCM
    putU16(f, 1);                    // mono
    putU32(f, (u32)sampleRate);
    putU32(f, (u32)(sampleRate * 2));
    putU16(f, 2);                    // block align
    putU16(f, 16);                   // bits
    putU16(f, 0);                    // cbSize
    here = ftell(f);
    fseek(f, strlASizePos, SEEK_SET); putU32(f, (u32)(here - strlASizePos - 4)); fseek(f, here, SEEK_SET);

    // patch hdrl size
    here = ftell(f);
    fseek(f, hdrlSizePos, SEEK_SET); putU32(f, (u32)(here - hdrlSizePos - 4)); fseek(f, here, SEEK_SET);

    // movi list
    putTag(f, "LIST"); a->moviSizePos = ftell(f); putU32(f, 0); putTag(f, "movi");
    a->moviDataStart = ftell(f);
    return a;
}

static bool aviAddChunk(AviWriter *a, const char *id, const u8 *data, u32 size, bool isVideo)
{
    if (!a->ok) return false;
    long chunkPos = ftell(a->f);
    writeChunkHeader(a->f, id, size);
    if (size) fwrite(data, 1, size, a->f);
    if (size & 1) fputc(0, a->f); // word align
    if (a->idxCount < MAX_IDX) {
        u32 tag = ((u32)(u8)id[0]) | ((u32)(u8)id[1] << 8) |
                  ((u32)(u8)id[2] << 16) | ((u32)(u8)id[3] << 24);
        a->idx[a->idxCount * 3] = tag;
        a->idx[a->idxCount * 3 + 1] = (u32)(chunkPos - a->moviDataStart + 4);
        a->idx[a->idxCount * 3 + 2] = size;
        a->idxCount++;
    }
    if (isVideo) a->frames++;
    else a->audioBytes += size;
    return true;
}

bool aviAddVideo(AviWriter *a, const u8 *jpeg, int len)
{
    return aviAddChunk(a, "00dc", jpeg, (u32)len, true);
}

bool aviAddAudio(AviWriter *a, const u8 *pcm, int bytes)
{
    if (bytes <= 0) return true;
    return aviAddChunk(a, "01wb", pcm, (u32)bytes, false);
}

int aviFrameCount(AviWriter *a) { return a->frames; }

bool aviClose(AviWriter *a)
{
    if (!a->ok) { aviAbort(a); return false; }
    FILE *f = a->f;
    long end = ftell(f);

    // patch movi list size
    fseek(f, a->moviSizePos, SEEK_SET);
    putU32(f, (u32)(end - a->moviDataStart + 4));
    fseek(f, end, SEEK_SET);

    // idx1
    writeChunkHeader(f, "idx1", (u32)(a->idxCount * 16));
    for (int i = 0; i < a->idxCount; i++) {
        putU32(f, a->idx[i * 3]);       // ckid
        putU32(f, 0x10);                // AVIIF_KEYFRAME
        putU32(f, a->idx[i * 3 + 1]);   // offset
        putU32(f, a->idx[i * 3 + 2]);   // size
    }
    end = ftell(f);

    // patch avih
    fseek(f, a->avihPos, SEEK_SET);
    putU32(f, 1000000 / a->fps);
    putU32(f, (u32)((a->w * a->h * 3 * a->fps) / 1)); // rough max bytes/sec
    putU32(f, 0);
    putU32(f, 0x10);
    putU32(f, (u32)a->frames);
    fseek(f, a->strhVLenPos, SEEK_SET); putU32(f, (u32)a->frames);
    fseek(f, a->strhALenPos, SEEK_SET); putU32(f, a->audioBytes / 2);

    // patch RIFF size
    fseek(f, a->riffSizePos, SEEK_SET);
    putU32(f, (u32)(end - 8));

    fclose(f);
    free(a->idx);
    free(a);
    return true;
}

void aviAbort(AviWriter *a)
{
    if (a->f) fclose(a->f);
    remove(a->path);
    free(a->idx);
    free(a);
}

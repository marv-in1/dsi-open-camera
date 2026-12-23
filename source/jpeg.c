// DSi Open Camera - clean-room baseline JPEG encoder.
// Uses the standard quantization/Huffman tables from ITU-T T.81 Annex K
// (public specification constants) and a fixed-point integer DCT so it
// runs fast on the DSi ARM9 (no FPU).
#include "jpeg.h"

// ---------- standard tables (ITU-T T.81 Annex K) ----------

static const u8 kZigzag[64] = {
     0,  1,  8, 16,  9,  2,  3, 10,
    17, 24, 32, 25, 18, 11,  4,  5,
    12, 19, 26, 33, 40, 48, 41, 34,
    27, 20, 13,  6,  7, 14, 21, 28,
    35, 42, 49, 56, 57, 50, 43, 36,
    29, 22, 15, 23, 30, 37, 44, 51,
    58, 59, 52, 45, 38, 31, 39, 46,
    53, 60, 61, 54, 47, 55, 62, 63
};

static const u8 kQuantLum[64] = {
    16, 11, 10, 16, 24, 40, 51, 61,
    12, 12, 14, 19, 26, 58, 60, 55,
    14, 13, 16, 24, 40, 57, 69, 56,
    14, 17, 22, 29, 51, 87, 80, 62,
    18, 22, 37, 56, 68,109,103, 77,
    24, 35, 55, 64, 81,104,113, 92,
    49, 64, 78, 87,103,121,120,101,
    72, 92, 95, 98,112,100,103, 99
};

static const u8 kQuantChrom[64] = {
    17, 18, 24, 47, 99, 99, 99, 99,
    18, 21, 26, 66, 99, 99, 99, 99,
    24, 26, 56, 99, 99, 99, 99, 99,
    47, 66, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99
};

static const u8 kDcLumBits[16] = {0,1,5,1,1,1,1,1,1,0,0,0,0,0,0,0};
static const u8 kDcLumVals[12] = {0,1,2,3,4,5,6,7,8,9,10,11};
static const u8 kDcChromBits[16] = {0,3,1,1,1,1,1,1,1,1,1,0,0,0,0,0};
static const u8 kDcChromVals[12] = {0,1,2,3,4,5,6,7,8,9,10,11};

static const u8 kAcLumBits[16] = {0,2,1,3,3,2,4,3,5,5,4,4,0,0,1,0x7D};
static const u8 kAcLumVals[162] = {
    0x01,0x02,0x03,0x00,0x04,0x11,0x05,0x12,
    0x21,0x31,0x41,0x06,0x13,0x51,0x61,0x07,
    0x22,0x71,0x14,0x32,0x81,0x91,0xA1,0x08,
    0x23,0x42,0xB1,0xC1,0x15,0x52,0xD1,0xF0,
    0x24,0x33,0x62,0x72,0x82,0x09,0x0A,0x16,
    0x17,0x18,0x19,0x1A,0x25,0x26,0x27,0x28,
    0x29,0x2A,0x34,0x35,0x36,0x37,0x38,0x39,
    0x3A,0x43,0x44,0x45,0x46,0x47,0x48,0x49,
    0x4A,0x53,0x54,0x55,0x56,0x57,0x58,0x59,
    0x5A,0x63,0x64,0x65,0x66,0x67,0x68,0x69,
    0x6A,0x73,0x74,0x75,0x76,0x77,0x78,0x79,
    0x7A,0x83,0x84,0x85,0x86,0x87,0x88,0x89,
    0x8A,0x92,0x93,0x94,0x95,0x96,0x97,0x98,
    0x99,0x9A,0xA2,0xA3,0xA4,0xA5,0xA6,0xA7,
    0xA8,0xA9,0xAA,0xB2,0xB3,0xB4,0xB5,0xB6,
    0xB7,0xB8,0xB9,0xBA,0xC2,0xC3,0xC4,0xC5,
    0xC6,0xC7,0xC8,0xC9,0xCA,0xD2,0xD3,0xD4,
    0xD5,0xD6,0xD7,0xD8,0xD9,0xDA,0xE1,0xE2,
    0xE3,0xE4,0xE5,0xE6,0xE7,0xE8,0xE9,0xEA,
    0xF1,0xF2,0xF3,0xF4,0xF5,0xF6,0xF7,0xF8,
    0xF9,0xFA
};
static const u8 kAcChromBits[16] = {0,2,1,2,4,4,3,4,7,5,4,4,0,1,2,0x77};
static const u8 kAcChromVals[162] = {
    0x00,0x01,0x02,0x03,0x11,0x04,0x05,0x21,
    0x31,0x06,0x12,0x41,0x51,0x07,0x61,0x71,
    0x13,0x22,0x32,0x81,0x08,0x14,0x42,0x91,
    0xA1,0xB1,0xC1,0x09,0x23,0x33,0x52,0xF0,
    0x15,0x62,0x72,0xD1,0x0A,0x16,0x24,0x34,
    0xE1,0x25,0xF1,0x17,0x18,0x19,0x1A,0x26,
    0x27,0x28,0x29,0x2A,0x35,0x36,0x37,0x38,
    0x39,0x3A,0x43,0x44,0x45,0x46,0x47,0x48,
    0x49,0x4A,0x53,0x54,0x55,0x56,0x57,0x58,
    0x59,0x5A,0x63,0x64,0x65,0x66,0x67,0x68,
    0x69,0x6A,0x73,0x74,0x75,0x76,0x77,0x78,
    0x79,0x7A,0x82,0x83,0x84,0x85,0x86,0x87,
    0x88,0x89,0x8A,0x92,0x93,0x94,0x95,0x96,
    0x97,0x98,0x99,0x9A,0xA2,0xA3,0xA4,0xA5,
    0xA6,0xA7,0xA8,0xA9,0xAA,0xB2,0xB3,0xB4,
    0xB5,0xB6,0xB7,0xB8,0xB9,0xBA,0xC2,0xC3,
    0xC4,0xC5,0xC6,0xC7,0xC8,0xC9,0xCA,0xD2,
    0xD3,0xD4,0xD5,0xD6,0xD7,0xD8,0xD9,0xDA,
    0xE2,0xE3,0xE4,0xE5,0xE6,0xE7,0xE8,0xE9,
    0xEA,0xF2,0xF3,0xF4,0xF5,0xF6,0xF7,0xF8,
    0xF9,0xFA
};

// ---------- bit writer ----------

typedef struct {
    u8 *buf;
    int max;
    int len;
    u32 acc;
    int nbits;
    bool stuff; // byte-stuffing only inside entropy-coded data
} BitW;

static void bwInit(BitW *w, u8 *buf, int max) { w->buf = buf; w->max = max; w->len = 0; w->acc = 0; w->nbits = 0; w->stuff = false; }

static void bwByte(BitW *w, u8 b)
{
    if (w->len >= w->max) return;
    w->buf[w->len++] = b;
    if (w->stuff && b == 0xFF && w->len < w->max) w->buf[w->len++] = 0x00; // byte stuffing
}

static void bwBits(BitW *w, u32 val, int n)
{
    w->acc = (w->acc << n) | (val & ((n == 32) ? 0xFFFFFFFFu : ((1u << n) - 1)));
    w->nbits += n;
    while (w->nbits >= 8) {
        w->nbits -= 8;
        bwByte(w, (u8)((w->acc >> w->nbits) & 0xFF));
    }
}

static void bwFlush(BitW *w)
{
    if (w->nbits > 0) {
        int pad = 8 - w->nbits;
        bwBits(w, (1u << pad) - 1, pad); // pad with 1s
    }
}

static void wMarker(BitW *w, u8 m) { bwByte(w, 0xFF); bwByte(w, m); }
static void wU16(BitW *w, u16 v) { bwByte(w, v >> 8); bwByte(w, v & 0xFF); }

// ---------- huffman tables ----------

typedef struct {
    u8 bits[16];
    const u8 *vals;
    int nvals;
    // derived: code for each symbol index
    u16 code[256];
    u8 size[256];
} Huff;

static void huffBuild(Huff *h, const u8 *bits, const u8 *vals, int nvals)
{
    memcpy(h->bits, bits, 16);
    h->vals = vals;
    h->nvals = nvals;
    u32 code = 0;
    int k = 0;
    for (int len = 1; len <= 16; len++) {
        for (int i = 0; i < bits[len - 1]; i++) {
            h->code[k] = (u16)code;
            h->size[k] = (u8)len;
            code++;
            k++;
        }
        code <<= 1;
    }
}

static void huffWriteTable(BitW *w, u8 cls, u8 id, const u8 *bits, const u8 *vals, int nvals)
{
    wMarker(w, 0xC4); // DHT
    wU16(w, 2 + 1 + 16 + nvals);
    bwByte(w, (cls << 4) | id);
    for (int i = 0; i < 16; i++) bwByte(w, bits[i]);
    for (int i = 0; i < nvals; i++) bwByte(w, vals[i]);
}

static int catOf(int v)
{
    int a = v < 0 ? -v : v;
    int c = 0;
    while (a) { c++; a >>= 1; }
    return c;
}

static void encodeBlock(BitW *w, const int *coef /*64, natural order*/,
                        const u8 *q, int *prevDc, const Huff *dcH, const Huff *acH)
{
    int zz[64];
    for (int i = 0; i < 64; i++) zz[i] = coef[kZigzag[i]];
    // quantize
    for (int i = 0; i < 64; i++) {
        int qv = q[kZigzag[i]];
        int f = zz[i];
        zz[i] = (f >= 0) ? (f + qv / 2) / qv : -((-f + qv / 2) / qv);
    }
    // DC
    int diff = zz[0] - *prevDc;
    *prevDc = zz[0];
    int cat = catOf(diff);
    int idx = 0;
    for (int i = 0; i < dcH->nvals; i++) if (dcH->vals[i] == cat) { idx = i; break; }
    bwBits(w, dcH->code[idx], dcH->size[idx]);
    if (cat > 0) {
        u32 v = (diff < 0) ? (u32)(diff + (1 << cat) - 1) : (u32)diff;
        bwBits(w, v, cat);
    }
    // AC
    int run = 0;
    for (int i = 1; i < 64; i++) {
        int v = zz[i];
        if (v == 0) { run++; continue; }
        while (run > 15) {
            // ZRL
            int zi = 0;
            for (int j = 0; j < acH->nvals; j++) if (acH->vals[j] == 0xF0) { zi = j; break; }
            bwBits(w, acH->code[zi], acH->size[zi]);
            run -= 16;
        }
        int c = catOf(v);
        int sym = (run << 4) | c;
        int ai = 0;
        for (int j = 0; j < acH->nvals; j++) if (acH->vals[j] == sym) { ai = j; break; }
        bwBits(w, acH->code[ai], acH->size[ai]);
        u32 val = (v < 0) ? (u32)(v + (1 << c) - 1) : (u32)v;
        bwBits(w, val, c);
        run = 0;
    }
    if (run > 0) {
        int ei = 0;
        for (int j = 0; j < acH->nvals; j++) if (acH->vals[j] == 0x00) { ei = j; break; }
        bwBits(w, acH->code[ei], acH->size[ei]);
    }
}

// ---------- fixed-point DCT ----------
// A[u][x] = round(C(u) * cos((2x+1)u*pi/16) * 16384), C(0)=1/sqrt(2)
static s16 g_cosA[8][8];
static bool g_cosReady = false;

static void initCos(void)
{
    if (g_cosReady) return;
    for (int u = 0; u < 8; u++) {
        double cu = (u == 0) ? (1.0 / sqrt(2.0)) : 1.0;
        for (int x = 0; x < 8; x++) {
            double v = cu * cos((2 * x + 1) * u * 3.14159265358979 / 16.0) * 16384.0;
            g_cosA[u][x] = (s16)(v >= 0 ? v + 0.5 : v - 0.5);
        }
    }
    g_cosReady = true;
}

// forward DCT of 8x8 block (level-shifted input), output natural-order coefs
static void fdct(const s16 *in, int *out)
{
    int tmp[8][8]; // tmp[u][y] = sum_x in[y][x] * A[u][x]
    for (int y = 0; y < 8; y++)
        for (int u = 0; u < 8; u++) {
            int s = 0;
            for (int x = 0; x < 8; x++) s += in[y * 8 + x] * g_cosA[u][x];
            tmp[u][y] = s;
        }
    for (int u = 0; u < 8; u++)
        for (int v = 0; v < 8; v++) {
            long long s = 0;
            for (int y = 0; y < 8; y++) s += (long long)tmp[u][y] * g_cosA[v][y];
            out[u * 8 + v] = (int)(s >> 30); // divide by 4*16384^2 = 2^30
        }
}

// ---------- public API ----------

int jpegEncodeRgb(const u8 *rgb, int w, int h, int quality,
                  u8 *out, int outMax)
{
    initCos();
    if (w % 8 || h % 8) return 0; // require multiples of 8
    if (quality < 1) quality = 1;
    if (quality > 100) quality = 100;

    int scale = (quality < 50) ? (5000 / quality) : (200 - quality * 2);
    u8 qlum[64], qchrom[64];
    for (int i = 0; i < 64; i++) {
        int a = (kQuantLum[i] * scale + 50) / 100;
        int b = (kQuantChrom[i] * scale + 50) / 100;
        qlum[i] = (u8)clampi(a, 1, 255);
        qchrom[i] = (u8)clampi(b, 1, 255);
    }

    BitW bw;
    bwInit(&bw, out, outMax);

    // SOI
    wMarker(&bw, 0xD8);
    // APP0 JFIF
    wMarker(&bw, 0xE0);
    wU16(&bw, 16);
    bwByte(&bw, 'J'); bwByte(&bw, 'F'); bwByte(&bw, 'I'); bwByte(&bw, 'F'); bwByte(&bw, 0);
    bwByte(&bw, 1); bwByte(&bw, 1); bwByte(&bw, 0);
    wU16(&bw, 1); wU16(&bw, 1); bwByte(&bw, 0); bwByte(&bw, 0);
    // DQT
    wMarker(&bw, 0xDB);
    wU16(&bw, 2 + 65 * 2);
    bwByte(&bw, 0);
    for (int i = 0; i < 64; i++) bwByte(&bw, qlum[kZigzag[i]]); // DQT is zigzag-ordered on the wire
    bwByte(&bw, 1);
    for (int i = 0; i < 64; i++) bwByte(&bw, qchrom[kZigzag[i]]);
    // SOF0
    wMarker(&bw, 0xC0);
    wU16(&bw, 8 + 3 * 3);
    bwByte(&bw, 8);
    wU16(&bw, (u16)h); wU16(&bw, (u16)w);
    bwByte(&bw, 3);
    bwByte(&bw, 1); bwByte(&bw, 0x11); bwByte(&bw, 0); // Y, 1x1, q0
    bwByte(&bw, 2); bwByte(&bw, 0x11); bwByte(&bw, 1); // Cb
    bwByte(&bw, 3); bwByte(&bw, 0x11); bwByte(&bw, 1); // Cr
    // DHT
    huffWriteTable(&bw, 0, 0, kDcLumBits, kDcLumVals, 12);
    huffWriteTable(&bw, 1, 0, kAcLumBits, kAcLumVals, 162);
    huffWriteTable(&bw, 0, 1, kDcChromBits, kDcChromVals, 12);
    huffWriteTable(&bw, 1, 1, kAcChromBits, kAcChromVals, 162);
    // SOS
    wMarker(&bw, 0xDA);
    wU16(&bw, 6 + 2 * 3);
    bwByte(&bw, 3);
    bwByte(&bw, 1); bwByte(&bw, 0x00); // Y: dc0 ac0
    bwByte(&bw, 2); bwByte(&bw, 0x11); // Cb: dc1 ac1
    bwByte(&bw, 3); bwByte(&bw, 0x11); // Cr
    bwByte(&bw, 0); bwByte(&bw, 63); bwByte(&bw, 0);
    bw.stuff = true; // from here on: entropy-coded data with byte stuffing

    Huff dcL, acL, dcC, acC;
    huffBuild(&dcL, kDcLumBits, kDcLumVals, 12);
    huffBuild(&acL, kAcLumBits, kAcLumVals, 162);
    huffBuild(&dcC, kDcChromBits, kDcChromVals, 12);
    huffBuild(&acC, kAcChromBits, kAcChromVals, 162);

    int prevY = 0, prevCb = 0, prevCr = 0;
    s16 block[64];
    int coef[64];

    for (int by = 0; by < h; by += 8) {
        for (int bx = 0; bx < w; bx += 8) {
            // Y
            for (int y = 0; y < 8; y++)
                for (int x = 0; x < 8; x++) {
                    const u8 *p = rgb + ((by + y) * w + bx + x) * 3;
                    int R = p[0], G = p[1], B = p[2];
                    block[y * 8 + x] = (s16)((77 * R + 150 * G + 29 * B) / 256 - 128);
                }
            fdct(block, coef);
            encodeBlock(&bw, coef, qlum, &prevY, &dcL, &acL);
            // Cb
            for (int y = 0; y < 8; y++)
                for (int x = 0; x < 8; x++) {
                    const u8 *p = rgb + ((by + y) * w + bx + x) * 3;
                    int R = p[0], G = p[1], B = p[2];
                    block[y * 8 + x] = (s16)((-43 * R - 85 * G + 128 * B) / 256 + 128 - 128);
                }
            fdct(block, coef);
            encodeBlock(&bw, coef, qchrom, &prevCb, &dcC, &acC);
            // Cr
            for (int y = 0; y < 8; y++)
                for (int x = 0; x < 8; x++) {
                    const u8 *p = rgb + ((by + y) * w + bx + x) * 3;
                    int R = p[0], G = p[1], B = p[2];
                    block[y * 8 + x] = (s16)((128 * R - 107 * G - 21 * B) / 256 + 128 - 128);
                }
            fdct(block, coef);
            encodeBlock(&bw, coef, qchrom, &prevCr, &dcC, &acC);
        }
    }

    bwFlush(&bw);
    bw.stuff = false;
    wMarker(&bw, 0xD9); // EOI
    return bw.len;
}

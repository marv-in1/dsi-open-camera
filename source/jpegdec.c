// DSi Open Camera - clean-room baseline JPEG decoder (matches our encoder:
// baseline sequential DCT, Huffman, 8-bit, 4:4:4). Fixed-point IDCT.
#include "jpegdec.h"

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

typedef struct {
    const u8 *data;
    int len;
    int pos;
    u32 acc;
    int nbits;
} BitR;

static int brByte(BitR *r)
{
    if (r->pos >= r->len) return -1;
    return r->data[r->pos++];
}

static int brBit(BitR *r)
{
    if (r->nbits == 0) {
        int b = brByte(r);
        if (b < 0) return -1;
        if (b == 0xFF) {
            int b2 = brByte(r);
            if (b2 != 0x00) return -1; // marker inside entropy data: unexpected
        }
        r->acc = (u32)b;
        r->nbits = 8;
    }
    r->nbits--;
    return (int)((r->acc >> r->nbits) & 1);
}

static int brBits(BitR *r, int n)
{
    int v = 0;
    for (int i = 0; i < n; i++) {
        int b = brBit(r);
        if (b < 0) return -1;
        v = (v << 1) | b;
    }
    return v;
}

typedef struct {
    u8 bits[16];
    u8 vals[256];
    int nvals;
    int mincode[17];
    int maxcode[17];
    int valptr[17];
} HuffD;

static void huffDecBuild(HuffD *h, const u8 *bits, const u8 *vals, int nvals)
{
    memcpy(h->bits, bits, 16);
    memcpy(h->vals, vals, nvals);
    h->nvals = nvals;
    int code = 0, k = 0;
    for (int len = 1; len <= 16; len++) {
        h->valptr[len] = k;
        h->mincode[len] = code;
        k += bits[len - 1];
        code += bits[len - 1];
        h->maxcode[len] = code - 1;
        code <<= 1;
    }
    h->maxcode[16] = 0x7FFFFFFF; // allow last length
}

static int huffDecode(BitR *r, const HuffD *h)
{
    int code = 0;
    for (int len = 1; len <= 16; len++) {
        int b = brBit(r);
        if (b < 0) return -1;
        code = (code << 1) | b;
        if (h->bits[len - 1] && code <= h->maxcode[len] && code >= h->mincode[len])
            return h->vals[h->valptr[len] + code - h->mincode[len]];
    }
    return -1;
}

// receive/extend
static int receive(BitR *r, int n)
{
    int v = brBits(r, n);
    if (v < 0) return -1;
    if (n > 0 && v < (1 << (n - 1))) v -= (1 << n) - 1;
    return v;
}

// fixed-point IDCT basis (same as encoder)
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

static void idct(const int *coef, s16 *out)
{
    // coef[u*8+v] = F(u,v). Inverse: f(y,x) = sum_u sum_v F(u,v) A[u][x] A[v][y] / 2^30
    int T[8][8]; // T[v][x] = sum_u F(u,v) * A[u][x]
    for (int v = 0; v < 8; v++)
        for (int x = 0; x < 8; x++) {
            int s = 0;
            for (int u = 0; u < 8; u++) s += coef[u * 8 + v] * g_cosA[u][x];
            T[v][x] = s;
        }
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++) {
            long long s = 0;
            for (int v = 0; v < 8; v++) s += (long long)T[v][x] * g_cosA[v][y];
            int val = (int)(s >> 30) + 128;
            out[y * 8 + x] = (s16)clampi(val, 0, 255);
        }
}

int jpegDecodeRgb(const u8 *data, int len, u8 *rgbOut, int *wOut, int *hOut)
{
    initCos();
    if (len < 4 || data[0] != 0xFF || data[1] != 0xD8) return -1;

    u8 qtab[2][64];
    HuffD huff[4]; // 0: dc0, 1: ac0, 2: dc1, 3: ac1
    bool huffOk[4] = {false, false, false, false};
    int width = 0, height = 0;
    int pos = 2;

    // parse markers until SOS
    while (pos < len - 1) {
        if (data[pos] != 0xFF) { pos++; continue; }
        u8 m = data[pos + 1];
        if (m == 0xD8 || m == 0x01 || (m >= 0xD0 && m <= 0xD7)) { pos += 2; continue; }
        if (m == 0xD9) break;
        int seglen = (data[pos + 2] << 8) | data[pos + 3];
        const u8 *seg = data + pos + 4;
        switch (m) {
        case 0xDB: { // DQT
            int p = 0;
            while (p < seglen - 2) {
                int pq = seg[p] >> 4, tq = seg[p] & 0xF;
                p++;
                if (pq == 0) {
                    // DQT values are transmitted in zigzag order
                    for (int i = 0; i < 64; i++) qtab[tq][kZigzag[i]] = seg[p++];
                } else {
                    for (int i = 0; i < 64; i++) { qtab[tq][kZigzag[i]] = (u8)((seg[p] << 8 | seg[p + 1]) & 0xFF); p += 2; }
                }
            }
            break;
        }
        case 0xC0: { // SOF0
            height = (seg[1] << 8) | seg[2];
            width = (seg[3] << 8) | seg[4];
            int ncomp = seg[5];
            if (ncomp != 3) return -1;
            for (int i = 0; i < 3; i++) {
                int samp = seg[7 + i * 3];
                if ((samp >> 4) != 1 || (samp & 0xF) != 1) return -1; // 4:4:4 only
            }
            break;
        }
        case 0xC4: { // DHT
            int p = 0;
            while (p < seglen - 2) {
                int cls = seg[p] >> 4, id = seg[p] & 0xF;
                p++;
                u8 bits[16];
                int total = 0;
                for (int i = 0; i < 16; i++) { bits[i] = seg[p++]; total += bits[i]; }
                huffDecBuild(&huff[(cls << 1) | id], bits, seg + p, total);
                huffOk[(cls << 1) | id] = true;
                p += total;
            }
            break;
        }
        case 0xDA: { // SOS - entropy-coded data follows
            pos += 2 + seglen;
            goto entropy;
        }
        default:
            break;
        }
        pos += 2 + seglen;
    }
    return -1;

entropy:
    if (width <= 0 || height <= 0) return -1;
    for (int i = 0; i < 4; i++) if (!huffOk[i]) return -1;

    BitR r;
    r.data = data; r.len = len; r.pos = pos; r.acc = 0; r.nbits = 0;

    int prevDc[3] = {0, 0, 0};
    s16 block[64];
    int coef[64];
    // component planes: Y, Cb, Cr at full res
    int planeW = width, planeH = height;
    static s16 *planes[3];
    for (int c = 0; c < 3; c++) {
        planes[c] = (s16 *)malloc(planeW * planeH * sizeof(s16));
        if (!planes[c]) return -1;
    }

    for (int by = 0; by < height; by += 8) {
        for (int bx = 0; bx < width; bx += 8) {
            for (int c = 0; c < 3; c++) {
                // decode one 8x8 block
                for (int i = 0; i < 64; i++) coef[i] = 0;
                // huff[] mapping from DHT: (cls<<1)|id -> 0=(0,0) DC-lum,
                // 1=(0,1) DC-chrom, 2=(1,0) AC-lum, 3=(1,1) AC-chrom
                const HuffD *dcH = &huff[c == 0 ? 0 : 1];
                const HuffD *acH = &huff[c == 0 ? 2 : 3];
                const u8 *qt = qtab[c == 0 ? 0 : 1];
                int t = huffDecode(&r, dcH);
                if (t < 0) return -1;
                int diff = receive(&r, t);
                if (diff < -32768) return -1;
                prevDc[c] += diff;
                coef[0] = prevDc[c] * qt[0];
                int k = 1;
                while (k < 64) {
                    int rs = huffDecode(&r, acH);
                    if (rs < 0) return -1;
                    int run = rs >> 4, sz = rs & 0xF;
                    if (sz == 0) {
                        if (run == 15) { k += 16; continue; }
                        break; // EOB
                    }
                    k += run;
                    if (k > 63) return -1;
                    int v = receive(&r, sz);
                    if (v < -32768) return -1;
                    coef[kZigzag[k]] = v * qt[kZigzag[k]];
                    k++;
                }
                idct(coef, block);
                // store into plane
                for (int y = 0; y < 8; y++)
                    for (int x = 0; x < 8; x++)
                        planes[c][(by + y) * planeW + bx + x] = block[y * 8 + x];
            }
        }
    }

    // YCbCr -> RGB
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            int Y = planes[0][y * planeW + x];
            int Cb = planes[1][y * planeW + x] - 128;
            int Cr = planes[2][y * planeW + x] - 128;
            int R = Y + Cr + (Cr >> 2) + (Cr >> 3) + (Cr >> 5);
            int G = Y - ((Cb >> 2) + (Cb >> 4) + (Cb >> 5)) - ((Cr >> 1) + (Cr >> 3) + (Cr >> 4) + (Cr >> 5));
            int B = Y + Cb + (Cb >> 1) + (Cb >> 2) + (Cb >> 6);
            u8 *p = rgbOut + (y * width + x) * 3;
            p[0] = (u8)clampi(R, 0, 255);
            p[1] = (u8)clampi(G, 0, 255);
            p[2] = (u8)clampi(B, 0, 255);
        }
    }

    for (int c = 0; c < 3; c++) free(planes[c]);
    *wOut = width;
    *hOut = height;
    return 0;
}

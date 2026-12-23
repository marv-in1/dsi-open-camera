// DSi Open Camera - filter pixel transforms (own code, integer math only)
// Pixels are in DS native BGR555 format (xBBBBBGGGGGRRRRR).
#include "filters.h"

static const char *kNames[FILTER_COUNT] = {
    "Normal", "Invertieren", "Graustufen", "Sepia",
    "Posterize", "Spiegeln", "Welle"
};

const char *filterName(FilterType f)
{
    if (f < 0 || f >= FILTER_COUNT) return "?";
    return kNames[f];
}

u16 filterPixel(u16 px, FilterType f)
{
    int r = px & 0x1F;
    int g = (px >> 5) & 0x3F;
    int b = (px >> 10) & 0x1F;

    switch (f) {
    case FILTER_INVERT:
        return (u16)((~px) & 0x7FFF);
    case FILTER_GRAY: {
        // luma from 8-bit-expanded channels
        int r8 = (r << 3) | (r >> 2);
        int g8 = (g << 2) | (g >> 4);
        int b8 = (b << 3) | (b >> 2);
        int y = (r8 * 77 + g8 * 150 + b8 * 29) >> 8;
        return dsColor(y, y, y);
    }
    case FILTER_SEPIA: {
        int R = (r << 3) | (r >> 2);
        int G = (g << 2) | (g >> 4);
        int B = (b << 3) | (b >> 2);
        int tr = (R * 393 + G * 769 + B * 189) >> 10;
        int tg = (R * 349 + G * 686 + B * 168) >> 10;
        int tb = (R * 272 + G * 534 + B * 131) >> 10;
        return dsColor(clampi(tr, 0, 255), clampi(tg, 0, 255), clampi(tb, 0, 255));
    }
    case FILTER_POSTERIZE: {
        // keep 3 bits per channel
        int r3 = r & 0x0E, g3 = g & 0x1C, b3 = b & 0x0E;
        return (u16)(0x8000 | r3 | (g3 << 5) | (b3 << 10));
    }
    default:
        return px;
    }
}

// DSi Open Camera - filter pixel transforms (own code, integer math only)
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
    int r = (px >> 11) & 0x1F;
    int g = (px >> 5) & 0x3F;
    int b = px & 0x1F;

    switch (f) {
    case FILTER_INVERT:
        return (u16)(0xFFFF - px);
    case FILTER_GRAY: {
        int y = (r * 77 + g * 150 + b * 29) >> 8; // luma approx on 8-bit-ish
        // scale back to 5/6/5
        int r8 = (y * 255) >> 5, g8 = (y * 255) >> 6, b8 = (y * 255) >> 5;
        return rgb565(r8, g8, b8);
    }
    case FILTER_SEPIA: {
        int R = (r << 3) | (r >> 2);
        int G = (g << 2) | (g >> 4);
        int B = (b << 3) | (b >> 2);
        int tr = (R * 393 + G * 769 + B * 189) >> 10;
        int tg = (R * 349 + G * 686 + B * 168) >> 10;
        int tb = (R * 272 + G * 534 + B * 131) >> 10;
        return rgb565(clampi(tr, 0, 255), clampi(tg, 0, 255), clampi(tb, 0, 255));
    }
    case FILTER_POSTERIZE: {
        int r5 = (r & 0x1C); // 3 bits
        int g6 = (g & 0x38); // 3 bits
        int b5 = (b & 0x1C);
        return (u16)((r5 << 11) | (g6 << 5) | b5);
    }
    default:
        return px;
    }
}

// DSi Open Camera - live filter definitions
#ifndef FILTERS_H
#define FILTERS_H

#include "app.h"

typedef enum {
    FILTER_NORMAL = 0,
    FILTER_INVERT,
    FILTER_GRAY,
    FILTER_SEPIA,
    FILTER_POSTERIZE,
    FILTER_MIRROR,
    FILTER_WAVE,
    FILTER_COUNT
} FilterType;

const char *filterName(FilterType f);
// per-pixel color transform on an RGB565 pixel (geometric filters are
// handled separately in the YUV conversion by remapping source coords)
u16 filterPixel(u16 px, FilterType f);

#endif // FILTERS_H

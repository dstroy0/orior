// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// icons.h: the draw of icons. The program gives its icons as it starts, and the library has none of its own. An icon
// is a path on a square of sixteen units or on a box of its own. Its line has round ends and joins, and its filled
// parts are dots. The call draws an icon once at a pixel size and line width, and saves it in a cache of coverage
// masks (icons.c)
#ifndef ICONS_H
#define ICONS_H
#include "../graphics/raster/raster.h"
#include "embed_dispatch_layout.h"

typedef struct IconsCoverCfg IconsCoverCfg;
typedef struct IconsCfg IconsCfg;

// the entries of the cache, one rasterized icon each. When each entry is in use, the code empties the cache, and it
// rasterizes icons again on demand. The units of an icon's square; and the width of an icon's line in those units, as
// the page draws them
#define ICON_CACHE_ENTRIES 128u
#define ICON_UNITS 16.0f
#define ICON_STROKE 1.1f
// the paths of an icon at most
#define ICONS_PATHS 3u

// The shape of an icon. It holds its name, its paths, and its dots as `fills` triples of center x, center y and radius.
// It holds whether it is the cog, which the code draws from its teeth.
//
// Where it does not draw on the square of sixteen, it holds its own box: left, top, width and height in its units. The
// code fits the box to the square and centers it. Where it has a closed path to fill whole, it holds that path
typedef struct
{
    const char *name;
    const char *path[ICONS_PATHS];
    const float *fill;
    unsigned int fills;
    int cog;
    const float *box;
    const char *filled;
} IconShape;

// A cache entry: whether it is in use, and its key (the icon, the pixel size and the line width). Then the coverage
// mask, allocated in a cell of its own
typedef struct
{
    int used;
    unsigned int icon;
    unsigned int size;
    float stroke;
    RasterMask mask_bits;
} IconCacheEntry;

// The icons: the cache's entries and how many of them are in use. Then the shapes of the program,
// which last as long as the icons. `ready` is 1 from the init to the end
typedef struct
{
    IconCacheEntry entry[ICON_CACHE_ENTRIES];
    unsigned int count;
    unsigned long long covers_used;
    const IconShape *shapes;
    unsigned int shapes_count;
    int ready;
} Icons;

// the icons of the program, the `shapes_count` shapes of `shapes`, with no drawn icon in the cache. The shapes are in
// the byte order of their names
void icons_init(const IconsCfg *args);
// 1 where the icon cache is ready, from the init to the end. A part with no cache draws no icon
int icons_ready(const IconsCfg *args);
// the icon cache forgets each drawn icon as the window lets its block go, and it is not ready after it
void icons_end(const IconsCfg *args);
// whether an icon has the name `name`
int icon_exists(const IconsCfg *args);
// the icon named `name`, drawn on a square of `size` pixels a side, its line `stroke` pixels wide, and kept. The result
// is its mask, with its top left at that of the square. It is EMBED_NULL where no icon has the name or the call got no
// cell
const RasterMask *icon_get(const IconsCfg *args);
// the shape of `corners` corners, each an x and a y in pixels, filled on `cover`, `width` by `height` floats from 0 to
// 1. Each pixel of it takes its share inside the shape where that is more than it has.
// A sample is inside where the edges round it wind about it, as the nonzero fill of SVG has it
void icons_polygon_fill(const IconsCoverCfg *args);
struct IconsCoverCfg
{
    float *cover;
    unsigned int width;
    unsigned int height;
    const float *corner;
    unsigned int corners;
};

struct IconsCfg
{
    const IconShape *shapes;
    unsigned int shapes_count;
    const char *name;
    unsigned int size;
    float stroke;
};

typedef struct
{
    void (*init)(const IconsCfg *args);
    int (*ready)(const IconsCfg *args);
    void (*end)(const IconsCfg *args);
    int (*icon_by_name)(const IconsCfg *args);
    const RasterMask *(*icon)(const IconsCfg *args);
} IconsNs;
EMBED_TABLE_LAYOUT(IconsNs, init, ready, end, icon_by_name, icon);
EMBED_TABLE_STORAGE IconsNs window_icons EMBED_UNUSED = {
    .init = icons_init,
    .ready = icons_ready,
    .end = icons_end,
    .icon_by_name = icon_exists,
    .icon = icon_get,
};

typedef struct
{
    void (*polygon_fill)(const IconsCoverCfg *args);
} IconsCoverNs;
EMBED_TABLE_LAYOUT(IconsCoverNs, polygon_fill);
EMBED_TABLE_STORAGE IconsCoverNs icons_cover EMBED_UNUSED = {
    .polygon_fill = icons_polygon_fill,
};

#endif

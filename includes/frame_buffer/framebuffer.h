// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// framebuffer.h: a window's rasters. The two framebuffers pass between the draw and the display by a ring of MMgr's
// with two segments. The ground's two rasters are the two segments of a ring of their own. Each raster is
// `raster_pitch` of the window's width wide. The rings and the capacity of a segment are the caller's. The caller
// positions the rings over pages that it keeps, commits them as far as the window draws, and gives them back
// (framebuffer.c)
#ifndef FRAMEBUFFER_H
#define FRAMEBUFFER_H
#include "../raster/raster.h"
#include "embed_dispatch_layout.h"
#include "memoria_anularis/memoria_anularis.h"

typedef struct FramebufferRingsCfg FramebufferRingsCfg;
typedef struct FramebufferCfg FramebufferCfg;

// the rasters: the two framebuffers first, then the ground's, then the ground's next, which a paint draws into
#define FRAMEBUFFER_RASTERS 4u
#define FRAMEBUFFER_BACKGROUND 2u
#define FRAMEBUFFER_BACKGROUND_NEXT 3u

// The ring of the framebuffers and its pages, and the ring of the ground and its pages. Then the pixel bytes that each
// raster has capacity for, and the rasters over the segments of the rings
typedef struct
{
    mmgr_ring *frames;
    mmgr_ring *background;
    void *pages;
    void *background_pages;
    unsigned long long capacity;
    Raster raster[FRAMEBUFFER_RASTERS];
} Framebuffer;

// the bytes a window `width` by `height` draws in one raster: the pitch of the width by the height, a word a pixel
unsigned long long framebuffer_bytes(const FramebufferCfg *args);
// the rasters made for a window `width` by `height`, over the `frames` ring of two segments and the `background` ring
// of two. Each segment has `capacity` bytes, and the program draws into the first framebuffer. The return is 1, or 0
// with nothing kept where there is no size or no ring or the window passes the capacity. The second call lets the
// rasters go, and the caller gives back the rings. One at a time: the rings belong to the caller
int framebuffer_init(const FramebufferRingsCfg *args);
void framebuffer_free(const FramebufferRingsCfg *args);
// whether the rasters have capacity for a window `width` by `height`. Then the rasters sized to it, with their pixels
// where they are: 1, or 0 with nothing changed where they have no capacity
int framebuffer_fits(const FramebufferCfg *args);
int framebuffer_fit(const FramebufferRingsCfg *args);
// the framebuffer just drawn, given over for the display. The one that the display showed before goes free, and the
// call gives the raster to draw next
Raster *framebuffer_flip(const FramebufferRingsCfg *args);
// 1 where the rasters lie over their rings, from the init to the free
int framebuffer_ready(const FramebufferCfg *args);
// the raster `at`, below FRAMEBUFFER_RASTERS: a framebuffer, the ground or the ground's next. The program draws into it
Raster *framebuffer_raster(const FramebufferCfg *args);
// The rasters and their rings, to read. A check reads them through it, and no call writes through it
const Framebuffer *framebuffer_read(const FramebufferCfg *args);
struct FramebufferRingsCfg
{
    mmgr_ring *frames;
    mmgr_ring *background;
    unsigned long long capacity;
    unsigned int width;
    unsigned int height;
};

struct FramebufferCfg
{
    unsigned int width;
    unsigned int height;
    unsigned int at;
};

typedef struct
{
    int (*init)(const FramebufferRingsCfg *args);
    void (*free)(const FramebufferRingsCfg *args);
    int (*fit)(const FramebufferRingsCfg *args);
    Raster *(*flip)(const FramebufferRingsCfg *args);
} FramebufferRingsNs;
EMBED_TABLE_LAYOUT(FramebufferRingsNs, init, free, fit, flip);
EMBED_TABLE_STORAGE FramebufferRingsNs framebuffer_rings EMBED_UNUSED = {
    .init = framebuffer_init,
    .free = framebuffer_free,
    .fit = framebuffer_fit,
    .flip = framebuffer_flip,
};

typedef struct
{
    unsigned long long (*bytes)(const FramebufferCfg *args);
    int (*fits)(const FramebufferCfg *args);
    int (*ready)(const FramebufferCfg *args);
    Raster *(*raster)(const FramebufferCfg *args);
    const Framebuffer *(*read)(const FramebufferCfg *args);
} FramebufferNs;
EMBED_TABLE_LAYOUT(FramebufferNs, bytes, fits, ready, raster, read);
EMBED_TABLE_STORAGE FramebufferNs frame_buffer_framebuffer EMBED_UNUSED = {
    .bytes = framebuffer_bytes,
    .fits = framebuffer_fits,
    .ready = framebuffer_ready,
    .raster = framebuffer_raster,
    .read = framebuffer_read,
};

#endif

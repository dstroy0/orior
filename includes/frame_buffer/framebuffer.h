// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// framebuffer.h: a window's rasters. The two framebuffers pass between the draw and the display by a ring of MMgr's
// with two segments. The ground's two rasters are the two segments of a ring of their own. Each raster is
// `gui_raster_pitch` of the window's width wide. The rings and the capacity of a segment are the caller's. The caller
// positions the rings over pages that it keeps, commits them as far as the window draws, and gives them back
// (framebuffer.c)
#ifndef GUI_FRAMEBUFFER_H
#define GUI_FRAMEBUFFER_H
#include "../raster/raster.h"
#include "embed_dispatch_layout.h"
#include "memoria_anularis/memoria_anularis.h"

typedef struct GuiFramebufferRingsCfg GuiFramebufferRingsCfg;
typedef struct GuiFramebufferCfg GuiFramebufferCfg;

// the rasters: the two framebuffers first, then the ground's, then the ground's next, which a paint draws into
#define GUI_FRAMEBUFFER_RASTERS 4u
#define GUI_FRAMEBUFFER_BACKGROUND 2u
#define GUI_FRAMEBUFFER_BACKGROUND_NEXT 3u

// The ring of the framebuffers and its pages, and the ring of the ground and its pages. Then the pixel bytes that each
// raster has capacity for, and the rasters over the segments of the rings
typedef struct
{
    mmgr_ring *frames;
    mmgr_ring *background;
    void *pages;
    void *background_pages;
    unsigned long long capacity;
    GuiRaster raster[GUI_FRAMEBUFFER_RASTERS];
} GuiFramebuffer;

// the bytes a window `width` by `height` draws in one raster: the pitch of the width by the height, a word a pixel
unsigned long long gui_framebuffer_bytes(const GuiFramebufferCfg *args);
// the rasters made for a window `width` by `height`, over the `frames` ring of two segments and the `background` ring
// of two. Each segment has `capacity` bytes, and the program draws into the first framebuffer. The return is 1, or 0
// with nothing kept where there is no size or no ring or the window passes the capacity. The second call lets the
// rasters go, and the caller gives back the rings. One at a time: the rings belong to the caller
int gui_framebuffer_init(const GuiFramebufferRingsCfg *args);
void gui_framebuffer_free(const GuiFramebufferRingsCfg *args);
// whether the rasters have capacity for a window `width` by `height`. Then the rasters sized to it, with their pixels
// where they are: 1, or 0 with nothing changed where they have no capacity
int gui_framebuffer_fits(const GuiFramebufferCfg *args);
int gui_framebuffer_fit(const GuiFramebufferRingsCfg *args);
// the framebuffer just drawn, given over for the display. The one that the display showed before goes free, and the
// call gives the raster to draw next
GuiRaster *gui_framebuffer_flip(const GuiFramebufferRingsCfg *args);
struct GuiFramebufferRingsCfg
{
    GuiFramebuffer *framebuffer;
    mmgr_ring *frames;
    mmgr_ring *background;
    unsigned long long capacity;
    unsigned int width;
    unsigned int height;
};

struct GuiFramebufferCfg
{
    unsigned int width;
    unsigned int height;
    const GuiFramebuffer *framebuffer_read;
};

typedef struct
{
    int (*init)(const GuiFramebufferRingsCfg *args);
    void (*free)(const GuiFramebufferRingsCfg *args);
    int (*fit)(const GuiFramebufferRingsCfg *args);
    GuiRaster *(*flip)(const GuiFramebufferRingsCfg *args);
} GuiFramebufferRingsNs;
EMBED_TABLE_LAYOUT(GuiFramebufferRingsNs, init, free, fit, flip);
EMBED_TABLE_STORAGE GuiFramebufferRingsNs gui_framebuffer_rings EMBED_UNUSED = {
    .init = gui_framebuffer_init,
    .free = gui_framebuffer_free,
    .fit = gui_framebuffer_fit,
    .flip = gui_framebuffer_flip,
};

typedef struct
{
    unsigned long long (*bytes)(const GuiFramebufferCfg *args);
    int (*fits)(const GuiFramebufferCfg *args);
} GuiFramebufferNs;
EMBED_TABLE_LAYOUT(GuiFramebufferNs, bytes, fits);
EMBED_TABLE_STORAGE GuiFramebufferNs gui_framebuffer EMBED_UNUSED = {
    .bytes = gui_framebuffer_bytes,
    .fits = gui_framebuffer_fits,
};

#endif

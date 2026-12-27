// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// framebuffer.c: a window's rasters. The two framebuffers are the two segments of the frames ring: the window draws
// one while the display shows the other. The ground's two rasters are the two segments of the background ring: the
// window draws from one while a paint draws into the other. A ring keeps its state beside its bytes. Thus nothing but
// pixels lies in the segments, and each segment starts where its caller positioned it
#include "framebuffer.h"

#include "memoria_operor/memoria_operor.h"

// The rasters of the program and their rings. Each call of this file reads and writes them
static Framebuffer s_framebuffer;

typedef struct
{
    Raster *raster;
    mmgr_ring *ring;
    embed_word segment;
    void *pages;
    unsigned long long pages_bytes;
} FramebufferCtx;

// a raster positioned over a ring's segment, the pages it lies in and how far into them
EMBED_INLINE void framebuffer_raster_layout(const FramebufferCtx *args)
{
    embed_u8 *const pixels = anularis.seg_at(&(AnularisCfg){.ring = args->ring, .index = args->segment});
    args->raster->pixels = (Color *)(void *)pixels;
    args->raster->pages = args->pages;
    args->raster->pages_bytes = args->pages_bytes;
    // the segment's distance into the pages, which the ring's capacity bounds
    args->raster->positioned = (unsigned long long)(pixels - (embed_u8 *)args->pages);
}

unsigned long long framebuffer_bytes(const FramebufferCfg *args)
{
    return (unsigned long long)EMBED_CALL(frame_buffer_raster_width.pitch, RasterWidthCfg, .width = args->width) *
           args->height * EMBED_SIZEOF(Color);
}

int framebuffer_init(const FramebufferRingsCfg *args)
{
    memor.set(&(MemoriaCfg){.dst = &s_framebuffer, .val = 0, .bytes = EMBED_SIZEOF(s_framebuffer)});
    const unsigned long long window =
        EMBED_CALL(frame_buffer_framebuffer.bytes, FramebufferCfg, .width = args->width, .height = args->height);
    if ((window == 0ULL) || (args->capacity == 0ULL) || (window > args->capacity) || (args->frames == EMBED_NULL) ||
        (args->background == EMBED_NULL))
    {
        return 0;
    }
    s_framebuffer.frames = args->frames;
    s_framebuffer.background = args->background;
    s_framebuffer.capacity = args->capacity;
    const unsigned long long frames_bytes = 2ULL * args->capacity;
    s_framebuffer.pages = anularis.seg_at(&(AnularisCfg){.ring = args->frames, .index = 0u});
    s_framebuffer.background_pages = anularis.seg_at(&(AnularisCfg){.ring = args->background, .index = 0u});
    for (embed_word segment = 0u; segment < 2u; segment += 1u)
    {
        EMBED_CALL(framebuffer_raster_layout, FramebufferCtx, .raster = &s_framebuffer.raster[segment],
                   .ring = args->frames, .segment = segment, .pages = s_framebuffer.pages, .pages_bytes = frames_bytes);
    }
    for (embed_word segment = 0u; segment < 2u; segment += 1u)
    {
        EMBED_CALL(framebuffer_raster_layout, FramebufferCtx,
                   .raster = &s_framebuffer.raster[FRAMEBUFFER_BACKGROUND + segment], .ring = args->background,
                   .segment = segment, .pages = s_framebuffer.background_pages, .pages_bytes = frames_bytes);
    }
    // the capacity holds the window
    (void)framebuffer_fit(args);
    return 1;
}

int framebuffer_fits(const FramebufferCfg *args)
{
    return (s_framebuffer.pages != EMBED_NULL) &&
           (EMBED_CALL(frame_buffer_framebuffer.bytes, FramebufferCfg, .width = args->width, .height = args->height) <=
            s_framebuffer.capacity);
}

int framebuffer_fit(const FramebufferRingsCfg *args)
{
    const unsigned int pitch = EMBED_CALL(frame_buffer_raster_width.pitch, RasterWidthCfg, .width = args->width);
    if (!EMBED_CALL(frame_buffer_framebuffer.fits, FramebufferCfg, .width = args->width, .height = args->height))
    {
        return 0;
    }
    for (unsigned int at = 0u; at < FRAMEBUFFER_RASTERS; at += 1u)
    {
        s_framebuffer.raster[at].width = pitch;
        s_framebuffer.raster[at].height = args->height;
    }
    return 1;
}

Raster *framebuffer_flip(const FramebufferRingsCfg *args)
{
    (void)args;
    mmgr_ring *const frames = s_framebuffer.frames;
    anularis.seg_publish(&(AnularisCfg){.ring = frames});
    if (anularis.seg_inflight(&(AnularisCfg){.ring = frames}) == 2u)
    {
        anularis.seg_release(&(AnularisCfg){.ring = frames});
    }
    embed_word next = 0u;
    // with the framebuffer before it released, one of the two is always free
    (void)anularis.seg_next(&(AnularisCfg){.ring = frames, .out_index = &next});
    return &s_framebuffer.raster[next];
}

void framebuffer_free(const FramebufferRingsCfg *args)
{
    (void)args;
    // the rings and their pages are the caller's, given back by it
    memor.set(&(MemoriaCfg){.dst = &s_framebuffer, .val = 0, .bytes = EMBED_SIZEOF(s_framebuffer)});
}

int framebuffer_ready(const FramebufferCfg *args)
{
    (void)args;
    return s_framebuffer.pages != EMBED_NULL;
}

Raster *framebuffer_raster(const FramebufferCfg *args)
{
    return &s_framebuffer.raster[args->at];
}

const Framebuffer *framebuffer_read(const FramebufferCfg *args)
{
    (void)args;
    return &s_framebuffer;
}

// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// block.h: the window's block, one span of the system's pages. The window reserves it once as it starts, at the size of
// the largest monitor, and gives it back whole as it ends. Every ring of pixels that the window draws is a part of it.
// A part is a ring of MMgr's whose record the linker settles. It lies over its span of the block on a
// GUI_BLOCK_POSITION boundary, where the system's graphics device can place a buffer. The block commits its pages as
// far as the part's draws reach, and the shared cells give none of the window's pixels (block.c)
#ifndef GUI_BLOCK_H
#define GUI_BLOCK_H
#include "../frame_buffer/framebuffer.h"
#include "../raster/raster.h"
#include "embed_dispatch_layout.h"
#include "memoria_anularis/memoria_anularis.h"

typedef struct GuiBlockSizeCfg GuiBlockSizeCfg;
typedef struct GuiBlockPartCfg GuiBlockPartCfg;
typedef struct GuiBlockRasterCfg GuiBlockRasterCfg;
typedef struct GuiBlockFramebufferCfg GuiBlockFramebufferCfg;

// the boundary each part and each of its segments starts on in the block, the placement a graphics device takes a
// buffer at
#define GUI_BLOCK_POSITION (64ULL << 10u)

// The parts, each named with its segments. A segment holds one raster of the largest monitor.
//   - the rasters hold one each.
//   - the glyph cells, the busy indicator and the faces span theirs.
//   - the lattice has a segment for each of its LATTICE_SLOTS lattices, and the faces one a face.
//   - the work parts hold the float coverage that a glyph, an icon or the cut of the wordmark draws in before its
//     bytes. They also hold the row counts that a polygon fill keeps.
//   - the bead part holds the own three groups of beads of the toolkit, a segment each. Those are the beads of the side
//     menu, of the top menu and of the controls.
//
// A program adds parts of its own after them through GUI_BLOCK_PARTS_OWN. Its build defines that as
// part_(NAME, segments) lines, none where it defines none
#ifndef GUI_BLOCK_PARTS_OWN
#define GUI_BLOCK_PARTS_OWN(part_)
#endif
#define GUI_BLOCK_PARTS(part_)                                                                                        \
    part_(FRAMES, 2u)                                                                                                  \
    part_(BACKGROUND, 1u)                                                                                              \
    part_(PREFERENCES, 1u)                                                                                             \
    part_(PREFERENCES_GROUND, 1u)                                                                                      \
    part_(DIALOG, 1u)                                                                                                  \
    part_(DIALOG_GROUND, 1u)                                                                                           \
    part_(BASE_RETAINED, 1u)                                                                                               \
    part_(WORDMARK_UNDER, 1u)                                                                                          \
    part_(WORDMARK_NAME, 1u)                                                                                           \
    part_(WORDMARK_FLIGHT, 1u)                                                                                         \
    part_(WORDMARK_WORK, 1u)                                                                                           \
    part_(ICONS, 2u)                                                                                                   \
    part_(ICON_COVERS, 1u)                                                                                             \
    part_(ICON_WORK, 1u)                                                                                               \
    part_(FILL_WORK, 1u)                                                                                               \
    part_(GLYPH_TABLES, 1u)                                                                                            \
    part_(GLYPH_CELLS, 3u)                                                                                             \
    part_(GLYPH_MASKS, 1u)                                                                                             \
    part_(GLYPH_WORK, 1u)                                                                                              \
    part_(FACES, 8u)                                                                                                   \
    part_(CONTROLS, 1u)                                                                                                \
    part_(BEAD, 3u)                                                                                                    \
    part_(BUSY, 2u)                                                                                                    \
    part_(STAGES, 1u)                                                                                                  \
    part_(LATTICE, 8u)                                                                                                 \
    part_(BASE_TILES, 1u)                                                                                              \
    GUI_BLOCK_PARTS_OWN(part_)
#define GUI_BLOCK_PART_NAMED(name_, segments_) GUI_BLOCK_##name_,
enum
{
    GUI_BLOCK_PARTS(GUI_BLOCK_PART_NAMED) GUI_BLOCK_COUNT
};
// the max segments a part has
#define GUI_BLOCK_SEGMENTS_MAX 8u

// the block reserved for a monitor `width` by `height`, with nothing of it committed. The result is 1, or 0 where there
// is no size or the system gave no pages.
// Then the block given back whole, each part with it. Then the bytes of one raster of the largest monitor, the capacity of
// a segment, 0 where the block has no pages
int gui_block_init(const GuiBlockSizeCfg *args);
void gui_block_free(const GuiBlockSizeCfg *args);
unsigned long long gui_block_raster_bytes(const GuiBlockSizeCfg *args);
// The calls on the parts. Each gives NULL where the block has no pages.
//   - the ring of part `part`, positioned anew over the span of the part, its segments those of the part. The call
//     commits the pages of each segment as far as `bytes` reach. The result is the ring, or NULL where `bytes` pass a
//     segment.
//   - the ring as it is.
//   - `bytes` from the start of segment `segment` of part `part`, committed. The result is the span, or NULL where
//     `bytes` pass a segment.
//   - `bytes` taken at `*cursor` from the start of part `part`, across its segments, committed. The cursor moves past
//     them to the boundary of a word. The result is the span, or NULL where the take passes the part. The cursor then
//     stays as it was.
mmgr_ring *gui_block_ring(const GuiBlockPartCfg *args);
mmgr_ring *gui_block_ring_read(const GuiBlockPartCfg *args);
unsigned char *gui_block_span(const GuiBlockPartCfg *args);
unsigned char *gui_block_take(const GuiBlockPartCfg *args);
// a raster of `width` by `height`, made clear over segment `segment` of part `part`, with its pixels committed. The
// result is 1, or 0 where the block has no pages or the raster passes the segment
int gui_block_raster_init(const GuiBlockRasterCfg *args);
// The committed pages of segment `segment` of part `part` given back to the system. A window that shows only at times
// gives the pages of its parts back as it closes. The next span, take or raster of the segment commits them again,
// each byte 0. A pointer into the segment is not valid after the call
void gui_block_part_given(const GuiBlockPartCfg *args);
// the framebuffers, positioned over the frames and background parts for a window `width` by `height`. The capacity of a
// segment is one raster of the largest monitor. The result is 1, or 0 where the block has no pages or the window
// passes the capacity.
// Then the framebuffers sized to a window `width` by `height`, with the pages of each segment committed as far as the
// window draws. The result is 1, or 0 with no change where the window passes the capacity
int gui_block_framebuffer_init(const GuiBlockFramebufferCfg *args);
int gui_block_framebuffer_fit(const GuiBlockFramebufferCfg *args);

// The pages of the system that the block sits in, as the system of the caller gives them:
//   - `bytes` of pages reserved, NULL where the system gives none.
//   - `bytes` of pages at `at` committed, 1 or 0.
//   - `bytes` of committed pages at `at` given back, their addresses still reserved.
//   - the reserve at `at` given back whole, `bytes` of it.
typedef struct
{
    void *(*reserve)(unsigned long long bytes);
    int (*commit)(void *at, unsigned long long bytes);
    void (*decommit)(void *at, unsigned long long bytes);
    void (*free)(void *at, unsigned long long bytes);
} GuiBlockPages;

struct GuiBlockSizeCfg
{
    unsigned int width;
    unsigned int height;
    const GuiBlockPages *pages;
};

struct GuiBlockPartCfg
{
    unsigned int part;
    unsigned int segment;
    unsigned long long bytes;
    unsigned long long *cursor;
};

struct GuiBlockRasterCfg
{
    GuiRaster *raster;
    unsigned int width;
    unsigned int height;
    unsigned int part;
    unsigned int segment;
};

struct GuiBlockFramebufferCfg
{
    GuiFramebuffer *framebuffer;
    unsigned int width;
    unsigned int height;
};

typedef struct
{
    int (*init)(const GuiBlockSizeCfg *args);
    void (*free)(const GuiBlockSizeCfg *args);
    unsigned long long (*raster_bytes)(const GuiBlockSizeCfg *args);
} GuiBlockSizeNs;
EMBED_TABLE_LAYOUT(GuiBlockSizeNs, init, free, raster_bytes);
EMBED_TABLE_STORAGE GuiBlockSizeNs gui_block_size EMBED_UNUSED = {
    .init = gui_block_init,
    .free = gui_block_free,
    .raster_bytes = gui_block_raster_bytes,
};

typedef struct
{
    mmgr_ring *(*ring)(const GuiBlockPartCfg *args);
    mmgr_ring *(*ring_read)(const GuiBlockPartCfg *args);
    unsigned char *(*span)(const GuiBlockPartCfg *args);
    unsigned char *(*take)(const GuiBlockPartCfg *args);
    void (*given)(const GuiBlockPartCfg *args);
} GuiBlockPartNs;
EMBED_TABLE_LAYOUT(GuiBlockPartNs, ring, ring_read, span, take, given);
EMBED_TABLE_STORAGE GuiBlockPartNs gui_block_part EMBED_UNUSED = {
    .ring = gui_block_ring,
    .ring_read = gui_block_ring_read,
    .span = gui_block_span,
    .take = gui_block_take,
    .given = gui_block_part_given,
};

typedef struct
{
    int (*init)(const GuiBlockRasterCfg *args);
} GuiBlockRasterNs;
EMBED_TABLE_LAYOUT(GuiBlockRasterNs, init);
EMBED_TABLE_STORAGE GuiBlockRasterNs gui_block_raster EMBED_UNUSED = {
    .init = gui_block_raster_init,
};

typedef struct
{
    int (*init)(const GuiBlockFramebufferCfg *args);
    int (*fit)(const GuiBlockFramebufferCfg *args);
} GuiBlockFramebufferNs;
EMBED_TABLE_LAYOUT(GuiBlockFramebufferNs, init, fit);
EMBED_TABLE_STORAGE GuiBlockFramebufferNs gui_block_framebuffer EMBED_UNUSED = {
    .init = gui_block_framebuffer_init,
    .fit = gui_block_framebuffer_fit,
};

#endif

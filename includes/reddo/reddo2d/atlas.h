// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// atlas.h: the atlas of Spine, which builds on the atlas of libGDX. It is a text of pages, each with its regions. A
// page begins at the first line and after each blank line. Its first line is the name of its PNG file, and its keys
// follow. Each other line with no `:` begins a region, and the keys after it are the region's. A line in double quotes
// is a name too, and its name is each byte between the quotes, a `:` among them.
//
// A page holds `size`, `format`, `filter`, `repeat`, `pma` and `scale`. A region holds `bounds`, `offsets`, `rotate`,
// `index`, `split` and `pad`. The older keys `xy`, `size`, `orig` and `offset` give the same facts. A region also holds
// the four keys of reddo2d:
// - `pivot` is the place of the root in the region, as a slice of Aseprite gives it. It is a decimal.
// - `duration` is the time of the frame in milliseconds, as Aseprite gives it.
// - `boundingbox` is the box of the hits, as the attachment of Spine gives it.
// - `root` is the place across of the root in the frame, and in the next frame, in 16.16. It is the root motion of
//   Spine, and the move of the planted foot gives it.
//
// The frames of one animation are one name, with `index` from 0 on, as libGDX numbers them. The read sorts the
// regions by name and index once, and a find is a binary search. The write gives the text back for the same tables
// (atlas.c, atlas_read.c)
#ifndef REDDO2D_ATLAS_H
#define REDDO2D_ATLAS_H
#include "../../platform/platform.h"
#include "embed_dispatch_layout.h"
#include "locus_carcerum/locus_carcerum.h"
#include "reddo2d.h"

typedef struct Reddo2dAtlasCfg Reddo2dAtlasCfg;

// The formats of a page, in the order of their words: Alpha, Intensity, LuminanceAlpha, RGB565, RGB888, RGBA4444, and
// RGBA8888, the one that the write gives
#define REDDO2D_ATLAS_ALPHA 0u
#define REDDO2D_ATLAS_INTENSITY 1u
#define REDDO2D_ATLAS_LUMINANCE_ALPHA 2u
#define REDDO2D_ATLAS_RGB565 3u
#define REDDO2D_ATLAS_RGB888 4u
#define REDDO2D_ATLAS_RGBA4444 5u
#define REDDO2D_ATLAS_RGBA8888 6u

// The filters of a page, in the order of their words: Linear, MipMap, the four MipMap pairs, and Nearest
#define REDDO2D_ATLAS_LINEAR 0u
#define REDDO2D_ATLAS_MIPMAP 1u
#define REDDO2D_ATLAS_MIPMAP_LINEAR_LINEAR 2u
#define REDDO2D_ATLAS_MIPMAP_LINEAR_NEAREST 3u
#define REDDO2D_ATLAS_MIPMAP_NEAREST_LINEAR 4u
#define REDDO2D_ATLAS_MIPMAP_NEAREST_NEAREST 5u
#define REDDO2D_ATLAS_NEAREST 6u

// the sides that a page repeats along: none, x, y, or both
#define REDDO2D_ATLAS_REPEAT_NONE 0u
#define REDDO2D_ATLAS_REPEAT_X 1u
#define REDDO2D_ATLAS_REPEAT_Y 2u
#define REDDO2D_ATLAS_REPEAT_XY 3u

// the index of a region that is no frame of an animation
#define REDDO2D_ATLAS_NO_INDEX (-1)

// A page: the name of its file, its size, its format, its two filters, its repeat, and whether its colors carry their
// alpha. Last is the scale that Spine packed its images at, 0 where the atlas gives none
typedef struct
{
    char name[REDDO2D_CHAIN_BYTES];
    unsigned int width;
    unsigned int height;
    unsigned int format;
    unsigned int filter_min;
    unsigned int filter_mag;
    unsigned int repeat;
    unsigned int pma;
    float scale;
} Reddo2dAtlasPage;

// A region. It holds its name, its page and its index, and its place and size on the page. It holds where the trim cut
// it from its frame, and the size of the frame. It holds its turn in degrees, then its nine-patch split and pad where
// it has them. Then come the keys of reddo2d, each with whether the region has it.
//
// Last is the place of its frame among the frames of the bake, which the bake alone gives. The live limbs and the
// bones of a frame are at that place (live.h, bake.h)
typedef struct
{
    char name[REDDO2D_CHAIN_BYTES];
    unsigned int page;
    embed_i32 index;
    unsigned int x;
    unsigned int y;
    unsigned int width;
    unsigned int height;
    embed_i32 offset_x;
    embed_i32 offset_y;
    unsigned int original_width;
    unsigned int original_height;
    unsigned int rotate;
    unsigned int has_split;
    embed_i32 split[4];
    unsigned int has_pad;
    embed_i32 pad[4];
    unsigned int has_pivot;
    embed_i32 pivot_x;
    embed_i32 pivot_y;
    // The pivot in 16.16. `pivot_x` and `pivot_y` are the whole numbers nearest to it, and a half goes up. It is 0
    // where `pivot_x` or `pivot_y` is past the range of 16.16
    embed_i32 pivot_fixed[2];
    unsigned int duration;
    unsigned int has_box;
    embed_i32 box[4];
    unsigned int has_root;
    embed_i32 root[2];
    unsigned int frame;
} Reddo2dAtlasRegion;

// An atlas as the read gives it. Its pages lie inline. Its regions lie in the table of the caller, with their count
// and the room of the table
typedef struct
{
    Reddo2dAtlasPage pages[REDDO2D_PAGES];
    unsigned int pages_count;
    Reddo2dAtlasRegion *regions;
    unsigned int regions_count;
    unsigned int regions_room;
} Reddo2dAtlas;

// The most regions that the `length` bytes at `text` can hold, into `regions_out`: its lines with no `:` or in double
// quotes. The answer is REDDO2D_READ, REDDO2D_NOT_TEXT for a text with a 0 byte, or REDDO2D_TOO_LARGE where the count
// passes the bounds
unsigned int reddo2d_atlas_counted(const Reddo2dAtlasCfg *args);
// The `length` bytes at `text` read into `atlas`, whose table the caller takes at the count of the first pass. The
// regions go in the order of their names and indexes, through a cell from `owner` that the call gives back. The answer
// is REDDO2D_READ, or one of these refusals at the line in `line_out`:
// - REDDO2D_NO_HEAD for a key before the first page, or a region key before the first region.
// - REDDO2D_UNKNOWN for a key or a word that the format does not hold.
// - REDDO2D_WORD_COUNT for a key with too many or too few values, and REDDO2D_NUMBER for a value that is no number.
// - REDDO2D_RANGE for a number past the range of its key.
// - REDDO2D_TEXT_LONG for a name past REDDO2D_CHAIN_BYTES, and REDDO2D_TWICE for a name and index that come twice.
// - REDDO2D_TABLE_FULL where a table has no room, and REDDO2D_NO_CELL where the pool has no cell for the sort.
unsigned int reddo2d_atlas_read(const Reddo2dAtlasCfg *args);
// The place of the region `name` at the index `index` of `atlas_read`, REDDO2D_NONE where it has none
unsigned int reddo2d_atlas_found(const Reddo2dAtlasCfg *args);
// The frames of the animation `name` of `atlas_read`: the place of its first region, and the count into `count_out`.
// The answer is REDDO2D_NONE where it has none
unsigned int reddo2d_atlas_frames(const Reddo2dAtlasCfg *args);
// The text of `atlas_read` put on `text_out`, page after page, each region in the order of the table. A key with the
// value that the read takes where the key is absent does not go
void reddo2d_atlas_written(const Reddo2dAtlasCfg *args);
// The regions of `atlas` sorted by name and index once, through a cell from `owner`. The answer is REDDO2D_READ,
// REDDO2D_NO_CELL, or REDDO2D_TWICE for a name and index that come twice
unsigned int reddo2d_atlas_sorted(const Reddo2dAtlasCfg *args);

struct Reddo2dAtlasCfg
{
    const char *text;
    unsigned int length;
    unsigned int *regions_out;
    Reddo2dAtlas *atlas;
    const Reddo2dAtlas *atlas_read;
    unsigned int *line_out;
    const CellOwner *owner;
    const char *name;
    embed_i32 index;
    unsigned int *count_out;
    PlatformText *text_out;
};

typedef struct
{
    unsigned int (*counted)(const Reddo2dAtlasCfg *args);
    unsigned int (*read)(const Reddo2dAtlasCfg *args);
    unsigned int (*found)(const Reddo2dAtlasCfg *args);
    unsigned int (*frames)(const Reddo2dAtlasCfg *args);
    void (*written)(const Reddo2dAtlasCfg *args);
    unsigned int (*sorted)(const Reddo2dAtlasCfg *args);
} Reddo2dAtlasNs;
EMBED_TABLE_LAYOUT(Reddo2dAtlasNs, counted, read, found, frames, written, sorted);
EMBED_TABLE_STORAGE Reddo2dAtlasNs reddo2d_atlas EMBED_UNUSED = {
    .counted = reddo2d_atlas_counted,
    .read = reddo2d_atlas_read,
    .found = reddo2d_atlas_found,
    .frames = reddo2d_atlas_frames,
    .written = reddo2d_atlas_written,
    .sorted = reddo2d_atlas_sorted,
};

#endif

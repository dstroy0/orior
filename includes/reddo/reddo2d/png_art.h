// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// png_art.h: art drawn as PNG files, one file for each part. The path of a file in the folder of the art names its
// part as a chain. Each folder and each dot of the file name begin a link, and the end `.png` goes. Thus
// `hero/arm.left.png` is the part hero.arm.left, as an SVG group of that chain is.
//
// A file name that ends in `_` and digits is a frame of an animation. The digits are its index, as the atlas of
// libGDX gives it. Thus `hero/walk_0.png` and `hero/walk_1.png` are the frames 0 and 1 of hero.walk. A part with no
// digits has the index -1.
//
// The parts sort once by name and index, and each find is a binary search, as the regions of an atlas are (atlas.c).
// A PNG reads at its own size into a raster through the reader of the window (png.h) (png_art.c)
#ifndef REDDO2D_PNG_ART_H
#define REDDO2D_PNG_ART_H
#include "../../graphics/raster/raster.h"
#include "embed_dispatch_layout.h"
#include "locus_carcerum/locus_carcerum.h"
#include "reddo2d.h"

typedef struct Reddo2dPngArtCfg Reddo2dPngArtCfg;

// the most pixels of a PNG of art, and the most digits of the index of a frame
#define REDDO2D_PNG_PIXELS (1u << 24u)
#define REDDO2D_PNG_INDEX_DIGITS 6u

// A part of the art: its name as a chain, 0 after its end, and its index, -1 for none. Last, the place of its file in
// the list of the caller
typedef struct
{
    char name[REDDO2D_CHAIN_BYTES];
    embed_i32 index;
    unsigned int file;
} Reddo2dPngPart;

// The path of `length` bytes at `path`, in the folder of the art, as a part into `part_out`, with `file` as its file.
// A `/` or a `\` goes between two folders. The answer is REDDO2D_READ, or one of these refusals:
// - REDDO2D_UNKNOWN for a path that does not end in `.png` in any case, or for an empty link.
// - REDDO2D_UNKNOWN for a space, a tab, a return or a bracket, which no link of a chain holds.
// - REDDO2D_TEXT_LONG for a name past REDDO2D_CHAIN_BYTES, and REDDO2D_RANGE for an index past
//   REDDO2D_PNG_INDEX_DIGITS digits.
unsigned int reddo2d_png_part_named(const Reddo2dPngArtCfg *args);
// The `count` parts of `parts` sorted by name and index through a cell from `owner`. The answer is REDDO2D_READ, or a
// refusal at the sorted place in `refused_out`:
// - REDDO2D_TWICE for a name and an index that come twice.
// - REDDO2D_NO_CELL where the pool has no cell for the sort.
unsigned int reddo2d_png_parts_sorted(const Reddo2dPngArtCfg *args);
// the place of the part of the terminated `name` at `index` among the `count` sorted `parts_read`, REDDO2D_NONE where
// none
unsigned int reddo2d_png_part_found(const Reddo2dPngArtCfg *args);
// The place of the part of the file whose name is the terminated `name` with no `.png`, REDDO2D_NONE where none. The
// digits after a last `_` of the name are the index of the part, as they are in the name of the file
unsigned int reddo2d_png_part_imaged(const Reddo2dPngArtCfg *args);
// The PNG of `size` bytes at `bytes` read at its own size into `raster_out`. Its pixels, each straight 0xAARRGGBB, lie
// in a cell from `owner`, which the caller gives back. The cell is on the persistent tier where `persistent` is 1,
// else on the temporary tier. The answer is REDDO2D_READ, or:
// - REDDO2D_NUMBER for bytes that are no PNG, or a PNG that does not read.
// - REDDO2D_RANGE for a PNG past REDDO2D_PNG_PIXELS, and REDDO2D_NO_CELL where the pool has no cell.
unsigned int reddo2d_png_read(const Reddo2dPngArtCfg *args);

struct Reddo2dPngArtCfg
{
    const char *path;
    unsigned int length;
    unsigned int file;
    Reddo2dPngPart *part_out;
    Reddo2dPngPart *parts;
    const Reddo2dPngPart *parts_read;
    unsigned int count;
    unsigned int *refused_out;
    const char *name;
    embed_i32 index;
    const unsigned char *bytes;
    unsigned long long size;
    Raster *raster_out;
    const CellOwner *owner;
    unsigned int persistent;
};

typedef struct
{
    unsigned int (*named)(const Reddo2dPngArtCfg *args);
    unsigned int (*sorted)(const Reddo2dPngArtCfg *args);
    unsigned int (*found)(const Reddo2dPngArtCfg *args);
    unsigned int (*imaged)(const Reddo2dPngArtCfg *args);
    unsigned int (*read)(const Reddo2dPngArtCfg *args);
} Reddo2dPngArtNs;
EMBED_TABLE_LAYOUT(Reddo2dPngArtNs, named, sorted, found, imaged, read);
EMBED_TABLE_STORAGE Reddo2dPngArtNs reddo2d_png_art EMBED_UNUSED = {
    .named = reddo2d_png_part_named,
    .sorted = reddo2d_png_parts_sorted,
    .found = reddo2d_png_part_found,
    .imaged = reddo2d_png_part_imaged,
    .read = reddo2d_png_read,
};

#endif

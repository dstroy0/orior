// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// art_pack.h: the images of an import packed on pages. Each image is one draw of the caller at one size. The pack draws
// each image once, and keeps its trim and the digest of its pixels. It puts the trims on pages in the order of their
// heights, as the pack of a bake puts its frames. Then it draws each image again into its page. Thus one image and one
// page are in the pool at once.
//
// Two images with the same pixels in their trims have one place. The places depend on the pixels alone, and so the
// pages are the same on each host (art_pack.c)
#ifndef REDDO2D_ART_PACK_H
#define REDDO2D_ART_PACK_H
#include "../../codecs/blake3/blake3.h"
#include "../../graphics/raster/raster.h"
#include "embed_dispatch_layout.h"
#include "locus_carcerum/locus_carcerum.h"
#include "reddo2d.h"

typedef struct Reddo2dArtPackCfg Reddo2dArtPackCfg;

// The pixels between two images of a page. Then the side of a page where each image fits it. Last is the most side of a
// page with more than one image, as a skyline holds it
#define REDDO2D_ART_PACK_PADDING 2u
#define REDDO2D_ART_PACK_SIDE 4096u
#define REDDO2D_ART_PACK_SIDE_MOST 65535u

// An image of a pack: the digest of its pixels in its trim, the trim in the image, then its page and its place there.
// `same` is the first image with the same pixels, its own place in the table where it is the first
typedef struct
{
    unsigned char digest[BLAKE3_BYTES];
    unsigned int left;
    unsigned int top;
    unsigned int width;
    unsigned int height;
    unsigned int page;
    unsigned int x;
    unsigned int y;
    unsigned int same;
} Reddo2dArtImage;

// The image `at` drawn into `raster`, which holds the size of the pack and is clear. Each draw of one image gives the
// same pixels. The answer is REDDO2D_READ, or a refusal, which ends the pack
typedef unsigned int (*Reddo2dArtDraw)(void *context, unsigned int at, Raster *raster);
// The page `page` of the pack, whole, given to the caller. The answer is REDDO2D_READ, or a refusal, which ends the
// pack
typedef unsigned int (*Reddo2dArtPagePut)(void *context, unsigned int page, const Raster *raster);

// The `count` images of `draw`, each `width` by `height`, packed on pages. The table `images` of the caller holds
// `count` records, and each gets its trim, its page and its place. An image with no covered pixel keeps one clear
// pixel. A page is as large as its images reach. The count of the pages goes into `pages_out` before the first page
// goes to `page_put`.
//
// The call takes its cells from `owner` and gives them back before it returns. The answer is REDDO2D_READ, the refusal
// of a draw or of a page, or one of these:
// - REDDO2D_RANGE for an image with a side of 0, or a `side` past REDDO2D_ART_PACK_SIDE_MOST.
// - REDDO2D_TOO_LARGE for a trim with a side past REDDO2D_PNG_SIDE.
// - REDDO2D_NO_CELL where the pool has no cell for an image, a page or the tables.
unsigned int reddo2d_art_packed(const Reddo2dArtPackCfg *args);

struct Reddo2dArtPackCfg
{
    unsigned int width;
    unsigned int height;
    // the least side of a page, and 0 is REDDO2D_ART_PACK_SIDE
    unsigned int side;
    Reddo2dArtImage *images;
    unsigned int count;
    Reddo2dArtDraw draw;
    Reddo2dArtPagePut page_put;
    void *context;
    unsigned int *pages_out;
    const CellOwner *owner;
};

typedef struct
{
    unsigned int (*packed)(const Reddo2dArtPackCfg *args);
} Reddo2dArtPackNs;
EMBED_TABLE_LAYOUT(Reddo2dArtPackNs, packed);
EMBED_TABLE_STORAGE Reddo2dArtPackNs reddo2d_art_pack EMBED_UNUSED = {
    .packed = reddo2d_art_packed,
};

#endif

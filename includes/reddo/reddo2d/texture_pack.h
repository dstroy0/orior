// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// texture_pack.h: the texture packer of Spine over images that the caller draws. Each image has a size of its own. The
// pack draws each image once and strips the whitespace round it. It puts the images on pages (pack_rects.h), and then
// draws each image again into its page. Thus one image and one page are in the pool at once.
//
// The settings say how the whitespace goes, and whether two images with the same pixels have one place. They say
// whether the edges of an image go on into its padding, and whether a page has its alpha in its colors.
// Bleed gives the clear pixels of a page the colors round them (texture_pack.c, texture_page.c)
#ifndef REDDO2D_TEXTURE_PACK_H
#define REDDO2D_TEXTURE_PACK_H
#include "../../graphics/raster/raster.h"
#include "embed_dispatch_layout.h"
#include "locus_carcerum/locus_carcerum.h"
#include "pack_settings.h"
#include "reddo2d.h"

typedef struct Reddo2dTexturePackCfg Reddo2dTexturePackCfg;

// An image of a pack. The caller gives its size and what stays of it. `kept` is a box that stays whole: its left, its
// top, its right and its foot, all 0 for none. A mesh keeps the box of its UVs. `covered` is 1 where the covered pixels
// stay too, as a region needs them. `patch` is 1 for a ninepatch, which keeps its whitespace and does not turn.
//
// `masked` is 1 where Polygons keeps the triangles of the image alone, as only meshes show it.
//
// The pack gives the box that stays, its page and its place there. `page` is REDDO2D_NONE for an image that Ignore
// blank images leaves out. `turned` is 1 where the image stands turned by 90 degrees against the clock, with its right
// edge up. `same` is the first image with the same pixels, its own place in the table where it is the first
typedef struct
{
    unsigned int width;
    unsigned int height;
    unsigned int kept[4];
    unsigned int covered;
    unsigned int patch;
    unsigned int masked;
    unsigned int left;
    unsigned int top;
    unsigned int trim_width;
    unsigned int trim_height;
    unsigned int page;
    unsigned int x;
    unsigned int y;
    unsigned int turned;
    unsigned int same;
} Reddo2dTextureImage;

// A triangle that a mesh shows of the image `image`: three corners, each across and then down, from 0 to 1 over the
// image
typedef struct
{
    unsigned int image;
    float points[6];
} Reddo2dTextureTriangle;

// The image `at` drawn into `raster`, which has the size of the image and is clear. The colors carry their alpha. Each
// draw of one image gives the same pixels. The answer is REDDO2D_READ, or a refusal, which ends the pack
typedef unsigned int (*Reddo2dTextureDraw)(void *context, unsigned int at, Raster *raster);
// The page `page` of the pack, whole, given to the caller. The answer is REDDO2D_READ, or a refusal, which ends the
// pack
typedef unsigned int (*Reddo2dTexturePagePut)(void *context, unsigned int page, const Raster *raster);

// The `count` images at `images` packed by `settings_read`. The count of the pages goes into `pages_out` before the
// first page goes to `page_put`. The colors of a page carry their alpha where `premultiply` of the settings is 1, and
// for a JPG. Else they are straight.
// With Polygons, an image with `masked` takes the pixels of its triangles alone, and other images can lie in the rest
// of its box. The table `triangles_read` is in the order of the images, and `triangles_base` is the number of the first
// image there.
//
// `pages_most` is the most pages that the caller takes, 0 for no such limit. With a `page_put` of EMBED_NULL, the pack
// finds the places and makes no page.
//
// The call takes its cells from `owner` and gives them back before it returns. The answer is REDDO2D_READ, the refusal
// of a draw or of a page, a refusal of the boxes (pack_rects.h), or one of these:
// - REDDO2D_TOO_LARGE for more pages than `pages_most`, of which none goes to `page_put`.
// - REDDO2D_RANGE for an image with a side of 0 or past REDDO2D_PNG_SIDE.
// - REDDO2D_NO_CELL.
// The place of the image of a refusal goes into `refused_out`, REDDO2D_NONE for a refusal of no image
unsigned int reddo2d_texture_packed(const Reddo2dTexturePackCfg *args);

struct Reddo2dTexturePackCfg
{
    const Reddo2dPackSettings *settings_read;
    Reddo2dTextureImage *images;
    unsigned int count;
    Reddo2dTextureDraw draw;
    Reddo2dTexturePagePut page_put;
    void *context;
    const Reddo2dTextureTriangle *triangles_read;
    unsigned int triangles;
    unsigned int triangles_base;
    unsigned int pages_most;
    unsigned int *pages_out;
    unsigned int *refused_out;
    const CellOwner *owner;
};

typedef struct
{
    unsigned int (*packed)(const Reddo2dTexturePackCfg *args);
} Reddo2dTexturePackNs;
EMBED_TABLE_LAYOUT(Reddo2dTexturePackNs, packed);
EMBED_TABLE_STORAGE Reddo2dTexturePackNs reddo2d_texture_pack EMBED_UNUSED = {
    .packed = reddo2d_texture_packed,
};

#endif

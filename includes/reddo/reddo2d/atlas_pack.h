// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// atlas_pack.h: the files of an atlas from images that the caller draws, by the settings of the texture packer. The
// images come in groups. Each group has settings of its own and pages of its own, as each folder of images has for
// Spine. The pages of all groups go into one atlas.
//
// Each scale of the settings gives an atlas. A suffix goes after the name of the atlas. With no suffix, the atlases of
// more than one scale go into a folder for each scale (atlas_pack.c)
#ifndef REDDO2D_ATLAS_PACK_H
#define REDDO2D_ATLAS_PACK_H
#include "../../graphics/raster/raster.h"
#include "embed_dispatch_layout.h"
#include "locus_carcerum/locus_carcerum.h"
#include "pack_settings.h"
#include "reddo2d.h"
#include "texture_pack.h"

typedef struct Reddo2dAtlasPackCfg Reddo2dAtlasPackCfg;

// An image of an atlas: its name, its index with REDDO2D_ATLAS_NO_INDEX for none, and its size in pixels.
//
// `covered` is 1 where the covered pixels of the image stay, as a region needs them. `meshed` is 1 where a mesh shows
// the image. Then `uvs` is the box of the UVs of its meshes: the left, the top, the right and the foot. `whole` is 1
// where a region shows the image, which Polygons then packs by its box.
//
// `patch` is 1 for a ninepatch, which keeps its whitespace and does not turn. `split` is its left, its right, its top
// and its foot where `has_split` is 1, and `pad` is the same for its content
typedef struct
{
    char name[REDDO2D_CHAIN_BYTES];
    embed_i32 index;
    unsigned int width;
    unsigned int height;
    unsigned int covered;
    unsigned int meshed;
    unsigned int whole;
    float uvs[4];
    unsigned int patch;
    unsigned int has_split;
    embed_i32 split[4];
    unsigned int has_pad;
    embed_i32 pad[4];
} Reddo2dAtlasImage;

// a group of images: its settings, its first image and the count of its images
typedef struct
{
    const Reddo2dPackSettings *settings_read;
    unsigned int first;
    unsigned int count;
} Reddo2dAtlasGroup;

// The image `at` drawn at `scale` over the whole of `raster`, which is clear and has the scaled size. `way` is one of
// the values of `scaleResampling`. The colors carry their alpha. Each draw of one image gives the same pixels. The
// answer is REDDO2D_READ, or a refusal, which ends the pack
typedef unsigned int (*Reddo2dAtlasDraw)(void *context, unsigned int at, float scale, unsigned int way, Raster *raster);

// The images `images_read` of the groups `groups_read` packed, and each page and each atlas written into the folder
// `out`, which is there. The atlas has the name `name`. `settings_read` gives the extension and the form of the atlas.
// With Polygons, an image that only meshes show takes the triangles of `triangles_read`, in the order of the images.
//
// The cells come from `owner` on the temporary tier and the movable tier, and go back before the call returns. The
// answer is REDDO2D_READ, a refusal of a draw or of the pack (texture_pack.h), or one of these:
// - REDDO2D_RANGE for a scale outside of 0.001 to 100.
// - REDDO2D_TEXT_LONG for a path past REDDO2D_ART_PATH, and REDDO2D_UNWRITTEN for a file that does not write.
// - REDDO2D_NO_CELL.
// The place of the image of a refusal goes into `refused_out`, REDDO2D_NONE for a refusal of no image
unsigned int reddo2d_atlas_packed(const Reddo2dAtlasPackCfg *args);

struct Reddo2dAtlasPackCfg
{
    const Reddo2dPackSettings *settings_read;
    const Reddo2dAtlasImage *images_read;
    unsigned int count;
    const Reddo2dAtlasGroup *groups_read;
    unsigned int groups;
    const Reddo2dTextureTriangle *triangles_read;
    unsigned int triangles;
    const char *out;
    const char *name;
    Reddo2dAtlasDraw draw;
    void *context;
    unsigned int *refused_out;
    const CellOwner *owner;
};

typedef struct
{
    unsigned int (*packed)(const Reddo2dAtlasPackCfg *args);
} Reddo2dAtlasPackNs;
EMBED_TABLE_LAYOUT(Reddo2dAtlasPackNs, packed);
EMBED_TABLE_STORAGE Reddo2dAtlasPackNs reddo2d_atlas_pack EMBED_UNUSED = {
    .packed = reddo2d_atlas_packed,
};

#endif

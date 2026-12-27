// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// atlas_unpack.h: the texture unpacker of Spine. Each region of an atlas becomes a PNG file of its own, with no turn
// and with its whitespace back. The name of the region is the path of the file. A region with an index has the index
// after a `_`. A region with a split is a ninepatch, with the end `.9` and its lines (atlas_unpack.c)
#ifndef REDDO2D_ATLAS_UNPACK_H
#define REDDO2D_ATLAS_UNPACK_H
#include "embed_dispatch_layout.h"
#include "locus_carcerum/locus_carcerum.h"
#include "reddo2d.h"
#include "sheet.h"

typedef struct Reddo2dAtlasUnpackCfg Reddo2dAtlasUnpackCfg;

// The images of the atlas at `path` written into the folder `out`, which the call makes. The pages are in the folder
// `pages`, or beside the atlas where `pages` is EMBED_NULL. The colors of a page with `pma: true` go back to straight
// ones, and so do those of each page where `straight` is 1. The count of the images goes into `count_out`.
//
// An atlas by Polygons has parts of other images in the box of an image. The skeletons `projects_read` give the meshes
// of the images. The pixels outside the triangles of an image that only meshes show are then clear. `sheet` is the room
// for the read of a skeleton, and it can be EMBED_NULL with no skeleton.
//
// The cells come from `owner` on the temporary tier and the movable tier, and go back before the call returns.
//
// The answer is REDDO2D_READ or a refusal. It is that of the read of the atlas (atlas.h), of a page (image_file.h) or
// of a skeleton (sheet.h), or one of these:
// - REDDO2D_NAME_UNKNOWN for an atlas that does not open.
// - REDDO2D_UNKNOWN for a region whose name goes out of the folder, such as `../a`.
// - REDDO2D_RANGE for a region past its page or past its image, or with a turn that is not a quarter.
// - REDDO2D_TEXT_LONG for a path past REDDO2D_ART_PATH, and REDDO2D_UNWRITTEN for a file that does not write.
// - REDDO2D_NO_CELL.
// The path of the file of a refusal goes into `refused_out`, of REDDO2D_ART_PATH bytes, and a line of the atlas into
// `line_out`, 0 for none
unsigned int reddo2d_atlas_unpacked(const Reddo2dAtlasUnpackCfg *args);

struct Reddo2dAtlasUnpackCfg
{
    const char *path;
    const char *pages;
    const char *out;
    unsigned int straight;
    const char *const *projects_read;
    unsigned int projects;
    Reddo2dSheet *sheet;
    unsigned int *count_out;
    char *refused_out;
    unsigned int *line_out;
    const CellOwner *owner;
};

typedef struct
{
    unsigned int (*unpacked)(const Reddo2dAtlasUnpackCfg *args);
} Reddo2dAtlasUnpackNs;
EMBED_TABLE_LAYOUT(Reddo2dAtlasUnpackNs, unpacked);
EMBED_TABLE_STORAGE Reddo2dAtlasUnpackNs reddo2d_atlas_unpack EMBED_UNUSED = {
    .unpacked = reddo2d_atlas_unpacked,
};

#endif

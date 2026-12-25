// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_packer.h: the work of the Texture Packer and the Texture Unpacker of r2d. The calls hold no state. The
// worker of the dialogs makes them (skeleton_exporter.c), and so does the word `pack` (r2d_pack.c, skeleton_packer.c)
#ifndef R2D_SKELETON_PACKER_H
#define R2D_SKELETON_PACKER_H
#include "../../../includes/reddo/reddo2d/export.h"
#include "../../../includes/reddo/reddo2d/pack_settings.h"

typedef struct R2dSkeletonPackerCfg R2dSkeletonPackerCfg;

// The settings of the file at `path` put over `packer`. The answer is REDDO2D_READ, or a refusal at the line in
// `line_out`
unsigned int r2d_skeleton_packer_loaded(const R2dSkeletonPackerCfg *args);
// The images of the folder `path` packed into the atlas `name` in the folder `out`, which the call makes. The meshes of
// the `projects` skeletons at `projects_read` give the boxes of their images. The answer is REDDO2D_READ or a refusal.
// The path of the refusal goes into `refused_out`, of REDDO2D_ART_PATH bytes, and its line into `line_out`
unsigned int r2d_skeleton_packer_packed(const R2dSkeletonPackerCfg *args);
// The images of the atlas at `path` written into the folder `out`, with straight colors where `straight` is 1. The
// meshes of the skeletons say which pixels of an image from Polygons stay. The answer and its refusal are those of the
// pack
unsigned int r2d_skeleton_packer_unpacked(const R2dSkeletonPackerCfg *args);

struct R2dSkeletonPackerCfg
{
    const char *path;
    const char *pages;
    const char *out;
    const char *name;
    Reddo2dPackSettings *packer;
    const Reddo2dPackSettings *packer_read;
    const char *const *projects_read;
    unsigned int projects;
    unsigned int straight;
    Reddo2dSheet *sheet;
    char *refused_out;
    unsigned int *line_out;
    const CellOwner *owner;
};

typedef struct
{
    unsigned int (*loaded)(const R2dSkeletonPackerCfg *args);
    unsigned int (*packed)(const R2dSkeletonPackerCfg *args);
    unsigned int (*unpacked)(const R2dSkeletonPackerCfg *args);
} R2dSkeletonPackerNs;
EMBED_TABLE_LAYOUT(R2dSkeletonPackerNs, loaded, packed, unpacked);
EMBED_TABLE_STORAGE R2dSkeletonPackerNs r2d_skeleton_packer EMBED_UNUSED = {
    .loaded = r2d_skeleton_packer_loaded,
    .packed = r2d_skeleton_packer_packed,
    .unpacked = r2d_skeleton_packer_unpacked,
};

#endif

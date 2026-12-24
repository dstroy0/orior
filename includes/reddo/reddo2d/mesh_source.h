// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// mesh_source.h: the mesh behind a linked mesh, and the hull of each. Each call reads what its caller gives and holds
// no state (mesh_source.c)
#ifndef REDDO2D_MESH_SOURCE_H
#define REDDO2D_MESH_SOURCE_H

#include "skeleton.h"

typedef struct Reddo2dMeshSourceCfg Reddo2dMeshSourceCfg;

// the attachment that has the vertices of the attachment `attachment`: the parent of a linked mesh, else itself
const Reddo2dAttachment *reddo2d_mesh_source_of(const Reddo2dMeshSourceCfg *args);
// the count of the vertices of the hull of a mesh or a linked mesh, 0 for another attachment and for a mesh with none
unsigned int reddo2d_mesh_source_hull(const Reddo2dMeshSourceCfg *args);
// 1 where the attachment is a linked mesh, or has a linked mesh
int reddo2d_mesh_source_shared(const Reddo2dMeshSourceCfg *args);

struct Reddo2dMeshSourceCfg
{
    const Reddo2dSkeleton *skeleton_read;
    unsigned int attachment;
};

typedef struct
{
    const Reddo2dAttachment *(*of)(const Reddo2dMeshSourceCfg *args);
    unsigned int (*hull)(const Reddo2dMeshSourceCfg *args);
    int (*shared)(const Reddo2dMeshSourceCfg *args);
} Reddo2dMeshSourceNs;
EMBED_TABLE_LAYOUT(Reddo2dMeshSourceNs, of, hull, shared);
EMBED_TABLE_STORAGE Reddo2dMeshSourceNs reddo2d_mesh_source EMBED_UNUSED = {
    .of = reddo2d_mesh_source_of,
    .hull = reddo2d_mesh_source_hull,
    .shared = reddo2d_mesh_source_shared,
};

#endif

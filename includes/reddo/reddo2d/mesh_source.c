// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// mesh_source.c: the mesh behind a linked mesh, and the hull of each
#include "mesh_source.h"

const Reddo2dAttachment *reddo2d_mesh_source_of(const Reddo2dMeshSourceCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dAttachment *const own = &skeleton->attachments[args->attachment];
    const int linked = (own->type == REDDO2D_ATTACHMENT_LINKEDMESH) && (own->parent < skeleton->count.attachments);
    return linked ? &skeleton->attachments[own->parent] : own;
}

unsigned int reddo2d_mesh_source_hull(const Reddo2dMeshSourceCfg *args)
{
    const Reddo2dAttachment *const mesh = reddo2d_mesh_source_of(args);
    // the read keeps the count of a hull a whole number from 0 that is not past the count of the vertices
    return (mesh->type == REDDO2D_ATTACHMENT_MESH) ? (unsigned int)mesh->value[REDDO2D_ATTACHMENT_HULL] : 0u;
}

int reddo2d_mesh_source_shared(const Reddo2dMeshSourceCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    int shared = skeleton->attachments[args->attachment].type == REDDO2D_ATTACHMENT_LINKEDMESH;
    for (unsigned int each = 0u; !shared && (each < skeleton->count.attachments); each += 1u)
    {
        const Reddo2dAttachment *const one = &skeleton->attachments[each];
        shared = (one->type == REDDO2D_ATTACHMENT_LINKEDMESH) && (one->parent == args->attachment);
    }
    return shared;
}

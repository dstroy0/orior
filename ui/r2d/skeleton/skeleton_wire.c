// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_wire.c: the edges of the meshes that the viewport draws
#include "skeleton_wire.h"

#include "../../../includes/reddo/reddo2d/mesh_source.h"

// the `count` places of vertices from the number `first` of the skeleton, kept in the room of the wires
static const unsigned int *wire_places_kept(const R2dSkeletonWireCfg *args, unsigned int first, unsigned int count)
{
    unsigned int *const kept = &args->wires_out->place[args->wires_out->places];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // the read keeps each place of a vertex a whole number that is not past the count of the vertices
        kept[at] = (unsigned int)args->skeleton_read->numbers[first + at];
    }
    args->wires_out->places += count;
    return kept;
}

void r2d_skeleton_wire_kept(const R2dSkeletonWireCfg *args)
{
    R2dSkeletonWires *const wires = args->wires_out;
    const Reddo2dAttachment *const own = &args->skeleton_read->attachments[args->attachment];
    const Reddo2dMeshSourceCfg source = {.skeleton_read = args->skeleton_read, .attachment = args->attachment};
    const Reddo2dAttachment *const mesh = reddo2d_mesh_source.of(&source);
    const unsigned int room = R2D_SKELETON_WIRE_PLACES - wires->places;
    if ((mesh->type != REDDO2D_ATTACHMENT_MESH) || (wires->count == R2D_SKELETON_WIRES) || (mesh->triangles > room) ||
        (mesh->edges > (room - mesh->triangles)))
    {
        return;
    }
    const unsigned int hull = reddo2d_mesh_source.hull(&source);
    const unsigned int *const triangle = wire_places_kept(args, mesh->first_triangle, mesh->triangles);
    const unsigned int *const edge = wire_places_kept(args, mesh->first_edge, mesh->edges);
    wires->wires[wires->count] =
        (R2dSkeletonWire){.attachment = args->attachment,
                          .wireframe = (own->value[REDDO2D_ATTACHMENT_WIREFRAME] != 0.0) ? 1u : 0u,
                          .shared = reddo2d_mesh_source.shared(&source) ? 1u : 0u,
                          .vertices = mesh->vertices,
                          .hull = (hull != 0u) ? hull : mesh->vertices,
                          .edge = edge,
                          .edges = mesh->edges / 2u,
                          .triangle = triangle,
                          .triangles = mesh->triangles / 3u};
    wires->count += 1u;
}

unsigned int r2d_skeleton_wire_shared(const R2dSkeletonWireCfg *args)
{
    unsigned int shared = 0u;
    for (unsigned int at = 0u; at < args->wires_read->count; at += 1u)
    {
        const R2dSkeletonWire *const wire = &args->wires_read->wires[at];
        shared |= (wire->attachment == args->attachment) ? wire->shared : 0u;
    }
    return shared;
}

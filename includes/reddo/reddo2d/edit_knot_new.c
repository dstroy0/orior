// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_knot_new.c: the New tool of the edit mode of a path in Spine. Each press puts a knot after the last knot, with
// its two handles on the knot. A drag from the press pulls the handle after the knot to the pointer, and the handle
// before it to the place across the knot. Thus the curve passes the knot smoothly.
//
// A new path has no weights. Its numbers are places in the axes of the bone of its `slot`, as Spine keeps the vertices
// of a path with no weights.
//
// On a polygon, each press puts one vertex after the last, and a drag moves a vertex to the pointer
#include "edit_internal.h"

#include "memoria_operor/memoria_operor.h"

int reddo2d_edit_knot_appended(const Reddo2dEditCfg *args)
{
    const Reddo2dEditVertices *const from = args->vertices_read;
    Reddo2dEditVertices *const to = args->vertices_out;
    const Reddo2dPose *const pose = args->pose_read;
    // a knot of a path has its two handles, and a vertex of a polygon stands alone
    const unsigned int added = (from->type == REDDO2D_ATTACHMENT_PATH) ? 3u : 1u;
    if ((from->weighted != 0u) || ((from->vertices + added) > REDDO2D_EDIT_VERTICES))
    {
        return 0;
    }
    if (to != from)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = to, .src = from, .bytes = EMBED_SIZEOF(Reddo2dEditVertices));
    }
    const Reddo2dPoseBone *const bone = &pose->bones[pose->skeleton->slots[to->slot].bone];
    for (unsigned int each = 0u; each < added; each += 1u)
    {
        const unsigned int vertex = to->vertices;
        // a vertex at the origin of the bone has the numbers 0 and 0, and then moves to the place
        to->number[2u * vertex] = 0.0f;
        to->number[(2u * vertex) + 1u] = 0.0f;
        to->world[2u * vertex] = bone->world_x;
        to->world[(2u * vertex) + 1u] = bone->world_y;
        edit_vertex_shifted(to, pose, vertex, 2u * vertex, 0u, args->x, args->y);
        to->vertices += 1u;
        to->numbers += 2u;
    }
    return 1;
}

int reddo2d_edit_knot_pulled(const Reddo2dEditCfg *args)
{
    const Reddo2dEditVertices *const from = args->vertices_read;
    Reddo2dEditVertices *const to = args->vertices_out;
    const unsigned int knot = args->vertex;
    const int path = from->type == REDDO2D_ATTACHMENT_PATH;
    const int held = path ? (((knot % 3u) == 1u) && ((knot + 1u) < from->vertices)) : (knot < from->vertices);
    if ((from->weighted != 0u) || !held)
    {
        return 0;
    }
    if (to != from)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = to, .src = from, .bytes = EMBED_SIZEOF(Reddo2dEditVertices));
    }
    if (!path)
    {
        edit_vertex_shifted(to, args->pose_read, knot, 2u * knot, 0u, args->x, args->y);
        return 1;
    }
    const float knot_x = to->world[2u * knot];
    const float knot_y = to->world[(2u * knot) + 1u];
    const unsigned int before = knot - 1u;
    const unsigned int after = knot + 1u;
    edit_vertex_shifted(to, args->pose_read, after, 2u * after, 0u, args->x, args->y);
    edit_vertex_shifted(to, args->pose_read, before, 2u * before, 0u, (2.0f * knot_x) - args->x,
                        (2.0f * knot_y) - args->y);
    return 1;
}

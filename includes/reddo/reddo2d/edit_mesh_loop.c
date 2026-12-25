// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_mesh_loop.c: the selection of an edge of a mesh, and the edge loop selection of Spine. An edge is one of the
// hull or a manual edge. A loop goes on from both ends of the edge, into the next edge that is nearest to a straight
// line. It ends where each next edge turns too far, or where it comes back to a vertex that it has
#include "edit_mesh_internal.h"

#include "../../base/arith/arith.h"

// the least cosine of the turn from an edge into the next edge of a loop, that of 45 degrees
#define LOOP_STRAIGHT 0.7071f

// the edge `at` of `mesh`, the hull first and then the manual edges, with its two vertices into `ends`
static void loop_edge(const Reddo2dEditMesh *mesh, unsigned int at, unsigned int *ends)
{
    const int hull = at < mesh->hull;
    const unsigned int manual = hull ? 0u : (at - mesh->hull);
    ends[0] = hull ? at : mesh->edge[2u * manual];
    ends[1] = hull ? (((at + 1u) == mesh->hull) ? 0u : (at + 1u)) : mesh->edge[(2u * manual) + 1u];
}

// The edge of `mesh_read` nearest the place of `args`, inside `grip` of it, or REDDO2D_NONE
static unsigned int loop_found(const Reddo2dEditCfg *args)
{
    const Reddo2dEditMesh *const mesh = args->mesh_read;
    float nearest = args->grip * args->grip;
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; at < (mesh->hull + mesh->edges); at += 1u)
    {
        unsigned int ends[2];
        float on[2];
        loop_edge(mesh, at, ends);
        const float far = edit_mesh_edge_near(mesh, ends[0], ends[1], args, on);
        found = (far <= nearest) ? at : found;
        nearest = (far <= nearest) ? far : nearest;
    }
    return found;
}

// The vertex after `tip` on the loop that comes from the vertex `from`, or REDDO2D_NONE where no edge goes on straight
static unsigned int loop_next(const Reddo2dEditMesh *mesh, unsigned int from, unsigned int tip)
{
    float start[2];
    float middle[2];
    edit_mesh_place(mesh, from, start);
    edit_mesh_place(mesh, tip, middle);
    const float move[2] = {middle[0] - start[0], middle[1] - start[1]};
    const float length = arith_root_f32((move[0] * move[0]) + (move[1] * move[1]));
    float straight = LOOP_STRAIGHT;
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; at < (mesh->hull + mesh->edges); at += 1u)
    {
        unsigned int ends[2];
        loop_edge(mesh, at, ends);
        const unsigned int other = (ends[0] == tip) ? ends[1] : ends[0];
        if (((ends[0] != tip) && (ends[1] != tip)) || (other == from))
        {
            continue;
        }
        float end[2];
        edit_mesh_place(mesh, other, end);
        const float next[2] = {end[0] - middle[0], end[1] - middle[1]};
        const float sides = length * arith_root_f32((next[0] * next[0]) + (next[1] * next[1]));
        // an edge with no length has no direction
        const float turn = (sides > 0.0f) ? (((move[0] * next[0]) + (move[1] * next[1])) / sides) : -1.0f;
        found = (turn >= straight) ? other : found;
        straight = (turn >= straight) ? turn : straight;
    }
    return found;
}

// the bit of the vertex `vertex` put in `picks`. 1 where it was not there
static int loop_put(unsigned long long *picks, unsigned int vertex)
{
    const unsigned long long bit = 1ULL << (vertex % 64u);
    const int fresh = (picks[vertex / 64u] & bit) == 0ULL;
    picks[vertex / 64u] |= bit;
    return fresh;
}

int reddo2d_edit_mesh_edge_picked(const Reddo2dEditCfg *args)
{
    const Reddo2dEditMesh *const mesh = args->mesh_read;
    const unsigned int edge = loop_found(args);
    if (edge == REDDO2D_NONE)
    {
        return 0;
    }
    unsigned int ends[2];
    loop_edge(mesh, edge, ends);
    unsigned long long loop[REDDO2D_EDIT_VERTEX_WORDS] = {0ULL};
    (void)loop_put(loop, ends[0]);
    (void)loop_put(loop, ends[1]);
    for (unsigned int side = 0u; ((args->options & REDDO2D_MESH_LOOP) != 0u) && (side < 2u); side += 1u)
    {
        unsigned int from = ends[1u - side];
        unsigned int tip = ends[side];
        unsigned int next = loop_next(mesh, from, tip);
        // each step takes a new vertex, and so the loop ends
        while ((next != REDDO2D_NONE) && loop_put(loop, next))
        {
            from = tip;
            tip = next;
            next = loop_next(mesh, from, tip);
        }
    }
    for (unsigned int word = 0u; word < REDDO2D_EDIT_VERTEX_WORDS; word += 1u)
    {
        args->picks_out[word] |= loop[word];
    }
    return 1;
}

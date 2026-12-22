// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_mesh_border.c: the gray lines of Edit Mesh. With Deformed on, a vertex stops at the side of the
// image, and the viewport does not show that side. While a drag holds a vertex near a side, the side shows as a gray
// line, as in Spine.
//
// The mesh can bend the image. Thus the line follows the triangle at the vertex, and it is exact at the vertex
#include "skeleton_editor_mesh_internal.h"

// the reach of a side of the image, in reaches of the press
#define MESH_BORDER_NEAR 4.0f

// The place `image` on the image in the frame through the first triangle of the mesh at the vertex `vertex` that has an
// area, into `place_out`. 1, or 0 where no triangle has one
static int border_placed(unsigned int vertex, const float *image, float *place_out)
{
    const Reddo2dEditMesh *const mesh = &g_skeleton_mesh.mesh;
    for (unsigned int at = 0u; at < mesh->triangles; at += 1u)
    {
        const unsigned int *const corner = &mesh->triangle[3u * at];
        if ((corner[0] != vertex) && (corner[1] != vertex) && (corner[2] != vertex))
        {
            continue;
        }
        float place[3][2];
        for (unsigned int each = 0u; each < 3u; each += 1u)
        {
            place[each][0] = mesh->uv[2u * corner[each]] * mesh->width;
            place[each][1] = mesh->uv[(2u * corner[each]) + 1u] * mesh->height;
        }
        float share[3];
        if (skeleton_editor_mesh_shares(place[0], place[1], place[2], image[0], image[1], share) == 0.0f)
        {
            continue;
        }
        for (unsigned int axis = 0u; axis < 2u; axis += 1u)
        {
            place_out[axis] = (share[0] * mesh->set.world[(2u * corner[0]) + axis]) +
                              (share[1] * mesh->set.world[(2u * corner[1]) + axis]) +
                              (share[2] * mesh->set.world[(2u * corner[2]) + axis]);
        }
        return 1;
    }
    return 0;
}

const float *skeleton_editor_mesh_borders(unsigned int *count_out)
{
    static float s_borders[4u * SKELETON_MESH_SIDES];
    const SkeletonMeshEdit *const edit = &g_skeleton_mesh;
    const Reddo2dEditMesh *const mesh = &edit->mesh;
    *count_out = 0u;
    if ((edit->drag != SKELETON_MESH_DRAG_MOVE) || skeleton_editor_mesh_flat())
    {
        return s_borders;
    }
    const float wide = mesh->width;
    const float high = mesh->height;
    // the two ends of the left, the right, the top and the bottom side on the image
    const float ends[SKELETON_MESH_SIDES][4] = {
        {0.0f, 0.0f, 0.0f, high}, {wide, 0.0f, wide, high}, {0.0f, 0.0f, wide, 0.0f}, {0.0f, high, wide, high}};
    for (unsigned int side = 0u; side < SKELETON_MESH_SIDES; side += 1u)
    {
        float nearest = edit->grip * MESH_BORDER_NEAR;
        unsigned int found = REDDO2D_NONE;
        for (unsigned int vertex = 0u; vertex < mesh->set.vertices; vertex += 1u)
        {
            const int picked = ((edit->picks[vertex / 64u] >> (vertex % 64u)) & 1ULL) != 0ULL;
            const float x = mesh->uv[2u * vertex] * wide;
            const float y = mesh->uv[(2u * vertex) + 1u] * high;
            const float ways[SKELETON_MESH_SIDES] = {x, wide - x, y, high - y};
            const int near = picked && (ways[side] <= nearest);
            found = near ? vertex : found;
            nearest = near ? ways[side] : nearest;
        }
        float *const line = &s_borders[4u * *count_out];
        if ((found != REDDO2D_NONE) && border_placed(found, &ends[side][0], &line[0]) &&
            border_placed(found, &ends[side][2], &line[2]))
        {
            *count_out += 1u;
        }
    }
    return s_borders;
}

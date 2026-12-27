// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_mesh_generate.c: New and Generate of the edit mode of a mesh in Spine. New takes the hull from places on the
// image. Both give a mesh with no weights, and its deform keys go.
//
// Generate makes a grid of a mesh that has the four corners alone, and a denser grid of a grid. The cells of the grid
// stay near squares. On each other mesh it keeps the vertices and the manual edges. It then puts new vertices one at a
// time, each in the middle of the largest triangle
#include "edit_mesh_internal.h"

#include "memoria_operor/memoria_operor.h"

// the part of a cell that a vertex of a grid can lie away from its place
#define GENERATE_NEAR 0.01f
// Generate on a mesh that is no grid adds one vertex for each GENERATE_SHARE triangles, and one more
#define GENERATE_SHARE 4u

// `mesh_out` of `args` with the image of `mesh_read` alone. Its vertices, its hull and its edges are empty
static Reddo2dEditMesh *generate_begun(const Reddo2dEditCfg *args)
{
    Reddo2dEditMesh *const to = args->mesh_out;
    edit_vertices_emptied(&to->set, &args->mesh_read->set);
    to->width = args->mesh_read->width;
    to->height = args->mesh_read->height;
    to->hull = 0u;
    to->edges = 0u;
    return to;
}

// a vertex with the UVs `u`, `v` after the vertices of `mesh`, which has room for it
static void generate_put(Reddo2dEditMesh *mesh, float u, float v)
{
    mesh->uv[2u * mesh->set.vertices] = u;
    mesh->uv[(2u * mesh->set.vertices) + 1u] = v;
    mesh->set.vertices += 1u;
}

int reddo2d_edit_mesh_drawn(const Reddo2dEditCfg *args)
{
    if (args->count > REDDO2D_EDIT_VERTICES)
    {
        return 0;
    }
    Reddo2dEditMesh *const to = generate_begun(args);
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        generate_put(to, arith_min_f32(arith_max_f32(args->places_read[2u * at] / to->width, 0.0f), 1.0f),
                     arith_min_f32(arith_max_f32(args->places_read[(2u * at) + 1u] / to->height, 0.0f), 1.0f));
    }
    to->hull = args->count;
    return edit_mesh_triangled(to) && edit_mesh_renewed(args, to);
}

// The count of the vertices of `mesh` on its top side where `axis` is 0, or on its left side where `axis` is 1
static unsigned int generate_side(const Reddo2dEditMesh *mesh, unsigned int axis)
{
    unsigned int count = 0u;
    for (unsigned int vertex = 0u; vertex < mesh->set.vertices; vertex += 1u)
    {
        count += (mesh->uv[(2u * vertex) + (1u - axis)] < (GENERATE_NEAR / (float)REDDO2D_EDIT_VERTICES)) ? 1u : 0u;
    }
    return count;
}

// The cells of the grid of `mesh` across and down into `cells`. 1, or 0 where the mesh is no grid. A mesh of the four
// corners is a grid of one cell
static int generate_grid_found(const Reddo2dEditMesh *mesh, unsigned int *cells)
{
    const unsigned int across = generate_side(mesh, 0u);
    const unsigned int down = generate_side(mesh, 1u);
    if ((across < 2u) || (down < 2u) || ((across * down) != mesh->set.vertices) || (mesh->edges != 0u))
    {
        return 0;
    }
    cells[0] = across - 1u;
    cells[1] = down - 1u;
    int grid = 1;
    for (unsigned int vertex = 0u; grid && (vertex < mesh->set.vertices); vertex += 1u)
    {
        for (unsigned int axis = 0u; axis < 2u; axis += 1u)
        {
            // a UV of the file can lie outside the image, and the test of the rest then refuses it. The count of the
            // cells is under REDDO2D_EDIT_VERTICES, and a float holds it whole
            const float place = mesh->uv[(2u * vertex) + axis] * (float)cells[axis];
            const float off = arith_abs_f32(place - arith_round_f32(place));
            grid = grid && (off < GENERATE_NEAR) && (place > -GENERATE_NEAR) &&
                   (place < ((float)cells[axis] + GENERATE_NEAR));
        }
    }
    return grid;
}

// The grid of `cells` across and down into `mesh`, the hull first from the top left. The caller holds the bound of the
// vertices
static void generate_grid_put(Reddo2dEditMesh *mesh, const unsigned int *cells)
{
    const float across = (float)cells[0];
    const float down = (float)cells[1];
    for (unsigned int at = 0u; at < cells[0]; at += 1u)
    {
        generate_put(mesh, (float)at / across, 0.0f);
    }
    for (unsigned int at = 0u; at < cells[1]; at += 1u)
    {
        generate_put(mesh, 1.0f, (float)at / down);
    }
    for (unsigned int at = cells[0]; at > 0u; at -= 1u)
    {
        generate_put(mesh, (float)at / across, 1.0f);
    }
    for (unsigned int at = cells[1]; at > 0u; at -= 1u)
    {
        generate_put(mesh, 0.0f, (float)at / down);
    }
    mesh->hull = mesh->set.vertices;
    for (unsigned int row = 1u; row < cells[1]; row += 1u)
    {
        for (unsigned int column = 1u; column < cells[0]; column += 1u)
        {
            generate_put(mesh, (float)column / across, (float)row / down);
        }
    }
}

// a vertex in the middle of the largest triangle of `mesh`, which has room for it. 1, or 0 where it gives no triangles
static int generate_largest_split(Reddo2dEditMesh *mesh)
{
    float largest = -1.0f;
    float middle[2] = {0.0f, 0.0f};
    for (unsigned int at = 0u; at < mesh->triangles; at += 1u)
    {
        const float *const one = &mesh->uv[2u * mesh->triangle[3u * at]];
        const float *const two = &mesh->uv[2u * mesh->triangle[(3u * at) + 1u]];
        const float *const three = &mesh->uv[2u * mesh->triangle[(3u * at) + 2u]];
        const float area =
            arith_abs_f32(((two[0] - one[0]) * (three[1] - one[1])) - ((two[1] - one[1]) * (three[0] - one[0])));
        const int larger = area > largest;
        largest = larger ? area : largest;
        middle[0] = larger ? ((one[0] + two[0] + three[0]) / 3.0f) : middle[0];
        middle[1] = larger ? ((one[1] + two[1] + three[1]) / 3.0f) : middle[1];
    }
    generate_put(mesh, middle[0], middle[1]);
    return edit_mesh_triangled(mesh);
}

int reddo2d_edit_mesh_generated(const Reddo2dEditCfg *args)
{
    const Reddo2dEditMesh *const from = args->mesh_read;
    Reddo2dEditMesh *const to = args->mesh_out;
    unsigned int cells[2] = {0u, 0u};
    if (generate_grid_found(from, cells))
    {
        const unsigned int longer = (from->width >= from->height) ? 0u : 1u;
        const float ratio = arith_min_f32(from->width, from->height) / arith_max_f32(from->width, from->height);
        cells[longer] += 1u;
        // the count of the cells of the shorter side is not above that of the longer side, and a grid keeps each line
        const unsigned int shorter = (unsigned int)arith_round_f32((float)cells[longer] * ratio);
        cells[1u - longer] = (shorter > cells[1u - longer]) ? shorter : cells[1u - longer];
        if (((cells[0] + 1u) * (cells[1] + 1u)) > REDDO2D_EDIT_VERTICES)
        {
            return 0;
        }
        generate_grid_put(generate_begun(args), cells);
        return edit_mesh_triangled(to) && edit_mesh_renewed(args, to);
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = to, .src = from, .bytes = EMBED_SIZEOF(Reddo2dEditMesh));
    const unsigned int added = 1u + (from->triangles / GENERATE_SHARE);
    int put = ((from->set.vertices + added) <= REDDO2D_EDIT_VERTICES) && edit_mesh_triangled(to);
    for (unsigned int at = 0u; put && (at < added); at += 1u)
    {
        put = generate_largest_split(to);
    }
    return put && edit_mesh_renewed(args, to);
}

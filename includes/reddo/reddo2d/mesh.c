// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// mesh.c: the triangulation of a mesh. The hull gives its ears one at a time, and an ear with another vertex on it
// waits. Each inner vertex then splits the triangle or the edge that it lies on.
//
// A manual edge flips the edges that cross it until none does (Sloan). Last, each edge that is not manual flips where
// the circle round a triangle holds the vertex across the edge (Lawson).
//
// The places are floats, and each difference and each product of the side test is whole in a double. Thus three
// vertices in line give 0
#include "mesh.h"

// the share of the size of the circle test that counts as 0, far above the rounds of a double
#define MESH_ROUND 1.0e-12

// A triangle: its vertices, the triangle across each edge, and a bit for each manual edge. The edge `at` goes from the
// vertex `at` to the next, and REDDO2D_NONE is no triangle
typedef struct
{
    unsigned int vertex[3];
    unsigned int across[3];
    unsigned int manual;
} MeshTriangle;

// the places of the vertices, the sign of the turn of the hull, and the triangles
typedef struct
{
    const float *places;
    unsigned int vertices;
    double sign;
    unsigned int count;
    MeshTriangle triangle[REDDO2D_MESH_TRIANGLES];
} Mesh;

// The side of the line from `from` to `to` that `other` lies on: above 0 inside the turn of the hull, and 0 on the line
static double mesh_side(const Mesh *mesh, unsigned int from, unsigned int to, unsigned int other)
{
    const float *const places = mesh->places;
    const double from_x = (double)places[2u * from];
    const double from_y = (double)places[(2u * from) + 1u];
    const double to_x = (double)places[2u * to] - from_x;
    const double to_y = (double)places[(2u * to) + 1u] - from_y;
    const double other_x = (double)places[2u * other] - from_x;
    const double other_y = (double)places[(2u * other) + 1u] - from_y;
    return ((to_x * other_y) - (to_y * other_x)) * mesh->sign;
}

// the next place round a triangle after `at`
static unsigned int mesh_after(unsigned int at)
{
    return (at == 2u) ? 0u : (at + 1u);
}

// 1 where `other` lies in the triangle `one`, `two`, `three` or on an edge of it
static int mesh_holds(const Mesh *mesh, unsigned int one, unsigned int two, unsigned int three, unsigned int other)
{
    return (mesh_side(mesh, one, two, other) >= 0.0) && (mesh_side(mesh, two, three, other) >= 0.0) &&
           (mesh_side(mesh, three, one, other) >= 0.0);
}

// The hull cut into triangles, one ear at a time. 1, or 0 where the rest of the hull has no ear
static int mesh_hull_cut(Mesh *mesh, unsigned int hull)
{
    unsigned int ring[REDDO2D_MESH_VERTICES];
    for (unsigned int at = 0u; at < hull; at += 1u)
    {
        ring[at] = at;
    }
    unsigned int left = hull;
    while (left > 2u)
    {
        unsigned int found = left;
        for (unsigned int at = 0u; (found == left) && (at < left); at += 1u)
        {
            const unsigned int before = ring[(at == 0u) ? (left - 1u) : (at - 1u)];
            const unsigned int after = ring[(at == (left - 1u)) ? 0u : (at + 1u)];
            int ear = mesh_side(mesh, before, ring[at], after) > 0.0;
            for (unsigned int each = 0u; ear && (each < left); each += 1u)
            {
                const unsigned int other = ring[each];
                const int own = (other == before) || (other == ring[at]) || (other == after);
                ear = own || !mesh_holds(mesh, before, ring[at], after, other);
            }
            if (ear)
            {
                mesh->triangle[mesh->count] = (MeshTriangle){.vertex = {before, ring[at], after},
                                                             .across = {REDDO2D_NONE, REDDO2D_NONE, REDDO2D_NONE}};
                mesh->count += 1u;
                found = at;
            }
        }
        if (found == left)
        {
            return 0;
        }
        left -= 1u;
        for (unsigned int at = found; at < left; at += 1u)
        {
            ring[at] = ring[at + 1u];
        }
    }
    return 1;
}

// The edge from `from` to `to` found among the triangles, its triangle into `triangle_out`. The answer is the place of
// the edge in the triangle, or 3 for none
static unsigned int mesh_edge_found(const Mesh *mesh, unsigned int from, unsigned int to, unsigned int *triangle_out)
{
    unsigned int found = 3u;
    for (unsigned int at = 0u; (found == 3u) && (at < mesh->count); at += 1u)
    {
        const unsigned int *const vertex = mesh->triangle[at].vertex;
        for (unsigned int edge = 0u; edge < 3u; edge += 1u)
        {
            const int same = (vertex[edge] == from) && (vertex[mesh_after(edge)] == to);
            found = same ? edge : found;
            *triangle_out = same ? at : *triangle_out;
        }
    }
    return found;
}

// each triangle of the cut hull linked to the triangle across each of its edges
static void mesh_linked(Mesh *mesh)
{
    for (unsigned int at = 0u; at < mesh->count; at += 1u)
    {
        MeshTriangle *const triangle = &mesh->triangle[at];
        for (unsigned int edge = 0u; edge < 3u; edge += 1u)
        {
            unsigned int other = REDDO2D_NONE;
            const unsigned int found =
                mesh_edge_found(mesh, triangle->vertex[mesh_after(edge)], triangle->vertex[edge], &other);
            triangle->across[edge] = (found != 3u) ? other : REDDO2D_NONE;
        }
    }
}

// the triangle `at` with `now` across the edge that had `before` across it
static void mesh_relinked(Mesh *mesh, unsigned int at, unsigned int before, unsigned int now)
{
    for (unsigned int edge = 0u; (at != REDDO2D_NONE) && (edge < 3u); edge += 1u)
    {
        unsigned int *const across = &mesh->triangle[at].across[edge];
        *across = (*across == before) ? now : *across;
    }
}

// the place in the triangle `at` of the edge that begins at `vertex`
static unsigned int mesh_edge_from(const Mesh *mesh, unsigned int at, unsigned int vertex)
{
    const unsigned int *const held = mesh->triangle[at].vertex;
    return (held[0] == vertex) ? 0u : ((held[1] == vertex) ? 1u : 2u);
}

// The edge `edge` of the triangle `at` flipped to join the two vertices across it. The caller holds that the edge has a
// triangle on each side and that the four vertices are convex
static void mesh_flipped(Mesh *mesh, unsigned int at, unsigned int edge)
{
    const MeshTriangle one = mesh->triangle[at];
    const unsigned int other = one.across[edge];
    const MeshTriangle two = mesh->triangle[other];
    const unsigned int next = mesh_after(edge);
    const unsigned int last = mesh_after(next);
    const unsigned int back = mesh_edge_from(mesh, other, one.vertex[next]);
    const unsigned int back_next = mesh_after(back);
    const unsigned int back_last = mesh_after(back_next);
    const unsigned int apex = one.vertex[last];
    const unsigned int far = two.vertex[back_last];
    mesh->triangle[at] =
        (MeshTriangle){.vertex = {one.vertex[edge], far, apex},
                       .across = {two.across[back_next], other, one.across[last]},
                       .manual = ((two.manual >> back_next) & 1u) | (((one.manual >> last) & 1u) << 2u)};
    mesh->triangle[other] =
        (MeshTriangle){.vertex = {far, one.vertex[next], apex},
                       .across = {two.across[back_last], one.across[next], at},
                       .manual = ((two.manual >> back_last) & 1u) | (((one.manual >> next) & 1u) << 1u)};
    mesh_relinked(mesh, two.across[back_next], other, at);
    mesh_relinked(mesh, one.across[next], at, other);
}

// the inner vertex `vertex` put inside the triangle `at`, which becomes three triangles
static void mesh_triangle_split(Mesh *mesh, unsigned int at, unsigned int vertex)
{
    const MeshTriangle whole = mesh->triangle[at];
    const unsigned int second = mesh->count;
    const unsigned int third = second + 1u;
    mesh->triangle[at] = (MeshTriangle){.vertex = {whole.vertex[0], whole.vertex[1], vertex},
                                        .across = {whole.across[0], second, third}};
    mesh->triangle[second] =
        (MeshTriangle){.vertex = {whole.vertex[1], whole.vertex[2], vertex}, .across = {whole.across[1], third, at}};
    mesh->triangle[third] =
        (MeshTriangle){.vertex = {whole.vertex[2], whole.vertex[0], vertex}, .across = {whole.across[2], at, second}};
    mesh->count += 2u;
    mesh_relinked(mesh, whole.across[1], at, second);
    mesh_relinked(mesh, whole.across[2], at, third);
}

// The inner vertex `vertex` put on the edge `edge` of the triangle `at`. The triangle and the one across the edge
// become two each
static void mesh_edge_split(Mesh *mesh, unsigned int at, unsigned int edge, unsigned int vertex)
{
    const MeshTriangle one = mesh->triangle[at];
    const unsigned int other = one.across[edge];
    const unsigned int next = mesh_after(edge);
    const unsigned int last = mesh_after(next);
    const unsigned int second = mesh->count;
    const unsigned int third = second + 1u;
    const int inner = other != REDDO2D_NONE;
    mesh->triangle[at] = (MeshTriangle){.vertex = {one.vertex[edge], vertex, one.vertex[last]},
                                        .across = {inner ? third : REDDO2D_NONE, second, one.across[last]}};
    mesh->triangle[second] =
        (MeshTriangle){.vertex = {vertex, one.vertex[next], one.vertex[last]}, .across = {other, one.across[next], at}};
    mesh->count += 1u;
    mesh_relinked(mesh, one.across[next], at, second);
    if (!inner)
    {
        return;
    }
    const MeshTriangle two = mesh->triangle[other];
    const unsigned int back = mesh_edge_from(mesh, other, one.vertex[next]);
    const unsigned int back_next = mesh_after(back);
    const unsigned int back_last = mesh_after(back_next);
    mesh->triangle[other] = (MeshTriangle){.vertex = {two.vertex[back], vertex, two.vertex[back_last]},
                                           .across = {second, third, two.across[back_last]}};
    mesh->triangle[third] = (MeshTriangle){.vertex = {vertex, two.vertex[back_next], two.vertex[back_last]},
                                           .across = {at, two.across[back_next], other}};
    mesh->count += 1u;
    mesh_relinked(mesh, two.across[back_next], other, third);
}

// The inner vertex `vertex` put into the triangles. 1, or 0 where it lies outside them or on a vertex
static int mesh_vertex_put(Mesh *mesh, unsigned int vertex)
{
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; (found == REDDO2D_NONE) && (at < mesh->count); at += 1u)
    {
        const unsigned int *const held = mesh->triangle[at].vertex;
        found = mesh_holds(mesh, held[0], held[1], held[2], vertex) ? at : found;
    }
    if (found == REDDO2D_NONE)
    {
        return 0;
    }
    const unsigned int *const held = mesh->triangle[found].vertex;
    unsigned int on = 0u;
    unsigned int edge = 0u;
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        const int lies = mesh_side(mesh, held[at], held[mesh_after(at)], vertex) == 0.0;
        on += lies ? 1u : 0u;
        edge = lies ? at : edge;
    }
    if (on > 1u)
    {
        // a place on two edges is a vertex of the triangle
        return 0;
    }
    if (on == 1u)
    {
        mesh_edge_split(mesh, found, edge, vertex);
        return 1;
    }
    mesh_triangle_split(mesh, found, vertex);
    return 1;
}

// 1 where the edge `edge` of the triangle `at` can flip: it has a triangle across it, it is not manual, and the four
// vertices are convex
static int mesh_flips(const Mesh *mesh, unsigned int at, unsigned int edge)
{
    const MeshTriangle *const one = &mesh->triangle[at];
    const unsigned int other = one->across[edge];
    if ((other == REDDO2D_NONE) || (((one->manual >> edge) & 1u) != 0u))
    {
        return 0;
    }
    const unsigned int from = one->vertex[edge];
    const unsigned int to = one->vertex[mesh_after(edge)];
    const unsigned int apex = one->vertex[mesh_after(mesh_after(edge))];
    const unsigned int back = mesh_edge_from(mesh, other, to);
    const unsigned int far = mesh->triangle[other].vertex[mesh_after(mesh_after(back))];
    return (mesh_side(mesh, from, far, apex) > 0.0) && (mesh_side(mesh, far, to, apex) > 0.0);
}

// 1 where the segments `one` to `two` and `three` to `four` cross at a place inside both
static int mesh_crosses(const Mesh *mesh, unsigned int one, unsigned int two, unsigned int three, unsigned int four)
{
    const double left = mesh_side(mesh, one, two, three);
    const double right = mesh_side(mesh, one, two, four);
    const double under = mesh_side(mesh, three, four, one);
    const double over = mesh_side(mesh, three, four, two);
    return (((left > 0.0) && (right < 0.0)) || ((left < 0.0) && (right > 0.0))) &&
           (((under > 0.0) && (over < 0.0)) || ((under < 0.0) && (over > 0.0)));
}

// The count of the edges that cross the segment `from` to `to`. One of them that can flip goes into `triangle_out` and
// `edge_out`. The answer is REDDO2D_NONE where the hull or a manual edge crosses it
static unsigned int mesh_crossed(const Mesh *mesh, unsigned int from, unsigned int to, unsigned int skipped,
                                 unsigned int *triangle_out, unsigned int *edge_out)
{
    unsigned int crossed = 0u;
    unsigned int passed = 0u;
    *triangle_out = REDDO2D_NONE;
    for (unsigned int at = 0u; at < mesh->count; at += 1u)
    {
        const MeshTriangle *const triangle = &mesh->triangle[at];
        for (unsigned int edge = 0u; edge < 3u; edge += 1u)
        {
            const unsigned int across = triangle->across[edge];
            // an inner edge counts once, from the triangle before the one across it
            if (((across != REDDO2D_NONE) && (across < at)) ||
                !mesh_crosses(mesh, from, to, triangle->vertex[edge], triangle->vertex[mesh_after(edge)]))
            {
                continue;
            }
            if ((across == REDDO2D_NONE) || (((triangle->manual >> edge) & 1u) != 0u))
            {
                return REDDO2D_NONE;
            }
            crossed += 1u;
            if (mesh_flips(mesh, at, edge))
            {
                const int taken = (passed == skipped) || (*triangle_out == REDDO2D_NONE);
                *triangle_out = taken ? at : *triangle_out;
                *edge_out = taken ? edge : *edge_out;
                passed += 1u;
            }
        }
    }
    return crossed;
}

// The manual edge `from` to `to`, with no vertex between its ends, put into the triangles
static void mesh_segment_put(Mesh *mesh, unsigned int from, unsigned int to)
{
    // A flip can keep the count of the edges that cross, and the next flip then takes another edge. The square of the
    // vertices bounds the flips
    const unsigned int most = mesh->vertices * mesh->vertices;
    unsigned int triangle = REDDO2D_NONE;
    unsigned int edge = 0u;
    unsigned int crossed = mesh_crossed(mesh, from, to, 0u, &triangle, &edge);
    for (unsigned int flips = 0u; (crossed != 0u) && (crossed != REDDO2D_NONE) && (flips < most); flips += 1u)
    {
        if (triangle == REDDO2D_NONE)
        {
            return;
        }
        mesh_flipped(mesh, triangle, edge);
        const unsigned int left = mesh_crossed(mesh, from, to, 0u, &triangle, &edge);
        if (left >= crossed)
        {
            (void)mesh_crossed(mesh, from, to, (flips + 1u) % left, &triangle, &edge);
        }
        crossed = left;
    }
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        const unsigned int found = mesh_edge_found(mesh, (side == 0u) ? from : to, (side == 0u) ? to : from, &triangle);
        if (found != 3u)
        {
            mesh->triangle[triangle].manual |= 1u << found;
        }
    }
}

// The manual edge `from` to `to` put into the triangles, in parts between the vertices that it goes through
static void mesh_edge_put(Mesh *mesh, unsigned int from, unsigned int to)
{
    const float *const places = mesh->places;
    unsigned int start = from;
    for (unsigned int parts = 0u; (start != to) && (parts < mesh->vertices); parts += 1u)
    {
        const double across = (double)places[2u * to] - (double)places[2u * start];
        const double down = (double)places[(2u * to) + 1u] - (double)places[(2u * start) + 1u];
        double nearest = (across * across) + (down * down);
        unsigned int end = to;
        for (unsigned int vertex = 0u; vertex < mesh->vertices; vertex += 1u)
        {
            const double along = (((double)places[2u * vertex] - (double)places[2u * start]) * across) +
                                 (((double)places[(2u * vertex) + 1u] - (double)places[(2u * start) + 1u]) * down);
            const int between = (along > 0.0) && (along < nearest) && (mesh_side(mesh, start, to, vertex) == 0.0);
            end = between ? vertex : end;
            nearest = between ? along : nearest;
        }
        mesh_segment_put(mesh, start, end);
        start = end;
    }
}

// 1 where the vertex across the edge `edge` of the triangle `at` lies inside the circle round the triangle
static int mesh_circled(const Mesh *mesh, unsigned int at, unsigned int edge)
{
    const MeshTriangle *const triangle = &mesh->triangle[at];
    const unsigned int other = triangle->across[edge];
    const unsigned int back = mesh_edge_from(mesh, other, triangle->vertex[mesh_after(edge)]);
    const unsigned int far = mesh->triangle[other].vertex[mesh_after(mesh_after(back))];
    double x[3];
    double y[3];
    double square[3];
    for (unsigned int corner = 0u; corner < 3u; corner += 1u)
    {
        x[corner] = (double)mesh->places[2u * triangle->vertex[corner]] - (double)mesh->places[2u * far];
        y[corner] = (double)mesh->places[(2u * triangle->vertex[corner]) + 1u] - (double)mesh->places[(2u * far) + 1u];
        square[corner] = (x[corner] * x[corner]) + (y[corner] * y[corner]);
    }
    const double inside = (square[0] * ((x[1] * y[2]) - (x[2] * y[1]))) +
                          (square[1] * ((x[2] * y[0]) - (x[0] * y[2]))) + (square[2] * ((x[0] * y[1]) - (x[1] * y[0])));
    // the size of the test is the square of the size of the squares
    const double size = square[0] + square[1] + square[2];
    return (inside * mesh->sign) > (MESH_ROUND * size * size);
}

// Each edge flipped where its circle test asks for it, until a pass flips none. Each flip raises the least angle of its
// two triangles, and so the passes end. The count of the vertices bounds them
static void mesh_relaxed(Mesh *mesh)
{
    int flipped = 1;
    for (unsigned int pass = 0u; flipped && (pass < mesh->vertices); pass += 1u)
    {
        flipped = 0;
        for (unsigned int at = 0u; at < mesh->count; at += 1u)
        {
            for (unsigned int edge = 0u; edge < 3u; edge += 1u)
            {
                if (mesh_flips(mesh, at, edge) && mesh_circled(mesh, at, edge))
                {
                    mesh_flipped(mesh, at, edge);
                    flipped = 1;
                }
            }
        }
    }
}

unsigned int reddo2d_mesh_triangulated(const Reddo2dMeshCfg *args)
{
    if ((args->hull < 3u) || (args->hull > args->vertices) || (args->vertices > REDDO2D_MESH_VERTICES))
    {
        return 0u;
    }
    Mesh mesh;
    mesh.places = args->places;
    mesh.vertices = args->vertices;
    mesh.sign = 1.0;
    mesh.count = 0u;
    // twice the area of the hull, whose sign is its turn
    double area = 0.0;
    for (unsigned int at = 1u; (at + 1u) < args->hull; at += 1u)
    {
        area += mesh_side(&mesh, 0u, at, at + 1u);
    }
    mesh.sign = (area < 0.0) ? -1.0 : 1.0;
    if ((area == 0.0) || !mesh_hull_cut(&mesh, args->hull))
    {
        return 0u;
    }
    mesh_linked(&mesh);
    int put = 1;
    for (unsigned int vertex = args->hull; put && (vertex < args->vertices); vertex += 1u)
    {
        put = mesh_vertex_put(&mesh, vertex);
    }
    for (unsigned int at = 0u; put && (at < args->edges); at += 1u)
    {
        const unsigned int from = args->edge_pairs[2u * at];
        const unsigned int to = args->edge_pairs[(2u * at) + 1u];
        if ((from < args->vertices) && (to < args->vertices))
        {
            mesh_edge_put(&mesh, from, to);
        }
    }
    if (!put)
    {
        return 0u;
    }
    mesh_relaxed(&mesh);
    for (unsigned int at = 0u; at < (3u * mesh.count); at += 1u)
    {
        args->triangles_out[at] = mesh.triangle[at / 3u].vertex[at % 3u];
    }
    return mesh.count;
}

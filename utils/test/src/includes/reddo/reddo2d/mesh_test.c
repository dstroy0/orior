// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// mesh_test.c: the check of the triangulation of a mesh. Each case must fill its hull. The areas of the triangles add
// to the area of the hull, and each triangle turns as the hull does. Each vertex is in a triangle. With no manual edge,
// no vertex lies inside the circle round a triangle, which a walk over each pair of the two finds
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/mesh.h"
#include "../../../ui/cli/cli_check.h"

static unsigned int s_triangles[3u * REDDO2D_MESH_TRIANGLES];
static unsigned int s_count;

// twice the area of the triangle of three vertices, with the sign of its turn
static double turned(const float *places, unsigned int one, unsigned int two, unsigned int three)
{
    const double x = (double)places[2u * one];
    const double y = (double)places[(2u * one) + 1u];
    return (((double)places[2u * two] - x) * ((double)places[(2u * three) + 1u] - y)) -
           (((double)places[(2u * two) + 1u] - y) * ((double)places[2u * three] - x));
}

// 1 where the triangles have the edge between `one` and `two`
static int edged(unsigned int one, unsigned int two)
{
    int found = 0;
    for (unsigned int at = 0u; at < (3u * s_count); at += 1u)
    {
        const unsigned int next = ((at % 3u) == 2u) ? (at - 2u) : (at + 1u);
        found = found || ((s_triangles[at] == one) && (s_triangles[next] == two)) ||
                ((s_triangles[at] == two) && (s_triangles[next] == one));
    }
    return found;
}

// 1 where the vertex `other` lies inside the circle round the triangle at `held`
static int circled(const float *places, const unsigned int *held, unsigned int other)
{
    double x[3];
    double y[3];
    double square[3];
    for (unsigned int corner = 0u; corner < 3u; corner += 1u)
    {
        x[corner] = (double)places[2u * held[corner]] - (double)places[2u * other];
        y[corner] = (double)places[(2u * held[corner]) + 1u] - (double)places[(2u * other) + 1u];
        square[corner] = (x[corner] * x[corner]) + (y[corner] * y[corner]);
    }
    const double inside = (square[0] * ((x[1] * y[2]) - (x[2] * y[1]))) +
                          (square[1] * ((x[2] * y[0]) - (x[0] * y[2]))) + (square[2] * ((x[0] * y[1]) - (x[1] * y[0])));
    const double size = square[0] + square[1] + square[2];
    const double sign = (turned(places, held[0], held[1], held[2]) < 0.0) ? -1.0 : 1.0;
    return (inside * sign) > (1.0e-9 * size * size);
}

// The triangles of the case into the table of the check. 1 where they fill the hull and take each vertex
static int filled(const float *places, unsigned int vertices, unsigned int hull, const unsigned int *pairs,
                  unsigned int edges)
{
    s_count = EMBED_CALL(reddo2d_mesh.triangulated, Reddo2dMeshCfg, .places = places, .vertices = vertices,
                         .hull = hull, .edge_pairs = pairs, .edges = edges, .triangles_out = s_triangles);
    double whole = 0.0;
    for (unsigned int at = 1u; (at + 1u) < hull; at += 1u)
    {
        whole += turned(places, 0u, at, at + 1u);
    }
    const double sign = (whole < 0.0) ? -1.0 : 1.0;
    double sum = 0.0;
    int good = s_count != 0u;
    for (unsigned int at = 0u; at < s_count; at += 1u)
    {
        const unsigned int *const held = &s_triangles[3u * at];
        const double area = turned(places, held[0], held[1], held[2]) * sign;
        good = good && (area > 0.0);
        sum += area;
    }
    for (unsigned int vertex = 0u; vertex < vertices; vertex += 1u)
    {
        int used = 0;
        for (unsigned int at = 0u; at < (3u * s_count); at += 1u)
        {
            used = used || (s_triangles[at] == vertex);
        }
        good = good && used;
    }
    const double off = sum - (whole * sign);
    return good && (off < (0.000001 * sum)) && (off > (-0.000001 * sum));
}

// 1 where no vertex lies inside the circle round a triangle of the table
static int delaunay(const float *places, unsigned int vertices)
{
    int good = 1;
    for (unsigned int at = 0u; at < s_count; at += 1u)
    {
        for (unsigned int vertex = 0u; vertex < vertices; vertex += 1u)
        {
            const unsigned int *const held = &s_triangles[3u * at];
            const int own = (vertex == held[0]) || (vertex == held[1]) || (vertex == held[2]);
            good = good && (own || !circled(places, held, vertex));
        }
    }
    return good;
}

// a square with scattered inner vertices at the most that a mesh takes, and with a grid
static void many_checked(void)
{
    static float s_places[2u * REDDO2D_MESH_VERTICES] = {0.0f, 0.0f, 1000.0f, 0.0f, 1000.0f, 1000.0f, 0.0f, 1000.0f};
    // the multiplier and the step of a congruential walk, whose words wrap at 32 bits
    embed_u32 state = 7u;
    for (unsigned int at = 8u; at < (2u * REDDO2D_MESH_VERTICES); at += 1u)
    {
        state = (state * 1664525u) + 1013904223u;
        // a word of 16 bits fits a float whole
        s_places[at] = 1.0f + ((float)(state >> 16u) * (998.0f / 65536.0f));
    }
    cli_check(filled(s_places, REDDO2D_MESH_VERTICES, 4u, EMBED_NULL, 0u) &&
                  (s_count == (2u + (2u * (REDDO2D_MESH_VERTICES - 4u)))) && delaunay(s_places, REDDO2D_MESH_VERTICES),
              "the most vertices of a mesh fill the square, and no vertex lies in a circle");
    const unsigned int pairs[4] = {0u, 2u, 1u, 3u};
    cli_check(filled(s_places, 260u, 4u, pairs, 2u) && edged(0u, 2u) && !edged(1u, 3u),
              "a manual edge goes through many triangles, and one that crosses it does not go");
    unsigned int count = 4u;
    for (unsigned int cell = 0u; cell < 81u; cell += 1u)
    {
        const unsigned int across = cell % 9u;
        const unsigned int down = cell / 9u;
        const int corner = ((across == 0u) || (across == 8u)) && ((down == 0u) || (down == 8u));
        s_places[2u * count] = 125.0f * (float)across;
        s_places[(2u * count) + 1u] = 125.0f * (float)down;
        count += corner ? 0u : 1u;
    }
    const unsigned int down_middle[2] = {0u, 2u};
    cli_check(filled(s_places, count, 4u, down_middle, 1u) && !edged(0u, 2u),
              "a grid with vertices on the hull fills the square, and an edge through vertices goes in parts");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    const float square[10] = {0.0f, 0.0f, 10.0f, 0.0f, 10.0f, 10.0f, 0.0f, 10.0f, 5.0f, 5.0f};
    cli_check(filled(square, 4u, 4u, EMBED_NULL, 0u) && (s_count == 2u), "a square gives two triangles");
    cli_check(filled(square, 5u, 4u, EMBED_NULL, 0u) && (s_count == 4u), "a vertex in its middle gives four");
    const float back[8] = {0.0f, 10.0f, 10.0f, 10.0f, 10.0f, 0.0f, 0.0f, 0.0f};
    cli_check(filled(back, 4u, 4u, EMBED_NULL, 0u), "a hull of the other turn is good too");
    // a kite whose long way is the edge that Delaunay does not take
    const float kite[8] = {0.0f, 0.0f, 10.0f, -2.0f, 20.0f, 0.0f, 10.0f, 2.0f};
    const unsigned int longways[2] = {2u, 0u};
    cli_check(filled(kite, 4u, 4u, EMBED_NULL, 0u) && edged(1u, 3u) && filled(kite, 4u, 4u, longways, 1u) &&
                  edged(0u, 2u),
              "a manual edge stays where Delaunay asks for the other");
    const float notch[12] = {0.0f, 0.0f, 20.0f, 0.0f, 20.0f, 20.0f, 10.0f, 5.0f, 0.0f, 20.0f, 2.0f, 10.0f};
    const unsigned int outside[2] = {2u, 4u};
    cli_check(filled(notch, 6u, 5u, EMBED_NULL, 0u) && filled(notch, 6u, 5u, outside, 1u) && !edged(2u, 4u),
              "a concave hull keeps its notch, and a manual edge outside it does not go");
    const float flat[10] = {0.0f, 0.0f, 5.0f, 0.0f, 10.0f, 0.0f, 10.0f, 10.0f, 0.0f, 10.0f};
    cli_check(filled(flat, 5u, 5u, EMBED_NULL, 0u) && (s_count == 3u), "a hull takes a vertex in the middle of a side");
    many_checked();
    const float out[10] = {0.0f, 0.0f, 10.0f, 0.0f, 10.0f, 10.0f, 0.0f, 10.0f, 15.0f, 5.0f};
    const float twice[10] = {0.0f, 0.0f, 10.0f, 0.0f, 10.0f, 10.0f, 0.0f, 10.0f, 10.0f, 10.0f};
    const float crossed[8] = {0.0f, 0.0f, 10.0f, 10.0f, 10.0f, 0.0f, 0.0f, 10.0f};
    cli_check(!filled(out, 5u, 4u, EMBED_NULL, 0u) && !filled(twice, 5u, 4u, EMBED_NULL, 0u) &&
                  !filled(crossed, 4u, 4u, EMBED_NULL, 0u) && !filled(square, 2u, 2u, EMBED_NULL, 0u) &&
                  !filled(square, REDDO2D_MESH_VERTICES + 1u, 4u, EMBED_NULL, 0u),
              "a vertex outside, two at one place, a hull that crosses itself and a bad count are refusals");
    return cli_on_check();
}

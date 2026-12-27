// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_weights_auto.c: Auto of the Weights view of Spine, which finds the weights from the shape of the attachment. The
// method is the heat equilibrium of Baran and Popovic, ACM SIGGRAPH 2007, section 4.
//
// The attachment conducts heat along its triangles. To find the weights of a bone, that bone has the temperature 1 and
// each other bone has 0. Each vertex takes heat from its nearest bone, by 1 over the square of the way to it. The
// temperature of the vertex at rest is its weight. For each bone the system is (-L + H) w = H p. L is the Laplacian of
// the shape by the cotangents of its triangles, H is diagonal, and p is 1 where the bone is the nearest.
//
// Each weight is from 0 to 1, and the weights of a vertex add to 1. A cotangent below 0 counts as 0, which keeps the
// bounds on each shape. The system is symmetric with a positive diagonal, and conjugate gradients solve it.
// A vertex takes no heat from a bone across a gap of the shape, as from one leg to the other. The way to the bone is
// across a gap where a part of it outside the hull has a part inside after it. A part of the shape that no bone heats
// then takes the heat of its nearest bones in any case.
//
// A path and a polygon have no triangles. Their sides conduct the heat, by 1 over the length of each
#include "edit_weights_internal.h"

#include "memoria_operor/memoria_operor.h"

// the least square of a way, as a share of the square of the size of the attachment
#define AUTO_NEAR 0.00000001
// the bones whose square of the way differs by less than this share are equally near
#define AUTO_SAME 0.0001
// the share of the way to a bone between a place where it meets the hull and the test on each side of that place
#define AUTO_OFF 0.001
// a place nearer to the hull than this share of the way lies on the hull
#define AUTO_ON 0.00001
// the square of the rest of a system against its start where the solution is good
#define AUTO_REST 0.0000000001
// the least weight that Auto gives
#define AUTO_LEAST 0.001f
// the steps of a solution at most, for each vertex
#define AUTO_STEPS 2u

// a side of the shape, with the heat that it conducts
typedef struct
{
    unsigned int one;
    unsigned int other;
    double conducts;
} AutoSide;

// The system of an attachment. First come its sides and their count, then the count of the vertices. For each vertex
// come its area, the heat that it takes, and a bit for each bone that gives it. Last come the diagonal of the system,
// and the weights that the solutions give, a row for each vertex
typedef struct
{
    AutoSide side[REDDO2D_WEIGHT_SIDES];
    unsigned int sides;
    unsigned int vertices;
    double area[REDDO2D_EDIT_VERTICES];
    double heat[REDDO2D_EDIT_VERTICES];
    unsigned long long nearest[REDDO2D_EDIT_VERTICES];
    double diagonal[REDDO2D_EDIT_VERTICES];
    float weight[REDDO2D_EDIT_VERTICES][REDDO2D_BOUND_BONES];
} AutoSystem;

static void auto_side_put(AutoSystem *system, unsigned int one, unsigned int other, double conducts)
{
    if ((system->sides < REDDO2D_WEIGHT_SIDES) && (conducts > 0.0))
    {
        system->side[system->sides] = (AutoSide){one, other, conducts};
        system->sides += 1u;
    }
}

// the sides of the triangles of `mesh` with the cotangents of the angles across from them, and the area of each vertex
static void auto_triangles_put(AutoSystem *system, const Reddo2dEditMesh *mesh, const float *world)
{
    for (unsigned int at = 0u; at < mesh->triangles; at += 1u)
    {
        const unsigned int *const corner = &mesh->triangle[3u * at];
        for (unsigned int each = 0u; each < 3u; each += 1u)
        {
            const unsigned int one = corner[(each + 1u) % 3u];
            const unsigned int other = corner[(each + 2u) % 3u];
            const float *const top = &world[2u * corner[each]];
            const double left[2] = {(double)world[2u * one] - (double)top[0],
                                    (double)world[(2u * one) + 1u] - (double)top[1]};
            const double right[2] = {(double)world[2u * other] - (double)top[0],
                                     (double)world[(2u * other) + 1u] - (double)top[1]};
            const double cross = arith_abs((left[0] * right[1]) - (left[1] * right[0]));
            const double along = (left[0] * right[0]) + (left[1] * right[1]);
            // a triangle with no area conducts nothing. The cotangent has the half of the formula
            auto_side_put(system, one, other, (cross > 0.0) ? ((0.5 * along) / cross) : 0.0);
            system->area[corner[each]] += cross / 6.0;
        }
    }
}

// the sides of a path or of a polygon, and the half of the length of its sides for each vertex
static void auto_chain_put(AutoSystem *system, const Reddo2dWeightsCfg *args, const float *world, double least)
{
    unsigned int side[2];
    for (unsigned int at = 0u; edit_weights_neighbors(args, at, side) != 0u; at += 1u)
    {
        const double across = (double)world[2u * side[1]] - (double)world[2u * side[0]];
        const double down = (double)world[(2u * side[1]) + 1u] - (double)world[(2u * side[0]) + 1u];
        const double length = arith_root(arith_max((across * across) + (down * down), least));
        auto_side_put(system, side[0], side[1], 1.0 / length);
        system->area[side[0]] += 0.5 * length;
        system->area[side[1]] += 0.5 * length;
    }
}

// the square of the size of the box of the `count` places at `world`
static double auto_size(const float *world, unsigned int count)
{
    float low[2] = {world[0], world[1]};
    float high[2] = {world[0], world[1]};
    for (unsigned int at = 0u; at < (2u * count); at += 1u)
    {
        low[at % 2u] = arith_min_f32(low[at % 2u], world[at]);
        high[at % 2u] = arith_max_f32(high[at % 2u], world[at]);
    }
    const double across = (double)high[0] - (double)low[0];
    const double down = (double)high[1] - (double)low[1];
    return (across * across) + (down * down);
}

// the place on the bone `bone` nearest `world`, into `near`. The answer is the square of the way to it
static double auto_bone_near(const Reddo2dPoseBone *bone, const float *world, double *near)
{
    const double axis[2] = {(double)bone->a * (double)bone->local.length, (double)bone->c * (double)bone->local.length};
    const double way[2] = {(double)world[0] - (double)bone->world_x, (double)world[1] - (double)bone->world_y};
    const double whole = (axis[0] * axis[0]) + (axis[1] * axis[1]);
    const double share = (whole > 0.0) ? arith_clamp(((way[0] * axis[0]) + (way[1] * axis[1])) / whole, 0.0, 1.0) : 0.0;
    near[0] = (double)bone->world_x + (axis[0] * share);
    near[1] = (double)bone->world_y + (axis[1] * share);
    const double across = (double)world[0] - near[0];
    const double down = (double)world[1] - near[1];
    return (across * across) + (down * down);
}

// The way from a vertex to the place on its nearest bone: its start, its two sides and the square of its length. Then
// come the first share of it that lies outside the hull, and the last share that lies inside
typedef struct
{
    double from[2];
    double side[2];
    double length;
    double outside;
    double inside;
} AutoWay;

// 1 where the hull of `mesh` holds the place `place`, or where the way from it to an edge of the hull has a square of
// `on` at most. A line from the place to the right crosses the hull an odd count of times inside it
static int auto_hull_holds(const Reddo2dEditMesh *mesh, const float *places, const double *place, double on)
{
    unsigned int inside = 0u;
    int edged = 0;
    for (unsigned int at = 0u; at < mesh->hull; at += 1u)
    {
        const unsigned int next = ((at + 1u) < mesh->hull) ? (at + 1u) : 0u;
        const double one[2] = {(double)places[2u * at], (double)places[(2u * at) + 1u]};
        const double edge[2] = {(double)places[2u * next] - one[0], (double)places[(2u * next) + 1u] - one[1]};
        const double way[2] = {place[0] - one[0], place[1] - one[1]};
        const double whole = (edge[0] * edge[0]) + (edge[1] * edge[1]);
        const double share =
            (whole > 0.0) ? arith_clamp(((way[0] * edge[0]) + (way[1] * edge[1])) / whole, 0.0, 1.0) : 0.0;
        const double across = way[0] - (edge[0] * share);
        const double down = way[1] - (edge[1] * share);
        edged = edged || (((across * across) + (down * down)) <= on);
        if ((way[1] < 0.0) != (way[1] < edge[1]))
        {
            inside ^= (way[0] < ((way[1] / edge[1]) * edge[0])) ? 1u : 0u;
        }
    }
    return edged || (inside != 0u);
}

// The places of the way just before and just after its share `share`. Each goes into the first share outside the hull
// of `mesh` or into the last share inside
static void auto_way_met(AutoWay *way, const Reddo2dEditMesh *mesh, const float *places, double share)
{
    const double on = way->length * (AUTO_ON * AUTO_ON);
    for (unsigned int each = 0u; each < 2u; each += 1u)
    {
        const double at = share + ((each == 0u) ? -AUTO_OFF : AUTO_OFF);
        if ((at < 0.0) || (at > 1.0))
        {
            continue;
        }
        const double place[2] = {way->from[0] + (way->side[0] * at), way->from[1] + (way->side[1] * at)};
        const int holds = auto_hull_holds(mesh, places, place, on);
        way->outside = holds ? way->outside : arith_min(way->outside, at);
        way->inside = holds ? arith_max(way->inside, at) : way->inside;
    }
}

// 1 where the way from the vertex `world` to the place `near` lies outside the hull of `mesh` and then goes in again.
// It meets the hull where it crosses an edge, and where a corner of the hull lies on it
static int auto_gap_crossed(const Reddo2dEditMesh *mesh, const float *places, const float *world, const double *near)
{
    AutoWay way = {.from = {(double)world[0], (double)world[1]}, .outside = 2.0, .inside = -1.0};
    way.side[0] = near[0] - way.from[0];
    way.side[1] = near[1] - way.from[1];
    way.length = (way.side[0] * way.side[0]) + (way.side[1] * way.side[1]);
    if (way.length <= 0.0)
    {
        return 0;
    }
    auto_way_met(&way, mesh, places, 0.0);
    auto_way_met(&way, mesh, places, 1.0);
    for (unsigned int at = 0u; at < mesh->hull; at += 1u)
    {
        const unsigned int next = ((at + 1u) < mesh->hull) ? (at + 1u) : 0u;
        const double one[2] = {(double)places[2u * at] - way.from[0], (double)places[(2u * at) + 1u] - way.from[1]};
        const double other[2] = {(double)places[2u * next] - way.from[0],
                                 (double)places[(2u * next) + 1u] - way.from[1]};
        // the turn of each corner from the way, and its share along the way, both by the square of the length
        const double turn[2] = {((way.side[0] * one[1]) - (way.side[1] * one[0])) / way.length,
                                ((way.side[0] * other[1]) - (way.side[1] * other[0])) / way.length};
        const double along[2] = {((way.side[0] * one[0]) + (way.side[1] * one[1])) / way.length,
                                 ((way.side[0] * other[0]) + (way.side[1] * other[1])) / way.length};
        const int touches = arith_abs(turn[0]) <= AUTO_ON;
        const int crosses = (turn[0] > 0.0) != (turn[1] > 0.0);
        const double meets =
            touches ? along[0]
                    : (crosses ? (along[0] + ((along[1] - along[0]) * (turn[0] / (turn[0] - turn[1])))) : -1.0);
        if ((meets > 0.0) && (meets < 1.0))
        {
            auto_way_met(&way, mesh, places, meets);
        }
    }
    return way.outside < way.inside;
}

// The heat of each vertex from its nearest bones of `bones`. `blocked` takes 1 for each vertex whose nearest bone lies
// across a gap
static void auto_heat_put(AutoSystem *system, const Reddo2dWeightsCfg *args, unsigned long long bones, double least,
                          unsigned char *blocked)
{
    const Reddo2dEditWeights *const weights = args->weights;
    for (unsigned int vertex = 0u; vertex < system->vertices; vertex += 1u)
    {
        const float *const world = &weights->world[2u * vertex];
        double far[REDDO2D_BOUND_BONES] = {0.0};
        double near[2] = {0.0, 0.0};
        double nearest = -1.0;
        for (unsigned int bone = 0u; bone < weights->bones; bone += 1u)
        {
            double place[2];
            far[bone] = auto_bone_near(&args->pose_read->bones[weights->bone[bone]], world, place);
            const int nearer = (((bones >> bone) & 1ULL) != 0ULL) && ((nearest < 0.0) || (far[bone] < nearest));
            nearest = nearer ? far[bone] : nearest;
            near[0] = nearer ? place[0] : near[0];
            near[1] = nearer ? place[1] : near[1];
        }
        double count = 0.0;
        for (unsigned int bone = 0u; bone < weights->bones; bone += 1u)
        {
            const int same =
                (((bones >> bone) & 1ULL) != 0ULL) && (far[bone] <= ((nearest * (1.0 + AUTO_SAME)) + least));
            system->nearest[vertex] |= (same ? 1ULL : 0ULL) << bone;
            count += same ? 1.0 : 0.0;
        }
        system->heat[vertex] = (count * system->area[vertex]) / arith_max(nearest, least);
        blocked[vertex] =
            ((args->mesh_read != EMBED_NULL) && auto_gap_crossed(args->mesh_read, weights->world, world, near)) ? 1u
                                                                                                                : 0u;
    }
}

// The heat of the blocked vertices taken away. A part of the shape is the vertices that the sides join. A part with
// blocked vertices alone keeps its heat
static void auto_heat_blocked(AutoSystem *system, const unsigned char *blocked)
{
    unsigned char warm[REDDO2D_EDIT_VERTICES];
    for (unsigned int vertex = 0u; vertex < system->vertices; vertex += 1u)
    {
        warm[vertex] = (blocked[vertex] == 0u) ? 1u : 0u;
    }
    int spreads = 1;
    while (spreads)
    {
        spreads = 0;
        for (unsigned int at = 0u; at < system->sides; at += 1u)
        {
            const AutoSide *const side = &system->side[at];
            spreads = spreads || (warm[side->one] != warm[side->other]);
            warm[side->one] |= warm[side->other];
            warm[side->other] = warm[side->one];
        }
    }
    for (unsigned int vertex = 0u; vertex < system->vertices; vertex += 1u)
    {
        system->heat[vertex] = ((blocked[vertex] != 0u) && (warm[vertex] != 0u)) ? 0.0 : system->heat[vertex];
    }
}

// the system times `in` into `out`. The answer is the product of the two
static double auto_applied(const AutoSystem *system, const double *in, double *out)
{
    for (unsigned int vertex = 0u; vertex < system->vertices; vertex += 1u)
    {
        out[vertex] = system->diagonal[vertex] * in[vertex];
    }
    for (unsigned int at = 0u; at < system->sides; at += 1u)
    {
        const AutoSide *const side = &system->side[at];
        out[side->one] -= side->conducts * in[side->other];
        out[side->other] -= side->conducts * in[side->one];
    }
    double product = 0.0;
    for (unsigned int vertex = 0u; vertex < system->vertices; vertex += 1u)
    {
        product += in[vertex] * out[vertex];
    }
    return product;
}

// The weights of the bone `bone` of the list on each vertex, by conjugate gradients with the diagonal before them
static void auto_solved(AutoSystem *system, unsigned int bone)
{
    double found[REDDO2D_EDIT_VERTICES];
    double rest[REDDO2D_EDIT_VERTICES];
    double way[REDDO2D_EDIT_VERTICES];
    double product[REDDO2D_EDIT_VERTICES];
    double size = 0.0;
    for (unsigned int vertex = 0u; vertex < system->vertices; vertex += 1u)
    {
        const unsigned long long nearest = system->nearest[vertex];
        double count = 0.0;
        for (unsigned long long left = nearest; left != 0ULL; left &= left - 1ULL)
        {
            count += 1.0;
        }
        const int holds = ((nearest >> bone) & 1ULL) != 0ULL;
        found[vertex] = 0.0;
        rest[vertex] = holds ? (system->heat[vertex] / count) : 0.0;
        way[vertex] = rest[vertex] / system->diagonal[vertex];
        size += rest[vertex] * way[vertex];
    }
    const double enough = size * AUTO_REST;
    for (unsigned int step = 0u; (size > enough) && (step < (AUTO_STEPS * system->vertices)); step += 1u)
    {
        const double along = size / auto_applied(system, way, product);
        double next = 0.0;
        for (unsigned int vertex = 0u; vertex < system->vertices; vertex += 1u)
        {
            found[vertex] += along * way[vertex];
            rest[vertex] -= along * product[vertex];
            next += (rest[vertex] * rest[vertex]) / system->diagonal[vertex];
        }
        const double turn = next / size;
        for (unsigned int vertex = 0u; vertex < system->vertices; vertex += 1u)
        {
            way[vertex] = (rest[vertex] / system->diagonal[vertex]) + (way[vertex] * turn);
        }
        size = next;
    }
    for (unsigned int vertex = 0u; vertex < system->vertices; vertex += 1u)
    {
        // a weight is from 0 to 1, and a float holds it
        const float weight = (float)found[vertex];
        system->weight[vertex][bone] = (weight < AUTO_LEAST) ? 0.0f : weight;
    }
}

int reddo2d_weights_automatic(const Reddo2dWeightsCfg *args)
{
    Reddo2dEditWeights *const weights = args->weights;
    const unsigned long long open = edit_weights_all(weights) & ~weights->locked;
    const unsigned long long named = args->bone_picks & open;
    const unsigned long long bones = (named != 0ULL) ? named : open;
    if ((bones == 0ULL) || (weights->vertices == 0u))
    {
        return 1;
    }
    AutoSystem *const system =
        (AutoSystem *)g_platform_guard->temporary_buf_alloc((unsigned long long)EMBED_SIZEOF(AutoSystem), args->owner);
    if (system == EMBED_NULL)
    {
        return 0;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = system, .val = 0, .bytes = EMBED_SIZEOF(AutoSystem));
    system->vertices = weights->vertices;
    const double least = arith_max(auto_size(weights->world, weights->vertices) * AUTO_NEAR, AUTO_NEAR);
    if (args->mesh_read != EMBED_NULL)
    {
        auto_triangles_put(system, args->mesh_read, weights->world);
    }
    else
    {
        auto_chain_put(system, args, weights->world, least);
    }
    unsigned char blocked[REDDO2D_EDIT_VERTICES];
    for (unsigned int vertex = 0u; vertex < system->vertices; vertex += 1u)
    {
        // a vertex with no area still takes heat, and so its system has a diagonal above 0
        system->area[vertex] = arith_max(system->area[vertex], least);
    }
    auto_heat_put(system, args, bones, least, blocked);
    auto_heat_blocked(system, blocked);
    for (unsigned int vertex = 0u; vertex < system->vertices; vertex += 1u)
    {
        system->diagonal[vertex] = system->heat[vertex];
    }
    for (unsigned int at = 0u; at < system->sides; at += 1u)
    {
        system->diagonal[system->side[at].one] += system->side[at].conducts;
        system->diagonal[system->side[at].other] += system->side[at].conducts;
    }
    for (unsigned int bone = 0u; bone < weights->bones; bone += 1u)
    {
        if (((bones >> bone) & 1ULL) != 0ULL)
        {
            auto_solved(system, bone);
        }
    }
    for (unsigned int vertex = 0u; vertex < weights->vertices; vertex += 1u)
    {
        if (!edit_weights_vertex_picked(args, vertex))
        {
            continue;
        }
        for (unsigned int bone = 0u; bone < weights->bones; bone += 1u)
        {
            const int locked = ((weights->locked >> bone) & 1ULL) != 0ULL;
            weights->weight[vertex][bone] = locked ? weights->weight[vertex][bone] : system->weight[vertex][bone];
        }
        edit_weights_filled(weights, args->pose_read, vertex);
    }
    g_platform_guard->buf_release(system, args->owner);
    return 1;
}

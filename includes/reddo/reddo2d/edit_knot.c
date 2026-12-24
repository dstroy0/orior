// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_knot.c: the Create and the Delete tools of the edit mode of a path in Spine. Create puts a new knot on a curve,
// at the place on the curve nearest the pointer. Delete takes a knot away with its two handles, or a vertex of a
// polygon.
//
// The new knot splits its curve by the rule of de Casteljau. Thus the two new curves keep the shape of the old one. The
// handles of the two knots of the curve shorten to the split. The three new vertices take the numbers of the nearer
// knot of the curve, and then move to their places through its bones.
//
// On a polygon, Create puts one vertex on the edge nearest the pointer. The vertex takes the numbers of the nearer end
// of its edge in the same way
#include "edit_internal.h"

#include "../../arith/arith.h"

// the places on each curve that the find of the Create tool looks at, the ends left out
#define EDIT_KNOT_STEPS 64u

// The eight numbers of the curve `curve` of the path `set` into `points`: a knot, its handle after, the handle before
// the next knot, and that knot. The last curve of a closed path ends at the first knot
static void edit_knot_curve(const Reddo2dEditVertices *set, unsigned int curve, float *points)
{
    const unsigned int knots = set->vertices / 3u;
    const unsigned int next = (curve + 1u) % knots;
    const unsigned int at[4] = {(3u * curve) + 1u, (3u * curve) + 2u, 3u * next, (3u * next) + 1u};
    for (unsigned int point = 0u; point < 4u; point += 1u)
    {
        points[2u * point] = set->world[2u * at[point]];
        points[(2u * point) + 1u] = set->world[(2u * at[point]) + 1u];
    }
}

// the place at `share`, from 0 to 1, between the places `from` and `to`, into `out`
static void edit_knot_between(const float *from, const float *to, float share, float *out)
{
    out[0] = from[0] + ((to[0] - from[0]) * share);
    out[1] = from[1] + ((to[1] - from[1]) * share);
}

// The split of the curve `points` at `share` into `split`, by the rule of de Casteljau. The split holds five places of
// two numbers. They are the new handle after the first knot, the handle before the new knot, and the new knot. The
// handle after the new knot and the new handle before the last knot follow
static void edit_knot_split(const float *points, float share, float *split)
{
    float middle[2];
    edit_knot_between(&points[0], &points[2], share, &split[0]);
    edit_knot_between(&points[2], &points[4], share, middle);
    edit_knot_between(&points[4], &points[6], share, &split[8]);
    edit_knot_between(&split[0], middle, share, &split[2]);
    edit_knot_between(middle, &split[8], share, &split[6]);
    edit_knot_between(&split[2], &split[6], share, &split[4]);
}

// The curve and the share on it of the place nearest `x`, `y` on the path `set`, inside `grip` of it. The answer is
// the curve, or REDDO2D_NONE for none
static unsigned int edit_knot_found(const Reddo2dEditCfg *args, float *share_out)
{
    const Reddo2dEditVertices *const set = args->vertices_read;
    const unsigned int knots = set->vertices / 3u;
    const unsigned int curves = (set->closed != 0u) ? knots : (knots - 1u);
    float nearest = args->grip * args->grip;
    unsigned int found = REDDO2D_NONE;
    for (unsigned int curve = 0u; curve < curves; curve += 1u)
    {
        float points[8];
        edit_knot_curve(set, curve, points);
        for (unsigned int step = 1u; step < EDIT_KNOT_STEPS; step += 1u)
        {
            // a step is a small whole number, and a float holds it whole
            const float share = (float)step / (float)EDIT_KNOT_STEPS;
            const float rest = 1.0f - share;
            const float first = rest * rest * rest;
            const float second = 3.0f * rest * rest * share;
            const float third = 3.0f * rest * share * share;
            const float fourth = share * share * share;
            const float x = (first * points[0]) + (second * points[2]) + (third * points[4]) + (fourth * points[6]);
            const float y = (first * points[1]) + (second * points[3]) + (third * points[5]) + (fourth * points[7]);
            const float far = ((x - args->x) * (x - args->x)) + ((y - args->y) * (y - args->y));
            *share_out = (far <= nearest) ? share : *share_out;
            found = (far <= nearest) ? curve : found;
            nearest = (far <= nearest) ? far : nearest;
        }
    }
    return found;
}

void edit_vertices_walked(const Reddo2dEditVertices *set, unsigned int *numbers, unsigned int *weights)
{
    unsigned int number = 0u;
    unsigned int weight = 0u;
    for (unsigned int vertex = 0u; vertex < set->vertices; vertex += 1u)
    {
        const unsigned int size = edit_vertex_size(set, number);
        numbers[vertex] = number;
        weights[vertex] = weight;
        number += size;
        weight += (set->weighted != 0u) ? ((size - 1u) / 3u) : 0u;
    }
}

// The vertex `vertex` of the take of `args`, put after the vertices of `to` and moved to the world place `place`. 1,
// or 0 where `to` is at its bounds
static int edit_knot_put(const Reddo2dEditCfg *args, const unsigned int *numbers, const unsigned int *weights,
                         unsigned int vertex, const float *place)
{
    Reddo2dEditVertices *const to = args->vertices_out;
    const unsigned int at = to->vertices;
    const unsigned int number = to->numbers;
    const unsigned int weight = to->weights;
    if (!edit_vertex_put(to, args->vertices_read, vertex, numbers[vertex], weights[vertex]))
    {
        return 0;
    }
    edit_vertex_shifted(to, args->pose_read, at, number, weight, place[0], place[1]);
    return 1;
}

// the shares `share` of the vertex that goes next onto the vertices of the change, where the caller asks for them
static void edit_share_put(const Reddo2dEditCfg *args, Reddo2dEditShare share)
{
    if ((args->shares_out != NULL) && (args->vertices_out->vertices < REDDO2D_EDIT_VERTICES))
    {
        args->shares_out[args->vertices_out->vertices] = share;
    }
}

// the shares of a vertex that the edit keeps, `vertex` before it
static void edit_share_kept(const Reddo2dEditCfg *args, unsigned int vertex)
{
    edit_share_put(args, (Reddo2dEditShare){{vertex}, {1.0f}});
}

// The Create tool on the polygon `vertices_read` of `args`: a new vertex on its nearest edge inside `grip`. 1, or 0
// where no edge is that near or the vertices are at their bound
static int edit_polygon_inserted(const Reddo2dEditCfg *args)
{
    const Reddo2dEditVertices *const from = args->vertices_read;
    const unsigned int count = from->vertices;
    if ((count < 2u) || (count >= REDDO2D_EDIT_VERTICES))
    {
        return 0;
    }
    float nearest = args->grip * args->grip;
    unsigned int edge = REDDO2D_NONE;
    unsigned int nearer = 0u;
    Reddo2dEditShare shares = {{0u}, {0.0f}};
    float place[2] = {0.0f, 0.0f};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int next = ((at + 1u) < count) ? (at + 1u) : 0u;
        const float *const start = &from->world[2u * at];
        const float *const end = &from->world[2u * next];
        const float across = end[0] - start[0];
        const float down = end[1] - start[1];
        const float whole = (across * across) + (down * down);
        const float along = ((args->x - start[0]) * across) + ((args->y - start[1]) * down);
        // an edge with no length has its place at its start
        const float share = (whole > 0.0f) ? arith_min_f32(arith_max_f32(along / whole, 0.0f), 1.0f) : 0.0f;
        float on[2];
        edit_knot_between(start, end, share, on);
        const float far = ((on[0] - args->x) * (on[0] - args->x)) + ((on[1] - args->y) * (on[1] - args->y));
        const int found = far <= nearest;
        nearest = found ? far : nearest;
        edge = found ? at : edge;
        nearer = found ? ((share < 0.5f) ? at : next) : nearer;
        shares = found ? (Reddo2dEditShare){{at, next}, {1.0f - share, share}} : shares;
        place[0] = found ? on[0] : place[0];
        place[1] = found ? on[1] : place[1];
    }
    if (edge == REDDO2D_NONE)
    {
        return 0;
    }
    unsigned int numbers[REDDO2D_EDIT_VERTICES];
    unsigned int weights[REDDO2D_EDIT_VERTICES];
    edit_vertices_walked(from, numbers, weights);
    edit_vertices_emptied(args->vertices_out, from);
    int put = 1;
    for (unsigned int vertex = 0u; vertex < count; vertex += 1u)
    {
        edit_share_kept(args, vertex);
        put = put && edit_vertex_put(args->vertices_out, from, vertex, numbers[vertex], weights[vertex]);
        if (vertex == edge)
        {
            edit_share_put(args, shares);
            put = put && edit_knot_put(args, numbers, weights, nearer, place);
        }
    }
    return put;
}

int reddo2d_edit_knot_inserted(const Reddo2dEditCfg *args)
{
    const Reddo2dEditVertices *const from = args->vertices_read;
    if (from->type != REDDO2D_ATTACHMENT_PATH)
    {
        return edit_polygon_inserted(args);
    }
    if ((from->vertices + 3u) > REDDO2D_EDIT_VERTICES)
    {
        return 0;
    }
    float share = 0.0f;
    const unsigned int curve = edit_knot_found(args, &share);
    if (curve == REDDO2D_NONE)
    {
        return 0;
    }
    const unsigned int knots = from->vertices / 3u;
    const unsigned int next = (curve + 1u) % knots;
    float points[8];
    float split[10];
    edit_knot_curve(from, curve, points);
    edit_knot_split(points, share, split);
    // the same split of the four places as units gives the share of each in the five new places
    static const float s_units[2][8] = {{1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f},
                                        {0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f}};
    float first[10];
    float last[10];
    edit_knot_split(s_units[0], share, first);
    edit_knot_split(s_units[1], share, last);
    Reddo2dEditShare shares[5];
    for (unsigned int place = 0u; place < 5u; place += 1u)
    {
        const unsigned int at = 2u * place;
        shares[place] = (Reddo2dEditShare){{(3u * curve) + 1u, (3u * curve) + 2u, 3u * next, (3u * next) + 1u},
                                           {first[at], first[at + 1u], last[at], last[at + 1u]}};
    }
    const unsigned int nearer = (share < 0.5f) ? ((3u * curve) + 1u) : ((3u * next) + 1u);
    unsigned int numbers[REDDO2D_EDIT_VERTICES];
    unsigned int weights[REDDO2D_EDIT_VERTICES];
    edit_vertices_walked(from, numbers, weights);
    edit_vertices_emptied(args->vertices_out, from);
    int put = 1;
    for (unsigned int knot = 0u; knot < knots; knot += 1u)
    {
        const unsigned int before = 3u * knot;
        const float *const before_place = (knot == next) ? &split[8] : &from->world[2u * before];
        const float *const after_place = (knot == curve) ? &split[0] : &from->world[2u * (before + 2u)];
        edit_share_put(args, (knot == next) ? shares[4] : (Reddo2dEditShare){{before}, {1.0f}});
        put = put && edit_knot_put(args, numbers, weights, before, before_place);
        edit_share_kept(args, before + 1u);
        put = put && edit_knot_put(args, numbers, weights, before + 1u, &from->world[2u * (before + 1u)]);
        edit_share_put(args, (knot == curve) ? shares[0] : (Reddo2dEditShare){{before + 2u}, {1.0f}});
        put = put && edit_knot_put(args, numbers, weights, before + 2u, after_place);
        for (unsigned int added = 0u; (knot == curve) && (added < 3u); added += 1u)
        {
            edit_share_put(args, shares[1u + added]);
            put = put && edit_knot_put(args, numbers, weights, nearer, &split[2u + (2u * added)]);
        }
    }
    return put;
}

int reddo2d_edit_vertex_deleted(const Reddo2dEditCfg *args)
{
    const Reddo2dEditVertices *const from = args->vertices_read;
    const int path = from->type == REDDO2D_ATTACHMENT_PATH;
    const unsigned int gone = path ? 3u : 1u;
    const unsigned int least = path ? 6u : 3u;
    if ((args->vertex >= from->vertices) || ((from->vertices - gone) < least))
    {
        return 0;
    }
    const unsigned int first = path ? ((args->vertex / 3u) * 3u) : args->vertex;
    unsigned int numbers[REDDO2D_EDIT_VERTICES];
    unsigned int weights[REDDO2D_EDIT_VERTICES];
    edit_vertices_walked(from, numbers, weights);
    edit_vertices_emptied(args->vertices_out, from);
    int put = 1;
    for (unsigned int vertex = 0u; vertex < from->vertices; vertex += 1u)
    {
        const int kept = (vertex < first) || (vertex >= (first + gone));
        if (kept)
        {
            edit_share_kept(args, vertex);
            put = put && edit_vertex_put(args->vertices_out, from, vertex, numbers[vertex], weights[vertex]);
        }
    }
    return put;
}

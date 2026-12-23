// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_contact.c: the contact of two hulls. The edge with the greatest gap is the reference edge, and its way out is
// the unit. The edge of the other hull that faces it most is the incident edge. The span of the reference edge cuts the
// incident edge, and each end that stays is a point.
//
// Two shapes with no area have no edge between them where they lie on one line, and two corners have none either. There
// the nearest two ends give the point, and the line between them is the unit. All values are whole, so that each target
// gives the same values
#include "physics_contact.h"
#include "physics_internal.h"

// 1/16 of a pixel. The second hull gives the reference edge only where its gap is greater by more than this. That
// keeps the same edge from step to step. An end lies past an edge only by more than this, as a turn rounds each place
#define CONTACT_ENDS_APART 4096

// the end of a feature that comes from two ends, before the bits of the ends
#define CONTACT_FEATURE_ENDS 4u

#define CONTACT_FINE (1LL << PHYSICS_FINE_SHIFT)

// the edges of a hull: the unit out of each edge in 2.30, and its length in 16.16
typedef struct
{
    embed_i64 out_x[PHYSICS_HULL_POINTS];
    embed_i64 out_y[PHYSICS_HULL_POINTS];
    embed_i64 length[PHYSICS_HULL_POINTS];
    unsigned int count;
} ContactEdges;

// a hull with its edges, and the edge that the contact takes. A hull of one point has no edge, and its point stands as
// a single end of the edge 0
typedef struct
{
    const PhysicsHull *hull;
    const ContactEdges *edges;
    unsigned int edge;
} ContactSide;

// The nearest two ends of two edges: which end of each, and the line from the first to the second. Then come the length
// of the line in 16.16 and its unit in 2.30
typedef struct
{
    unsigned int end;
    unsigned int other_end;
    embed_i64 across;
    embed_i64 down;
    embed_i64 length;
    embed_i64 unit[2];
} ContactEnds;

// the nearest places of two hulls: the square of the way between them, the way, and the unit from the first hull to the
// second
typedef struct
{
    embed_u64 square;
    embed_i64 length;
    embed_i64 unit[2];
} ContactNearest;

static void contact_edges(const PhysicsHull *hull, ContactEdges *edges)
{
    // two points have two edges, one for each side. One point has none
    edges->count = (hull->count > 1u) ? hull->count : 0u;
    for (unsigned int at = 0u; at < edges->count; at += 1u)
    {
        const unsigned int next = ((at + 1u) < hull->count) ? (at + 1u) : 0u;
        embed_i64 unit[2];
        edges->length[at] = physics_unit((embed_i64)hull->x[next] - (embed_i64)hull->x[at],
                                         (embed_i64)hull->y[next] - (embed_i64)hull->y[at], unit);
        // the points go clockwise on the screen, and thus the way out is the edge turned a quarter back
        edges->out_x[at] = unit[1];
        edges->out_y[at] = -unit[0];
    }
}

// The gap in 16.16 of the place `across`, `down` from the start of the edge `edge`, along the way out of the edge
static embed_i64 contact_out(const ContactEdges *edges, unsigned int edge, embed_i64 across, embed_i64 down)
{
    // two sides inside 2^31 times a unit of 2^30 sum below 2^62
    return ((across * edges->out_x[edge]) + (down * edges->out_y[edge])) / CONTACT_FINE;
}

// The way in 16.16 of the place `across`, `down` from the start of the edge `edge`, along the edge. The edge goes a
// quarter on from its way out
static embed_i64 contact_along(const ContactEdges *edges, unsigned int edge, embed_i64 across, embed_i64 down)
{
    // two sides inside 2^31 times a unit of 2^30 sum below 2^62
    return ((down * edges->out_x[edge]) - (across * edges->out_y[edge])) / CONTACT_FINE;
}

// The edge of `hull` with the greatest gap to `other` into `edge`. The answer is that gap in 16.16, or the minus of
// PHYSICS_WORD_MOST for a hull with no edge
static embed_i64 contact_gap(const PhysicsHull *hull, const ContactEdges *edges, const PhysicsHull *other,
                             unsigned int *edge)
{
    embed_i64 best = -PHYSICS_WORD_MOST;
    *edge = 0u;
    for (unsigned int at = 0u; at < edges->count; at += 1u)
    {
        embed_i64 least = PHYSICS_WORD_MOST;
        for (unsigned int point = 0u; point < other->count; point += 1u)
        {
            const embed_i64 gap = contact_out(edges, at, (embed_i64)other->x[point] - (embed_i64)hull->x[at],
                                              (embed_i64)other->y[point] - (embed_i64)hull->y[at]);
            least = (gap < least) ? gap : least;
        }
        *edge = (least > best) ? at : *edge;
        best = (least > best) ? least : best;
    }
    return best;
}

// The edge of a hull that faces the unit `out_x`, `out_y` most. The two edges of a hull of two points have the same two
// ends. Such a hull gives its edge 0, and its ends keep their names where the hull leans from side to side
static unsigned int contact_facing(const ContactEdges *edges, embed_i64 out_x, embed_i64 out_y)
{
    unsigned int facing = 0u;
    embed_i64 least = 0;
    const unsigned int count = (edges->count > 2u) ? edges->count : 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // each product of two units is 2^60 at most, and their sum fits 62 bits
        const embed_i64 turned = (edges->out_x[at] * out_x) + (edges->out_y[at] * out_y);
        facing = (turned < least) ? at : facing;
        least = (turned < least) ? turned : least;
    }
    return facing;
}

// the count of the ends of an edge of `side`: 2, or 1 for a hull of one point
static unsigned int contact_ends_count(const ContactSide *side)
{
    return (side->hull->count > 1u) ? 2u : 1u;
}

// the point of the hull of `side` at the end `end` of its edge
static unsigned int contact_end_at(const ContactSide *side, unsigned int end)
{
    const unsigned int point = side->edge + end;
    return (point < side->hull->count) ? point : 0u;
}

// How far the place `across`, `down` from the end `end` of the edge of `side` lies past that end, in 16.16. A value
// below 0 is a place beside the edge. A hull of one point gives 0
static embed_i64 contact_past(const ContactSide *side, unsigned int end, embed_i64 across, embed_i64 down)
{
    if (side->edges->count == 0u)
    {
        return 0;
    }
    const embed_i64 along = contact_along(side->edges, side->edge, across, down);
    return (end == 0u) ? -along : along;
}

// The nearest two ends of the edges of `side` and `other` into `ends`. The answer is 1 where each of the two is the
// nearest place of its edge to the other one, else 0. Two edges that are level at an end give 0, as they have a side
// between them
static unsigned int contact_ends_nearest(const ContactSide *side, const ContactSide *other, ContactEnds *ends)
{
    embed_u64 least = 0ULL;
    *ends = (ContactEnds){0};
    for (unsigned int end = 0u; end < contact_ends_count(side); end += 1u)
    {
        const unsigned int point = contact_end_at(side, end);
        for (unsigned int other_end = 0u; other_end < contact_ends_count(other); other_end += 1u)
        {
            const unsigned int other_point = contact_end_at(other, other_end);
            const embed_i64 across = (embed_i64)other->hull->x[other_point] - (embed_i64)side->hull->x[point];
            const embed_i64 down = (embed_i64)other->hull->y[other_point] - (embed_i64)side->hull->y[point];
            // each square is 2^62 at most, and their sum fits a word without a sign
            const embed_u64 square = (embed_u64)(across * across) + (embed_u64)(down * down);
            if (((end + other_end) == 0u) || (square < least))
            {
                least = square;
                ends->end = end;
                ends->other_end = other_end;
                ends->across = across;
                ends->down = down;
            }
        }
    }
    ends->length = physics_unit(ends->across, ends->down, ends->unit);
    const embed_i64 past = contact_past(side, ends->end, ends->across, ends->down);
    const embed_i64 other_past = contact_past(other, ends->other_end, -ends->across, -ends->down);
    return (unsigned int)((past >= 0) && (other_past >= 0) &&
                          ((past > CONTACT_ENDS_APART) || (other_past > CONTACT_ENDS_APART)));
}

// the place `at` moved along the unit `unit` by `way` in 16.16. The place fits 32 bits, as it lies between two hulls
static embed_i32 contact_moved(embed_i64 at, embed_i64 unit, embed_i64 way)
{
    return (embed_i32)(at + ((unit * way) / CONTACT_FINE));
}

// The point of the nearest two ends `ends` into `manifold`, and the count of the points. The reference side is `side`
static unsigned int contact_single(const ContactSide *side, const ContactSide *other, const ContactEnds *ends,
                                   embed_i64 margin, embed_u32 feature, PhysicsManifold *manifold)
{
    const embed_i64 radius = side->hull->radius;
    const embed_i64 other_radius = other->hull->radius;
    const embed_i64 separation = ends->length - radius - other_radius;
    if (separation > margin)
    {
        return 0u;
    }
    const unsigned int point = contact_end_at(side, ends->end);
    const embed_i64 way = (radius + ends->length - other_radius) / 2;
    manifold->normal_x = ends->unit[0];
    manifold->normal_y = ends->unit[1];
    // the gap is below the margin and above the minus of the two radii, and it fits 32 bits
    manifold->point[0] =
        (PhysicsContactPoint){.x = contact_moved(side->hull->x[point], ends->unit[0], way),
                              .y = contact_moved(side->hull->y[point], ends->unit[1], way),
                              .separation = (embed_i32)separation,
                              .feature = feature | CONTACT_FEATURE_ENDS | ends->end | (ends->other_end << 1u)};
    return 1u;
}

// The points of the incident edge of `other` that the span of the reference edge of `side` keeps, into `manifold`, and
// their count. An edge with both ends past one end of the span keeps its end with the least gap. Thus two hulls that
// touch have a point
static unsigned int contact_cut(const ContactSide *side, const ContactSide *other, embed_i64 margin, embed_u32 feature,
                                PhysicsManifold *manifold)
{
    const ContactEdges *const edges = side->edges;
    const unsigned int edge = side->edge;
    const embed_i64 start_x = side->hull->x[edge];
    const embed_i64 start_y = side->hull->y[edge];
    const embed_i64 span = edges->length[edge];
    const unsigned int ends = contact_ends_count(other);
    embed_i64 place_x[PHYSICS_CONTACT_POINTS];
    embed_i64 place_y[PHYSICS_CONTACT_POINTS];
    embed_i64 along[PHYSICS_CONTACT_POINTS];
    embed_i64 gap[PHYSICS_CONTACT_POINTS];
    for (unsigned int end = 0u; end < PHYSICS_CONTACT_POINTS; end += 1u)
    {
        // a hull of one point has its one end two times
        const unsigned int point = contact_end_at(other, (end < ends) ? end : 0u);
        place_x[end] = other->hull->x[point];
        place_y[end] = other->hull->y[point];
        along[end] = contact_along(edges, edge, place_x[end] - start_x, place_y[end] - start_y);
        gap[end] = contact_out(edges, edge, place_x[end] - start_x, place_y[end] - start_y);
    }
    // an end that lies past the span by no more than CONTACT_ENDS_APART stays where it is
    const embed_i64 low = -CONTACT_ENDS_APART;
    const embed_i64 high = span + CONTACT_ENDS_APART;
    const unsigned int outside =
        (unsigned int)(((along[0] < low) && (along[1] < low)) || ((along[0] > high) && (along[1] > high)));
    const unsigned int nearer = (gap[1] < gap[0]) ? 1u : 0u;
    const embed_i64 radius = side->hull->radius;
    const embed_i64 other_radius = other->hull->radius;
    unsigned int count = 0u;
    manifold->normal_x = edges->out_x[edge];
    manifold->normal_y = edges->out_y[edge];
    for (unsigned int end = 0u; end < ends; end += 1u)
    {
        const unsigned int far = 1u - end;
        const embed_i64 bound = (along[end] < 0) ? 0 : span;
        const unsigned int inside = (unsigned int)((along[end] >= low) && (along[end] <= high));
        // the other end must lie on the other side of the bound, or the cut is that end itself
        const unsigned int crossed =
            (along[end] < 0) ? (unsigned int)(along[far] > 0) : (unsigned int)(along[far] < span);
        const unsigned int kept = (outside != 0u) ? (unsigned int)(end == nearer) : (inside | crossed);
        embed_i64 x = place_x[end];
        embed_i64 y = place_y[end];
        if ((outside == 0u) && (inside == 0u) && (crossed != 0u))
        {
            // a side below 2^31 times a way along the edge below 2^31 fits 62 bits, and the ends differ along the edge
            x += ((place_x[far] - x) * (bound - along[end])) / (along[far] - along[end]);
            y += ((place_y[far] - y) * (bound - along[end])) / (along[far] - along[end]);
        }
        const embed_i64 out = contact_out(edges, edge, x - start_x, y - start_y);
        const embed_i64 separation = out - radius - other_radius;
        if ((kept != 0u) && (separation <= margin))
        {
            const embed_i64 way = (radius - other_radius - out) / 2;
            // the gap is below the margin, and the hulls lie less than 32768 pixels apart
            manifold->point[count] = (PhysicsContactPoint){.x = contact_moved(x, edges->out_x[edge], way),
                                                           .y = contact_moved(y, edges->out_y[edge], way),
                                                           .separation = (embed_i32)separation,
                                                           .feature = feature | end};
            count += 1u;
        }
    }
    return count;
}

unsigned int physics_contact_touched(const PhysicsContactCfg *args)
{
    PhysicsManifold *const manifold = args->manifold_out;
    *manifold = (PhysicsManifold){0};
    ContactEdges one_edges;
    ContactEdges other_edges;
    contact_edges(args->one, &one_edges);
    contact_edges(args->other, &other_edges);
    ContactSide one = {.hull = args->one, .edges = &one_edges};
    ContactSide other = {.hull = args->other, .edges = &other_edges};
    const embed_i64 one_gap = contact_gap(args->one, &one_edges, args->other, &one.edge);
    const embed_i64 other_gap = contact_gap(args->other, &other_edges, args->one, &other.edge);
    const unsigned int turned = (unsigned int)(other_gap > (one_gap + CONTACT_ENDS_APART));
    const embed_i64 gap = (turned != 0u) ? other_gap : one_gap;
    const embed_i64 radii = (embed_i64)args->one->radius + (embed_i64)args->other->radius;
    if ((gap - radii) > args->margin)
    {
        return 0u;
    }
    const ContactSide *const reference = (turned != 0u) ? &other : &one;
    ContactSide *const incident = (turned != 0u) ? &one : &other;
    const unsigned int circles = (unsigned int)((one_edges.count + other_edges.count) == 0u);
    if (circles == 0u)
    {
        incident->edge = contact_facing(incident->edges, reference->edges->out_x[reference->edge],
                                        reference->edges->out_y[reference->edge]);
    }
    const embed_u32 feature = (turned << 24u) | (reference->edge << 16u) | (incident->edge << 8u);
    // Two polygons that overlap have ends too, and those give no unit of their contact. Two hulls with no area are
    // their one edge, and the nearest ends hold for each gap
    const unsigned int thin = (unsigned int)((args->one->count <= 2u) && (args->other->count <= 2u));
    ContactEnds ends;
    const unsigned int nearest = contact_ends_nearest(reference, incident, &ends);
    if ((circles != 0u) && (ends.length == 0))
    {
        // two circles at one place part along the way up on the screen, which has the minus sign
        ends.unit[1] = -CONTACT_FINE;
    }
    const unsigned int single = circles | (nearest & (thin | (unsigned int)(gap > 0)));
    manifold->count = (single != 0u) ? contact_single(reference, incident, &ends, args->margin, feature, manifold)
                                     : contact_cut(reference, incident, args->margin, feature, manifold);
    const embed_i64 sign = (turned != 0u) ? -1 : 1;
    manifold->normal_x *= sign;
    manifold->normal_y *= sign;
    return manifold->count;
}

// The nearest place of each edge of `side` to each point of `other` taken into `nearest`, where it is nearer. `sign` is
// 1 where `side` is the first hull, and -1 where it is the second
static void contact_sides(const ContactSide *side, const PhysicsHull *other, embed_i64 sign, ContactNearest *nearest)
{
    for (unsigned int at = 0u; at < side->edges->count; at += 1u)
    {
        for (unsigned int point = 0u; point < other->count; point += 1u)
        {
            const embed_i64 across = (embed_i64)other->x[point] - (embed_i64)side->hull->x[at];
            const embed_i64 down = (embed_i64)other->y[point] - (embed_i64)side->hull->y[at];
            const embed_i64 along = contact_along(side->edges, at, across, down);
            const embed_i64 out = contact_out(side->edges, at, across, down);
            // a point behind an edge is nearer to another edge
            const unsigned int beside =
                (unsigned int)((along >= 0) && (along <= side->edges->length[at]) && (out >= 0));
            // a gap below 2^32 has a square inside a word without a sign
            const embed_u64 square = (embed_u64)out * (embed_u64)out;
            if ((beside != 0u) && (square < nearest->square))
            {
                *nearest = (ContactNearest){.square = square,
                                            .length = out,
                                            .unit = {sign * side->edges->out_x[at], sign * side->edges->out_y[at]}};
            }
        }
    }
}

// the way between each point of `one` and each point of `other` taken into `nearest`, where it is nearer
static void contact_points(const PhysicsHull *one, const PhysicsHull *other, ContactNearest *nearest)
{
    embed_i64 across = 0;
    embed_i64 down = 0;
    unsigned int found = 0u;
    for (unsigned int point = 0u; point < one->count; point += 1u)
    {
        for (unsigned int other_point = 0u; other_point < other->count; other_point += 1u)
        {
            const embed_i64 way_x = (embed_i64)other->x[other_point] - (embed_i64)one->x[point];
            const embed_i64 way_y = (embed_i64)other->y[other_point] - (embed_i64)one->y[point];
            // each square is 2^62 at most, and their sum fits a word without a sign
            const embed_u64 square = (embed_u64)(way_x * way_x) + (embed_u64)(way_y * way_y);
            if (square < nearest->square)
            {
                nearest->square = square;
                across = way_x;
                down = way_y;
                found = 1u;
            }
        }
    }
    if (found != 0u)
    {
        nearest->length = physics_unit(across, down, nearest->unit);
    }
}

embed_i32 physics_contact_apart(const PhysicsContactCfg *args)
{
    ContactEdges one_edges;
    ContactEdges other_edges;
    contact_edges(args->one, &one_edges);
    contact_edges(args->other, &other_edges);
    ContactSide one = {.hull = args->one, .edges = &one_edges};
    ContactSide other = {.hull = args->other, .edges = &other_edges};
    unsigned int edge = 0u;
    const embed_i64 one_gap = contact_gap(args->one, &one_edges, args->other, &edge);
    const embed_i64 other_gap = contact_gap(args->other, &other_edges, args->one, &edge);
    // two hulls with no area have one edge each, the edge 0. The unit of a long edge rounds, and the nearest ends then
    // part two segments near one line from two that cross
    const unsigned int thin = (unsigned int)((args->one->count <= 2u) && (args->other->count <= 2u));
    const unsigned int edged = (unsigned int)((one_edges.count + other_edges.count) != 0u);
    ContactEnds ends;
    const unsigned int parted = thin & contact_ends_nearest(&one, &other, &ends);
    // each edge has a point of the other hull behind it, and thus the hulls overlap with no regard to their radii
    if ((edged != 0u) && (parted == 0u) && (one_gap < 0) && (other_gap < 0))
    {
        args->unit_out[0] = 0;
        args->unit_out[1] = 0;
        return 0;
    }
    ContactNearest nearest = {.square = ~0ULL};
    contact_sides(&one, args->other, 1, &nearest);
    contact_sides(&other, args->one, -1, &nearest);
    contact_points(args->one, args->other, &nearest);
    args->unit_out[0] = (nearest.length > 0) ? nearest.unit[0] : 0;
    args->unit_out[1] = (nearest.length > 0) ? nearest.unit[1] : 0;
    const embed_i64 gap = nearest.length - (embed_i64)args->one->radius - (embed_i64)args->other->radius;
    const embed_i64 inside = (gap < PHYSICS_WORD_MOST) ? gap : PHYSICS_WORD_MOST;
    // the gap is kept from 0 to the most of 32 bits
    return (embed_i32)((inside > 0) ? inside : 0);
}

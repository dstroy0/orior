// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_compose.c: shapes joined into one. Each edge has a cut where another edge meets it. A piece between two cuts
// stays where the result of the operations differs between its two sides. The pieces that stay join at their ends into
// paths.
//
// A cut is an exact fraction of its edge, and each test on it is exact. Only the place of a cut in 16.16 rounds. The
// round depends on the place alone, and thus each edge through one place gives the same end. As many pieces then go
// into each end as go out of it, and each path closes with no tolerance
#include "physics_compose.h"
#include "memoria_operor/memoria_operor.h"
#include "physics_internal.h"

// a part of an edge from its start: `over` over `under`, with `under` above 0. The two are below 2^63
typedef struct
{
    embed_i64 over;
    embed_i64 under;
} ComposeShare;

// a place along an edge where another edge meets it, or an end of the edge
typedef struct
{
    ComposeShare share;
    unsigned int edge;
} ComposeCut;

// A piece of an edge that stays, with the inside of the result on its right. It has its two ends in 16.16, its edge,
// and 1 where a path has it
typedef struct
{
    embed_i32 x0;
    embed_i32 y0;
    embed_i32 x1;
    embed_i32 y1;
    unsigned int edge;
    unsigned int used;
} ComposePiece;

typedef struct
{
    embed_i32 x;
    embed_i32 y;
} ComposePoint;

_Static_assert(EMBED_SIZEOF(ComposePiece) <= EMBED_SIZEOF(ComposeCut), "the pieces must fit the room of the cuts");
_Static_assert(EMBED_SIZEOF(ComposePoint) <= EMBED_SIZEOF(ComposeCut), "the points must fit the room of the cuts");

// the two halves of the cell, each with room for each cut
typedef struct
{
    PhysicsComposeEdge edges[PHYSICS_COMPOSE_EDGES];
    ComposeCut *cuts;
    unsigned int cuts_count;
    ComposePiece *pieces;
    unsigned int pieces_count;
    ComposePoint *points;
} ComposeWork;

// an edge can have two cuts from each other edge, and the two of its own ends
static unsigned long long compose_most(unsigned int edges_count)
{
    return 2ULL * (unsigned long long)edges_count * (unsigned long long)edges_count;
}

unsigned long long physics_compose_bytes(const PhysicsComposeCfg *args)
{
    return 2ULL * compose_most(args->edges_count) * (unsigned long long)EMBED_SIZEOF(ComposeCut);
}

// the order of the product of `one` and `one_by` and the product of `other` and `other_by`, each in 128 bits
static int compose_products_order(embed_u64 one, embed_u64 one_by, embed_u64 other, embed_u64 other_by)
{
    embed_u64 high[2];
    embed_u64 low[2];
    const embed_u64 left[2] = {one, other};
    const embed_u64 right[2] = {one_by, other_by};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        const embed_u64 low_part = (left[at] & PHYSICS_LOW_MASK) * (right[at] & PHYSICS_LOW_MASK);
        // a product of two values of 32 bits plus a value of 32 bits fits 64 bits
        const embed_u64 first = ((left[at] >> 32u) * (right[at] & PHYSICS_LOW_MASK)) + (low_part >> 32u);
        const embed_u64 second = ((left[at] & PHYSICS_LOW_MASK) * (right[at] >> 32u)) + (first & PHYSICS_LOW_MASK);
        high[at] = ((left[at] >> 32u) * (right[at] >> 32u)) + (first >> 32u) + (second >> 32u);
        low[at] = (second << 32u) | (low_part & PHYSICS_LOW_MASK);
    }
    const int high_order = (high[0] < high[1]) ? -1 : (int)(high[0] > high[1]);
    const int low_order = (low[0] < low[1]) ? -1 : (int)(low[0] > low[1]);
    return (high_order != 0) ? high_order : low_order;
}

// the order of two shares, -1 where `one` is the lesser one
static int compose_share_order(const ComposeShare *one, const ComposeShare *other)
{
    if ((one->over < 0) != (other->over < 0))
    {
        return (one->over < 0) ? -1 : 1;
    }
    const int below = (int)(one->over < 0);
    // a magnitude below 2^63 fits a word without a sign
    const embed_u64 one_over = (embed_u64)((below != 0) ? -one->over : one->over);
    const embed_u64 other_over = (embed_u64)((below != 0) ? -other->over : other->over);
    const int order = compose_products_order(one_over, (embed_u64)other->under, other_over, (embed_u64)one->under);
    return (below != 0) ? -order : order;
}

// the order of two cuts: by their edge, then along it
static int compose_cut_order(const void *left, const void *right)
{
    const ComposeCut *const one = left;
    const ComposeCut *const other = right;
    if (one->edge != other->edge)
    {
        return (one->edge < other->edge) ? -1 : 1;
    }
    return compose_share_order(&one->share, &other->share);
}

static int compose_place_order(embed_i32 x, embed_i32 y, embed_i32 other_x, embed_i32 other_y)
{
    const int across = (x < other_x) ? -1 : (int)(x > other_x);
    const int down = (y < other_y) ? -1 : (int)(y > other_y);
    return (across != 0) ? across : down;
}

// the order of two pieces by their starts, across and then down
static int compose_piece_order(const void *left, const void *right)
{
    const ComposePiece *const one = left;
    const ComposePiece *const other = right;
    return compose_place_order(one->x0, one->y0, other->x0, other->y0);
}

static unsigned int compose_empty(const PhysicsComposeEdge *edge)
{
    return (unsigned int)((edge->x0 == edge->x1) && (edge->y0 == edge->y1));
}

// The cross product of the edge `edge` and the way from its start to `x`, `y`. It is above 0 to the right of the edge.
// Each side is below 2^31, each product below 2^62, and their difference fits 63 bits
static embed_i64 compose_side(const PhysicsComposeEdge *edge, embed_i32 x, embed_i32 y)
{
    return (((embed_i64)edge->x1 - edge->x0) * ((embed_i64)y - edge->y0)) -
           (((embed_i64)edge->y1 - edge->y0) * ((embed_i64)x - edge->x0));
}

// the part of `edge` where the line of `other` meets its line. The two lines are not parallel
static ComposeShare compose_met(const PhysicsComposeEdge *edge, const PhysicsComposeEdge *other)
{
    const embed_i64 way_x = (embed_i64)other->x1 - other->x0;
    const embed_i64 way_y = (embed_i64)other->y1 - other->y0;
    // each cross product of ways below 2^31 fits 63 bits
    const embed_i64 under = (((embed_i64)edge->x1 - edge->x0) * way_y) - (((embed_i64)edge->y1 - edge->y0) * way_x);
    const embed_i64 over = (((embed_i64)other->x0 - edge->x0) * way_y) - (((embed_i64)other->y0 - edge->y0) * way_x);
    return (under < 0) ? (ComposeShare){.over = -over, .under = -under} : (ComposeShare){.over = over, .under = under};
}

// the part of `edge` at the place `x`, `y` on its line, from the longer of its two sides
static ComposeShare compose_share(const PhysicsComposeEdge *edge, embed_i32 x, embed_i32 y)
{
    const embed_i64 way_x = (embed_i64)edge->x1 - edge->x0;
    const embed_i64 way_y = (embed_i64)edge->y1 - edge->y0;
    const unsigned int across = (unsigned int)(((way_x < 0) ? -way_x : way_x) >= ((way_y < 0) ? -way_y : way_y));
    const embed_i64 under = (across != 0u) ? way_x : way_y;
    const embed_i64 over = (across != 0u) ? ((embed_i64)x - edge->x0) : ((embed_i64)y - edge->y0);
    return (under < 0) ? (ComposeShare){.over = -over, .under = -under} : (ComposeShare){.over = over, .under = under};
}

// The part `share` of the way `way`, to the nearest whole. A half goes up, for a way of each sign. The part is from 0
// to 1 and the way below 2^31. The quotient takes one bit of the way at a time, and thus the rest stays below 2^63
static embed_i64 compose_part(embed_i64 way, const ComposeShare *share)
{
    // the share of a cut is not below 0, and a magnitude below 2^31 fits a word without a sign
    const embed_u64 over = (embed_u64)share->over;
    const embed_u64 under = (embed_u64)share->under;
    const embed_u64 size = (embed_u64)((way < 0) ? -way : way);
    embed_u64 rest = 0ULL;
    embed_u64 part = 0ULL;
    for (unsigned int bit = 31u; bit != 0u; bit -= 1u)
    {
        rest *= 2ULL;
        const embed_u64 twice = (embed_u64)(rest >= under);
        rest -= twice * under;
        rest += ((size >> (bit - 1u)) & 1ULL) * over;
        const embed_u64 more = (embed_u64)(rest >= under);
        rest -= more * under;
        part = (2ULL * part) + twice + more;
    }
    const embed_u64 up = (embed_u64)((way < 0) ? ((2ULL * rest) > under) : ((2ULL * rest) >= under));
    // the part is at most 2^31, and it fits a word with a sign
    const embed_i64 whole = (embed_i64)(part + up);
    return (way < 0) ? -whole : whole;
}

// the place in 16.16 of the part `share` of `edge`. It lies between the two ends, and thus it fits 32 bits
static ComposePoint compose_place(const PhysicsComposeEdge *edge, const ComposeShare *share)
{
    return (ComposePoint){.x = (embed_i32)(edge->x0 + compose_part((embed_i64)edge->x1 - edge->x0, share)),
                          .y = (embed_i32)(edge->y0 + compose_part((embed_i64)edge->y1 - edge->y0, share))};
}

// the square of the way between two places. Each side is below 2^31, and the sum fits a word without a sign
static embed_u64 compose_square(embed_i64 x, embed_i64 y, embed_i64 other_x, embed_i64 other_y)
{
    return (embed_u64)((x - other_x) * (x - other_x)) + (embed_u64)((y - other_y) * (y - other_y));
}

// The place `x`, `y` moved to the nearest end of the first `count` edges, where that end is within `reach`
static void compose_moved(const PhysicsComposeEdge *edges, unsigned int count, embed_i32 reach, embed_i32 *x,
                          embed_i32 *y)
{
    const embed_i32 from_x = *x;
    const embed_i32 from_y = *y;
    // the square of a distance below 2^31 fits a word without a sign
    embed_u64 least = ((embed_u64)((embed_i64)reach * reach)) + 1ULL;
    // each end of an edge is the start of another one, as the paths close
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const embed_u64 square = compose_square(from_x, from_y, edges[at].x0, edges[at].y0);
        if (square < least)
        {
            least = square;
            *x = edges[at].x0;
            *y = edges[at].y0;
        }
    }
}

// The edges of the call into the work, with the vertices of the shapes that are close to each other at one place
static void compose_edges(ComposeWork *work, const PhysicsComposeCfg *args)
{
    unsigned int before = 0u;
    for (unsigned int at = 0u; at < args->edges_count; at += 1u)
    {
        PhysicsComposeEdge edge = args->edges[at];
        // the edges of the shapes before this one
        before = ((at != 0u) && (args->edges[at - 1u].shape != edge.shape)) ? at : before;
        if (args->offset_distance > 0)
        {
            compose_moved(work->edges, before, args->offset_distance, &edge.x0, &edge.y0);
            compose_moved(work->edges, before, args->offset_distance, &edge.x1, &edge.y1);
        }
        work->edges[at] = edge;
    }
}

// the part `share` of the edge `edge` as the next cut, where it lies on the edge
static void compose_cut(ComposeWork *work, unsigned int edge, ComposeShare share)
{
    work->cuts[work->cuts_count] = (ComposeCut){.share = share, .edge = edge};
    work->cuts_count += (unsigned int)((share.over >= 0) && (share.over <= share.under));
}

// The cuts of each edge: its two ends, and each place where another edge meets it, in the order along the edge. An edge
// on the same line gives its two ends
static void compose_cuts(ComposeWork *work, unsigned int edges_count, ComposeCut *scratch)
{
    work->cuts_count = 0u;
    for (unsigned int at = 0u; at < edges_count; at += 1u)
    {
        const PhysicsComposeEdge *const edge = &work->edges[at];
        if (compose_empty(edge) != 0u)
        {
            continue;
        }
        compose_cut(work, at, (ComposeShare){.over = 0, .under = 1});
        compose_cut(work, at, (ComposeShare){.over = 1, .under = 1});
        for (unsigned int next = 0u; next < edges_count; next += 1u)
        {
            const PhysicsComposeEdge *const other = &work->edges[next];
            const embed_i64 start = compose_side(edge, other->x0, other->y0);
            const embed_i64 end = compose_side(edge, other->x1, other->y1);
            if ((next == at) || (compose_empty(other) != 0u))
            {
                continue;
            }
            if ((start == 0) && (end == 0))
            {
                compose_cut(work, at, compose_share(edge, other->x0, other->y0));
                compose_cut(work, at, compose_share(edge, other->x1, other->y1));
            }
            else if (((start <= 0) && (end >= 0)) || ((start >= 0) && (end <= 0)))
            {
                compose_cut(work, at, compose_met(edge, other));
            }
        }
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = work->cuts, .scratch = scratch, .count = work->cuts_count,
                     .bytes = EMBED_SIZEOF(ComposeCut), .order = compose_cut_order);
}

static unsigned int compose_applied(unsigned int operation, unsigned int result, unsigned int inside)
{
    switch (operation)
    {
    case PHYSICS_COMPOSE_INTERSECT:
        return result & inside;
    case PHYSICS_COMPOSE_DIFFERENCE:
        return result & (inside ^ 1u);
    case PHYSICS_COMPOSE_FLIP:
        return result ^ inside;
    default:
        return result | inside;
    }
}

// The result of the operations beside the piece of the edge `edge` that ends at `end`. It has 1 for the inside on its
// right, and 2 for the inside on its left. The line from the piece along its edge counts the edges of each shape that
// it crosses. To the right of the edge, a place on its line is to the left of that line. To the left of the edge, it is
// to the right. No edge meets the piece between its two cuts, and thus the end gives what the line crosses
static unsigned int compose_sides(const ComposeWork *work, const PhysicsComposeCfg *args, unsigned int edge,
                                  const ComposeShare *end)
{
    const PhysicsComposeEdge *const from = &work->edges[edge];
    unsigned int right = 0u;
    unsigned int left = 0u;
    unsigned int at = 0u;
    for (unsigned int shape = 0u; shape < args->shapes; shape += 1u)
    {
        unsigned int right_inside = 0u;
        unsigned int left_inside = 0u;
        for (; (at < args->edges_count) && (work->edges[at].shape == shape); at += 1u)
        {
            const PhysicsComposeEdge *const other = &work->edges[at];
            const embed_i64 start_side = compose_side(from, other->x0, other->y0);
            const embed_i64 end_side = compose_side(from, other->x1, other->y1);
            const unsigned int right_crosses = (unsigned int)((start_side > 0) != (end_side > 0));
            const unsigned int left_crosses = (unsigned int)((start_side >= 0) != (end_side >= 0));
            if ((right_crosses | left_crosses) != 0u)
            {
                const ComposeShare met = compose_met(from, other);
                const unsigned int past = (unsigned int)(compose_share_order(&met, end) >= 0);
                right_inside ^= right_crosses & past;
                left_inside ^= left_crosses & past;
            }
        }
        right = compose_applied(args->operation[shape], right, right_inside);
        left = compose_applied(args->operation[shape], left, left_inside);
    }
    return right | (left << 1u);
}

// 1 where an edge before `edge` lies over its piece from `start` to `end`. That edge gives the piece
static unsigned int compose_covered(const ComposeWork *work, unsigned int edge, const ComposeShare *start,
                                    const ComposeShare *end)
{
    const PhysicsComposeEdge *const from = &work->edges[edge];
    unsigned int covered = 0u;
    for (unsigned int at = 0u; (at < edge) && (covered == 0u); at += 1u)
    {
        const PhysicsComposeEdge *const other = &work->edges[at];
        if ((compose_side(from, other->x0, other->y0) == 0) && (compose_side(from, other->x1, other->y1) == 0))
        {
            const ComposeShare one = compose_share(from, other->x0, other->y0);
            const ComposeShare two = compose_share(from, other->x1, other->y1);
            const unsigned int forward = (unsigned int)(compose_share_order(&one, &two) <= 0);
            covered = (unsigned int)((compose_share_order((forward != 0u) ? &one : &two, start) <= 0) &&
                                     (compose_share_order((forward != 0u) ? &two : &one, end) >= 0));
        }
    }
    return covered;
}

// The pieces that stay, sorted by their starts. A piece whose two ends round to one place goes
static void compose_pieces(ComposeWork *work, const PhysicsComposeCfg *args, ComposePiece *scratch)
{
    work->pieces_count = 0u;
    for (unsigned int at = 1u; at < work->cuts_count; at += 1u)
    {
        const ComposeCut *const start = &work->cuts[at - 1u];
        const ComposeCut *const end = &work->cuts[at];
        if (start->edge != end->edge)
        {
            continue;
        }
        const PhysicsComposeEdge *const edge = &work->edges[end->edge];
        const ComposePoint from = compose_place(edge, &start->share);
        const ComposePoint to = compose_place(edge, &end->share);
        if (((from.x == to.x) && (from.y == to.y)) ||
            (compose_covered(work, end->edge, &start->share, &end->share) != 0u))
        {
            continue;
        }
        const unsigned int sides = compose_sides(work, args, end->edge, &end->share);
        const ComposePoint first = (sides == 1u) ? from : to;
        const ComposePoint last = (sides == 1u) ? to : from;
        work->pieces[work->pieces_count] =
            (ComposePiece){.x0 = first.x, .y0 = first.y, .x1 = last.x, .y1 = last.y, .edge = end->edge};
        work->pieces_count += (unsigned int)((sides == 1u) || (sides == 2u));
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = work->pieces, .scratch = scratch, .count = work->pieces_count,
                     .bytes = EMBED_SIZEOF(ComposePiece), .order = compose_piece_order);
}

// The piece that goes on from the end of the piece `at`, or the count of the pieces for none. Of several, the
// answer turns to the right the most. The inside at the end then has a path of its own
static unsigned int compose_next(const ComposeWork *work, unsigned int at)
{
    const ComposePiece *const piece = &work->pieces[at];
    unsigned int low = 0u;
    unsigned int high = work->pieces_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const ComposePiece *const other = &work->pieces[middle];
        const unsigned int before = (unsigned int)(compose_place_order(other->x0, other->y0, piece->x1, piece->y1) < 0);
        low = (before != 0u) ? (middle + 1u) : low;
        high = (before != 0u) ? high : middle;
    }
    const embed_i64 back_x = (embed_i64)piece->x0 - piece->x1;
    const embed_i64 back_y = (embed_i64)piece->y0 - piece->y1;
    unsigned int best = work->pieces_count;
    embed_i64 best_x = 0;
    embed_i64 best_y = 0;
    for (unsigned int next = low;
         (next < work->pieces_count) && (work->pieces[next].x0 == piece->x1) && (work->pieces[next].y0 == piece->y1);
         next += 1u)
    {
        const ComposePiece *const other = &work->pieces[next];
        const embed_i64 way_x = (embed_i64)other->x1 - other->x0;
        const embed_i64 way_y = (embed_i64)other->y1 - other->y0;
        if ((other->used == 0u) &&
            ((best == work->pieces_count) || (physics_between(best_x, best_y, back_x, back_y, way_x, way_y) != 0u)))
        {
            best = next;
            best_x = way_x;
            best_y = way_y;
        }
    }
    return best;
}

// The path from the piece `first` round to it again into the points, and their count into `count_out`. Two pieces of
// one edge have no point between them. The answer is 1, or 0 where no piece goes on from an end
static unsigned int compose_traced(ComposeWork *work, unsigned int first, unsigned int *count_out)
{
    unsigned int count = 0u;
    unsigned int at = first;
    do
    {
        const unsigned int next = compose_next(work, at);
        if (next == work->pieces_count)
        {
            return 0u;
        }
        ComposePiece *const piece = &work->pieces[next];
        piece->used = 1u;
        work->points[count] = (ComposePoint){.x = piece->x0, .y = piece->y0};
        count += (unsigned int)(piece->edge != work->pieces[at].edge);
        at = next;
    } while (at != first);
    *count_out = count;
    return 1u;
}

// The `count` points at `points` with no point on the straight line of its neighbors, and none twice. The answer is the
// count that stays, or 0 where fewer than 3 stay
static unsigned int compose_straight(ComposePoint *points, unsigned int count)
{
    unsigned int left = count;
    unsigned int gone = 1u;
    while ((gone != 0u) && (left >= 3u))
    {
        unsigned int kept = 0u;
        for (unsigned int at = 0u; at < left; at += 1u)
        {
            const ComposePoint point = points[at];
            const ComposePoint before = (kept != 0u) ? points[kept - 1u] : points[left - 1u];
            const ComposePoint after = ((at + 1u) < left) ? points[at + 1u] : points[0];
            // each side is below 2^31, and the cross product fits 63 bits
            const embed_i64 cross = (((embed_i64)point.x - before.x) * ((embed_i64)after.y - point.y)) -
                                    (((embed_i64)point.y - before.y) * ((embed_i64)after.x - point.x));
            points[kept] = point;
            kept += (unsigned int)(cross != 0);
        }
        gone = left - kept;
        left = kept;
    }
    return (left >= 3u) ? left : 0u;
}

// The `count` points at `points` with no point nearer than `distance` to the point before it. The answer is the count
// that stays
static unsigned int compose_thinned(ComposePoint *points, unsigned int count, embed_i32 distance)
{
    if ((distance <= 0) || (count == 0u))
    {
        return count;
    }
    // the square of a distance below 2^31 fits a word without a sign
    const embed_u64 least = (embed_u64)((embed_i64)distance * distance);
    unsigned int kept = 1u;
    for (unsigned int at = 1u; at < count; at += 1u)
    {
        const ComposePoint before = points[kept - 1u];
        const ComposePoint point = points[at];
        points[kept] = point;
        kept += (unsigned int)(compose_square(point.x, point.y, before.x, before.y) >= least);
    }
    // the first point comes after the last one, and it stays
    while ((kept > 1u) && (compose_square(points[kept - 1u].x, points[kept - 1u].y, points[0].x, points[0].y) < least))
    {
        kept -= 1u;
    }
    return kept;
}

unsigned int physics_compose_outlined(const PhysicsComposeCfg *args)
{
    *args->count_out = 0u;
    *args->paths_out = 0u;
    if (args->edges_count > PHYSICS_COMPOSE_EDGES)
    {
        return 0u;
    }
    // The first half of the cell has the cuts, and the second half the pieces. Each half is the scratch of the sort of
    // the other one. The points of one path take the first half after the last sort
    ComposeCut *const cuts = args->cell;
    void *const second = &cuts[compose_most(args->edges_count)];
    ComposeWork work;
    work.cuts = cuts;
    work.pieces = second;
    work.points = args->cell;
    compose_edges(&work, args);
    compose_cuts(&work, args->edges_count, second);
    compose_pieces(&work, args, args->cell);
    unsigned int filled = 0u;
    unsigned int paths = 0u;
    for (unsigned int first = 0u; first < work.pieces_count; first += 1u)
    {
        unsigned int count = 0u;
        if (work.pieces[first].used != 0u)
        {
            continue;
        }
        if (compose_traced(&work, first, &count) == 0u)
        {
            return 0u;
        }
        count = compose_straight(work.points, count);
        count = compose_straight(work.points, compose_thinned(work.points, count, args->vertex_distance));
        if (count == 0u)
        {
            continue;
        }
        if ((count > (args->room - filled)) || (paths == args->paths_room))
        {
            return 0u;
        }
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            args->x_out[filled + at] = work.points[at].x;
            args->y_out[filled + at] = work.points[at].y;
        }
        filled += count;
        args->path_end_out[paths] = filled;
        paths += 1u;
    }
    *args->count_out = filled;
    *args->paths_out = paths;
    return 1u;
}

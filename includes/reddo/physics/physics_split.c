// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_split.c: an outline with its holes as convex hulls. A line joins each hole to the outline, and one ring then
// goes round all of it. Each ear of the ring is a triangle. Two pieces that share an edge become one where the joined
// piece is convex.
//
// Each test is the sign of a cross product of places in 1/16 of a pixel, which 64 bits hold exactly. Each triangle has
// an area above 0, and their sum goes round each place as the paths do. Thus a ring that the ears use up has hulls that
// cover the outline once and no hole
#include "physics_split.h"
#include "memoria_operor/memoria_operor.h"
#include "physics_internal.h"

// a place in 16.16 as 1/16 of a pixel, and the least place of 32 bits
#define SPLIT_COARSE 4096
#define SPLIT_LOWEST 2147483648LL
#define SPLIT_PATHS (PHYSICS_SPLIT_HOLES + 1u)
// Each corner can lie on one edge, which then takes a corner there. Each hole adds two corners for the line that joins
// it. A ring of n corners has fewer than n triangles
#define SPLIT_WALK (2u * PHYSICS_SPLIT_POINTS)
#define SPLIT_RING (SPLIT_WALK + (2u * PHYSICS_SPLIT_HOLES))
// the bits that each product of a cross product and a dot product gives up
#define SPLIT_ANGLE_SHIFT 20u

_Static_assert(SPLIT_RING < 65536u, "the place of a corner must fit an unsigned short");

// a corner of a path: its place in 1/16 of a pixel, its point in the call, and its neighbors along the path
typedef struct
{
    embed_i32 x;
    embed_i32 y;
    unsigned short point;
    unsigned short before;
    unsigned short after;
} SplitCorner;

// a convex piece: its corners, clockwise on the screen
typedef struct
{
    unsigned short corner[PHYSICS_HULL_POINTS];
    unsigned int count;
} SplitPiece;

// The tables of one split. The walk has the corners of each path in their order, the outline clockwise and each hole
// the other way. A corner that lies on an edge of a path stands in the walk of that path too
typedef struct
{
    SplitCorner corners[PHYSICS_SPLIT_POINTS];
    unsigned int corners_count;
    unsigned short walk[SPLIT_WALK];
    unsigned int walk_end[SPLIT_PATHS];
    unsigned short ring[SPLIT_RING];
    unsigned int ring_count;
    unsigned short spare[SPLIT_RING];
    SplitPiece pieces[SPLIT_RING];
    unsigned int pieces_count;
} SplitWork;

// The line that joins a hole to the ring: the place in the ring, the place in the walk, and the square of its length
typedef struct
{
    unsigned int ring_at;
    unsigned int walk_at;
    embed_i64 square;
} SplitJoin;

static unsigned int split_next(unsigned int at, unsigned int count)
{
    return ((at + 1u) < count) ? (at + 1u) : 0u;
}

static unsigned int split_before(unsigned int at, unsigned int count)
{
    return (at != 0u) ? (at - 1u) : (count - 1u);
}

// The cross product of the way from `from` to `to` and the way from `from` to `other`. It is above 0 where `other` lies
// to the right of the way. A side is below 2^20, and thus the product is below 2^41
static embed_i64 split_cross(const SplitCorner *from, const SplitCorner *to, const SplitCorner *other)
{
    return (((embed_i64)to->x - from->x) * ((embed_i64)other->y - from->y)) -
           (((embed_i64)to->y - from->y) * ((embed_i64)other->x - from->x));
}

// the dot product of the way from `from` to `to` and the way from `from` to `other`, inside 2^41
static embed_i64 split_dot(const SplitCorner *from, const SplitCorner *to, const SplitCorner *other)
{
    return (((embed_i64)to->x - from->x) * ((embed_i64)other->x - from->x)) +
           (((embed_i64)to->y - from->y) * ((embed_i64)other->y - from->y));
}

static unsigned int split_same(const SplitCorner *one, const SplitCorner *other)
{
    return (unsigned int)((one->x == other->x) && (one->y == other->y));
}

// 1 where `place` lies on the line from `from` to `to`, between the two and at neither
static unsigned int split_on(const SplitCorner *from, const SplitCorner *to, const SplitCorner *place)
{
    return (unsigned int)((split_cross(from, to, place) == 0) && (split_dot(place, from, to) < 0));
}

// 1 where the way from `center` to `place` lies inside the clockwise turn from `from` to `to` about `center`
static unsigned int split_between(const SplitCorner *center, const SplitCorner *from, const SplitCorner *to,
                                  const SplitCorner *place)
{
    return physics_between((embed_i64)from->x - center->x, (embed_i64)from->y - center->y, (embed_i64)to->x - center->x,
                           (embed_i64)to->y - center->y, (embed_i64)place->x - center->x,
                           (embed_i64)place->y - center->y);
}

// 1 where `one` and `other` lie in the same direction from `center`
static unsigned int split_one_way(const SplitCorner *center, const SplitCorner *one, const SplitCorner *other)
{
    return (unsigned int)((split_cross(center, one, other) == 0) && (split_dot(center, one, other) > 0));
}

// 1 where the two lines cross at a place that is an end of neither
static unsigned int split_over(const SplitCorner *from, const SplitCorner *to, const SplitCorner *other_from,
                               const SplitCorner *other_to)
{
    const embed_i64 start = split_cross(from, to, other_from);
    const embed_i64 end = split_cross(from, to, other_to);
    const embed_i64 other_start = split_cross(other_from, other_to, from);
    const embed_i64 other_end = split_cross(other_from, other_to, to);
    return (unsigned int)((((start < 0) && (end > 0)) || ((start > 0) && (end < 0))) &&
                          (((other_start < 0) && (other_end > 0)) || ((other_start > 0) && (other_end < 0))));
}

static SplitCorner split_corner(const PhysicsSplitCfg *args, unsigned int point)
{
    // A place of 32 bits counts from the least one, and so each cell of the grid has one size. The point is below
    // PHYSICS_SPLIT_POINTS and fits an unsigned short
    return (SplitCorner){.x = (embed_i32)(((embed_i64)args->x[point] + SPLIT_LOWEST) / SPLIT_COARSE),
                         .y = (embed_i32)(((embed_i64)args->y[point] + SPLIT_LOWEST) / SPLIT_COARSE),
                         .point = (unsigned short)point};
}

// The points from `first` up to `end` as the corners of the path `path`, with its way round. The answer is 1, or 0
// where fewer than 3 corners stay
static unsigned int split_path_taken(SplitWork *work, const PhysicsSplitCfg *args, unsigned int first, unsigned int end,
                                     unsigned int path)
{
    unsigned int apart = 0u;
    if ((end > args->count) || (end < (first + 3u)))
    {
        return 0u;
    }
    for (unsigned int at = first; at < end; at += 1u)
    {
        const SplitCorner corner = split_corner(args, at);
        const SplitCorner before = split_corner(args, (at != first) ? (at - 1u) : (end - 1u));
        // each place of a table of the work is below SPLIT_RING, and it fits an unsigned short
        work->ring[apart] = (unsigned short)at;
        apart += 1u - split_same(&corner, &before);
    }
    unsigned int count = 0u;
    embed_i64 twice = 0;
    const SplitCorner start = split_corner(args, first);
    for (unsigned int at = 0u; at < apart; at += 1u)
    {
        const SplitCorner corner = split_corner(args, work->ring[at]);
        const SplitCorner before = split_corner(args, work->ring[split_before(at, apart)]);
        const SplitCorner after = split_corner(args, work->ring[split_next(at, apart)]);
        // 256 products below 2^41 sum below 2^50
        twice += split_cross(&start, &corner, &after);
        work->spare[count] = work->ring[at];
        count += 1u - split_on(&before, &after, &corner);
    }
    if (count < 3u)
    {
        return 0u;
    }
    const unsigned int turned = (unsigned int)((path == 0u) ? (twice < 0) : (twice > 0));
    const unsigned int base = work->corners_count;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        SplitCorner corner = split_corner(args, work->spare[(turned != 0u) ? ((count - 1u) - at) : at]);
        corner.before = (unsigned short)(base + split_before(at, count));
        corner.after = (unsigned short)(base + split_next(at, count));
        work->corners[base + at] = corner;
    }
    work->corners_count += count;
    work->walk_end[path] = work->corners_count;
    return 1u;
}

// 1 where the path crosses the edge from `edge` at the corner `corner`, or lies on that edge. The edge counts with its
// start and without its end, and so each part of a path counts once
static unsigned int split_corner_crossed(const SplitWork *work, const SplitCorner *corner, const SplitCorner *edge)
{
    const SplitCorner *const to = &work->corners[edge->after];
    const unsigned int starts = split_same(corner, edge);
    if ((starts == 0u) && (split_on(edge, to, corner) == 0u))
    {
        return 0u;
    }
    const SplitCorner *const from = (starts != 0u) ? &work->corners[edge->before] : edge;
    const SplitCorner *const before = &work->corners[corner->before];
    const SplitCorner *const after = &work->corners[corner->after];
    const unsigned int on = split_one_way(corner, before, from) | split_one_way(corner, before, to) |
                            split_one_way(corner, after, from) | split_one_way(corner, after, to);
    return on | (split_between(corner, after, before, from) ^ split_between(corner, after, before, to));
}

// 1 where two edges cross, or lie on each other
static unsigned int split_crossed(const SplitWork *work)
{
    for (unsigned int at = 0u; at < work->corners_count; at += 1u)
    {
        const SplitCorner *const corner = &work->corners[at];
        const SplitCorner *const after = &work->corners[corner->after];
        unsigned int crossed = split_one_way(corner, &work->corners[corner->before], after);
        for (unsigned int other = 0u; other < work->corners_count; other += 1u)
        {
            const SplitCorner *const edge = &work->corners[other];
            crossed |= (other != at) ? split_corner_crossed(work, corner, edge) : 0u;
            crossed |= (other > at) ? split_over(corner, after, edge, &work->corners[edge->after]) : 0u;
        }
        if (crossed != 0u)
        {
            return 1u;
        }
    }
    return 0u;
}

// The walk of each path. An edge that a corner of another part touches takes that corner, in the order along the edge.
// No two edges that do not cross go through one place inside both, and thus the walk has its room
static void split_walked(SplitWork *work, unsigned int paths)
{
    unsigned int count = 0u;
    unsigned int at = 0u;
    for (unsigned int path = 0u; path < paths; path += 1u)
    {
        const unsigned int end = work->walk_end[path];
        for (; at < end; at += 1u)
        {
            const SplitCorner *const edge = &work->corners[at];
            const SplitCorner *const to = &work->corners[edge->after];
            unsigned int last = at;
            unsigned int nearest = at;
            do
            {
                // each corner is below PHYSICS_SPLIT_POINTS and fits an unsigned short
                work->walk[count] = (unsigned short)nearest;
                count += 1u;
                last = nearest;
                for (unsigned int other = 0u; other < work->corners_count; other += 1u)
                {
                    // the corner past the last one that has no other corner before it
                    const SplitCorner *const limit = (nearest == last) ? to : &work->corners[nearest];
                    nearest = (split_on(&work->corners[last], limit, &work->corners[other]) != 0u) ? other : nearest;
                }
            } while (nearest != last);
        }
        work->walk_end[path] = count;
    }
}

// 1 where the line from `from` to `to` crosses an edge of the `count` corners at `ring`, or goes over one of them
static unsigned int split_blocked(const SplitWork *work, const unsigned short *ring, unsigned int count,
                                  const SplitCorner *from, const SplitCorner *to)
{
    unsigned int blocked = 0u;
    for (unsigned int at = 0u; (at < count) && (blocked == 0u); at += 1u)
    {
        const SplitCorner *const corner = &work->corners[ring[at]];
        const SplitCorner *const after = &work->corners[ring[split_next(at, count)]];
        blocked = split_on(from, to, corner) | split_over(from, to, corner, after);
    }
    return blocked;
}

// 1 where the line `join` from the hole `path` to the ring lies inside the outline and crosses no edge. `joined` has a
// bit for each hole that the ring has
static unsigned int split_joins(const SplitWork *work, unsigned int paths, embed_u64 joined, unsigned int path,
                                const SplitJoin *join)
{
    const unsigned int first = work->walk_end[path - 1u];
    const unsigned int count = work->walk_end[path] - first;
    const unsigned int at = join->walk_at - first;
    const SplitCorner *const corner = &work->corners[work->walk[join->walk_at]];
    const SplitCorner *const before = &work->corners[work->walk[first + split_before(at, count)]];
    const SplitCorner *const after = &work->corners[work->walk[first + split_next(at, count)]];
    const SplitCorner *const to = &work->corners[work->ring[join->ring_at]];
    const SplitCorner *const to_before = &work->corners[work->ring[split_before(join->ring_at, work->ring_count)]];
    const SplitCorner *const to_after = &work->corners[work->ring[split_next(join->ring_at, work->ring_count)]];
    if (join->square == 0)
    {
        // two corners at one place join with no line, where the hole lies inside the corner of the ring
        return split_between(to, to_after, to_before, after);
    }
    if ((split_between(to, to_after, to_before, corner) == 0u) || (split_between(corner, after, before, to) == 0u) ||
        (split_blocked(work, work->ring, work->ring_count, corner, to) != 0u))
    {
        return 0u;
    }
    unsigned int blocked = 0u;
    for (unsigned int other = 1u; (other < paths) && (blocked == 0u); other += 1u)
    {
        const unsigned int start = work->walk_end[other - 1u];
        const unsigned int apart = (unsigned int)((joined >> other) & 1ULL) ^ 1u;
        blocked =
            (apart != 0u) ? split_blocked(work, &work->walk[start], work->walk_end[other] - start, corner, to) : 0u;
    }
    return blocked ^ 1u;
}

// The ring with the hole `path` in it, over the line `join`. The ring goes along the line, round the hole and back. Two
// corners at one place have no line, and the ring then goes round the hole from the corner that it has
static void split_joined(SplitWork *work, unsigned int path, const SplitJoin *join)
{
    const unsigned int first = work->walk_end[path - 1u];
    const unsigned int count = work->walk_end[path] - first;
    const unsigned int line = (unsigned int)(join->square != 0);
    const unsigned int kept = join->ring_at + 1u;
    unsigned int filled = kept;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = work->spare, .src = work->ring,
               .bytes = kept * EMBED_SIZEOF(work->ring[0]));
    for (unsigned int at = 1u - line; at <= count; at += 1u)
    {
        work->spare[filled] = work->walk[first + (((join->walk_at - first) + at) % count)];
        filled += 1u;
    }
    work->spare[filled] = work->ring[join->ring_at];
    filled += line;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &work->spare[filled], .src = &work->ring[kept],
               .bytes = (work->ring_count - kept) * EMBED_SIZEOF(work->ring[0]));
    work->ring_count += filled - kept;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = work->ring, .src = work->spare,
               .bytes = work->ring_count * EMBED_SIZEOF(work->ring[0]));
}

// The ring of the outline with each hole joined to it. The hole with the corner furthest to the right goes first, and
// thus no hole that waits lies between that corner and the ring. The answer is 1, or 0 for a hole that no line joins
static unsigned int split_ringed(SplitWork *work, unsigned int paths)
{
    embed_u64 joined = 1ULL;
    work->ring_count = work->walk_end[0];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = work->ring, .src = work->walk,
               .bytes = work->ring_count * EMBED_SIZEOF(work->ring[0]));
    for (unsigned int turn = 1u; turn < paths; turn += 1u)
    {
        SplitJoin best = {.square = -1};
        unsigned int path = 0u;
        embed_i32 furthest = -1;
        for (unsigned int other = 1u; other < paths; other += 1u)
        {
            for (unsigned int at = work->walk_end[other - 1u]; at < work->walk_end[other]; at += 1u)
            {
                const embed_i32 x = work->corners[work->walk[at]].x;
                if ((((joined >> other) & 1ULL) == 0ULL) && (x > furthest))
                {
                    furthest = x;
                    path = other;
                    best.walk_at = at;
                }
            }
        }
        const SplitCorner *const corner = &work->corners[work->walk[best.walk_at]];
        for (unsigned int at = 0u; at < work->ring_count; at += 1u)
        {
            const SplitCorner *const to = &work->corners[work->ring[at]];
            const SplitJoin join = {.ring_at = at, .walk_at = best.walk_at, .square = split_dot(corner, to, to)};
            const unsigned int nearer = (unsigned int)((best.square < 0) || (join.square < best.square));
            best = ((nearer != 0u) && (split_joins(work, paths, joined, path, &join) != 0u)) ? join : best;
        }
        if (best.square < 0)
        {
            return 0u;
        }
        split_joined(work, path, &best);
        joined |= 1ULL << path;
    }
    return 1u;
}

// the cross product at the corner `at` of the ring, above 0 for a convex corner
static embed_i64 split_ring_cross(const SplitWork *work, unsigned int at)
{
    return split_cross(&work->corners[work->ring[split_before(at, work->ring_count)]], &work->corners[work->ring[at]],
                       &work->corners[work->ring[split_next(at, work->ring_count)]]);
}

// 1 where the corner `at` of the ring is an ear. An ear is convex, no other corner lies in its triangle, and no edge
// crosses the line that cuts it. A corner at the place of a corner of the triangle does not count
static unsigned int split_ear(const SplitWork *work, unsigned int at)
{
    const SplitCorner *const from = &work->corners[work->ring[split_before(at, work->ring_count)]];
    const SplitCorner *const tip = &work->corners[work->ring[at]];
    const SplitCorner *const to = &work->corners[work->ring[split_next(at, work->ring_count)]];
    unsigned int ear = (unsigned int)(split_cross(from, tip, to) > 0);
    for (unsigned int other = 0u; (other < work->ring_count) && (ear != 0u); other += 1u)
    {
        const SplitCorner *const corner = &work->corners[work->ring[other]];
        const SplitCorner *const after = &work->corners[work->ring[split_next(other, work->ring_count)]];
        const unsigned int within =
            (unsigned int)((split_cross(from, tip, corner) >= 0) && (split_cross(tip, to, corner) >= 0) &&
                           (split_cross(to, from, corner) >= 0));
        const unsigned int shared = split_same(corner, from) | split_same(corner, tip) | split_same(corner, to);
        ear = ((within & (shared ^ 1u)) | split_over(from, to, corner, after)) ^ 1u;
    }
    return ear;
}

// 1 where the ring goes back on itself at the corner `at`, or stays at the place of the corner before it
static unsigned int split_spike(const SplitWork *work, unsigned int at)
{
    const SplitCorner *const before = &work->corners[work->ring[split_before(at, work->ring_count)]];
    const SplitCorner *const tip = &work->corners[work->ring[at]];
    const SplitCorner *const after = &work->corners[work->ring[split_next(at, work->ring_count)]];
    return split_one_way(tip, before, after) | split_same(tip, before);
}

// The ears of the ring as the pieces, the first ear in the order of the ring each time. A corner where the ring goes
// back on itself has no area. It goes before each ear, as the two ways of the ring there have no side between them. A
// corner on a straight side goes only where no ear is there. The answer is 1, or 0 where the ring does not go round its
// area once
static unsigned int split_eared(SplitWork *work)
{
    work->pieces_count = 0u;
    while (work->ring_count >= 3u)
    {
        const unsigned int count = work->ring_count;
        unsigned int spike = 0u;
        while ((spike < count) && (split_spike(work, spike) == 0u))
        {
            spike += 1u;
        }
        unsigned int ear = (spike < count) ? count : 0u;
        while ((ear < count) && (split_ear(work, ear) == 0u))
        {
            ear += 1u;
        }
        if (ear < count)
        {
            work->pieces[work->pieces_count] = (SplitPiece){
                .corner = {work->ring[split_before(ear, count)], work->ring[ear], work->ring[split_next(ear, count)]},
                .count = 3u};
            work->pieces_count += 1u;
        }
        unsigned int at = (spike < ear) ? spike : ear;
        if (at == count)
        {
            at = 0u;
            while ((at < count) && (split_ring_cross(work, at) != 0))
            {
                at += 1u;
            }
        }
        if (at == count)
        {
            return 0u;
        }
        EMBED_CALL(memor.move_down, MemoriaCfg, .dst = &work->ring[at], .src = &work->ring[at + 1u],
                   .bytes = ((count - at) - 1u) * EMBED_SIZEOF(work->ring[0]));
        work->ring_count -= 1u;
    }
    return 1u;
}

// The edge that the pieces `one` and `other` share, one way in each: the place of its start in `one` into `at`, and in
// `other` into `other_at`. The answer is 1, or 0 where they share none
static unsigned int split_shared(const SplitWork *work, const SplitPiece *one, const SplitPiece *other,
                                 unsigned int *at, unsigned int *other_at)
{
    for (unsigned int side = 0u; side < one->count; side += 1u)
    {
        const SplitCorner *const from = &work->corners[one->corner[side]];
        const SplitCorner *const to = &work->corners[one->corner[split_next(side, one->count)]];
        for (unsigned int other_side = 0u; other_side < other->count; other_side += 1u)
        {
            if ((split_same(to, &work->corners[other->corner[other_side]]) &
                 split_same(from, &work->corners[other->corner[split_next(other_side, other->count)]])) != 0u)
            {
                *at = side;
                *other_at = other_side;
                return 1u;
            }
        }
    }
    return 0u;
}

// The triangles `one` and `other` with the other diagonal, where their two angles over the shared edge sum past pi. The
// answer is 1 where the diagonal changes. The sine of the sum is a product of each cross product with the other dot
// product. Each rounds toward 0, and thus a sum below 0 is one of the exact values too, and the changes end
static unsigned int split_flipped(const SplitWork *work, SplitPiece *one, SplitPiece *other)
{
    unsigned int at = 0u;
    unsigned int other_at = 0u;
    if (split_shared(work, one, other, &at, &other_at) == 0u)
    {
        return 0u;
    }
    const unsigned short from = one->corner[at];
    const unsigned short to = one->corner[(at + 1u) % 3u];
    const unsigned short tip = one->corner[(at + 2u) % 3u];
    const unsigned short other_tip = other->corner[(other_at + 2u) % 3u];
    const SplitCorner *const start = &work->corners[from];
    const SplitCorner *const end = &work->corners[to];
    const SplitCorner *const near_tip = &work->corners[tip];
    const SplitCorner *const far_tip = &work->corners[other_tip];
    // a cross product of a triangle is below 2^40 and a dot product below 2^41, and so each product fits 61 bits
    const embed_i64 sine =
        physics_scaled(split_cross(near_tip, start, end), split_dot(far_tip, start, end), SPLIT_ANGLE_SHIFT) +
        physics_scaled(split_cross(far_tip, end, start), split_dot(near_tip, start, end), SPLIT_ANGLE_SHIFT);
    if (sine >= 0)
    {
        return 0u;
    }
    *one = (SplitPiece){.corner = {from, other_tip, tip}, .count = 3u};
    *other = (SplitPiece){.corner = {other_tip, to, tip}, .count = 3u};
    return 1u;
}

// each diagonal as the one that gives the greater least angle
static void split_delaunay(SplitWork *work)
{
    unsigned int changed = 1u;
    while (changed != 0u)
    {
        changed = 0u;
        for (unsigned int one = 0u; one < work->pieces_count; one += 1u)
        {
            for (unsigned int other = one + 1u; other < work->pieces_count; other += 1u)
            {
                changed |= split_flipped(work, &work->pieces[one], &work->pieces[other]);
            }
        }
    }
}

// The pieces `one` and `other` as one piece into `one`, where they share an edge, and the joined piece is convex and
// has its room. The answer is 1, or 0 with `one` as it is
static unsigned int split_merged(const SplitWork *work, SplitPiece *one, const SplitPiece *other)
{
    unsigned int at = 0u;
    unsigned int other_at = 0u;
    if (((one->count + other->count) > (PHYSICS_HULL_POINTS + 2u)) ||
        (split_shared(work, one, other, &at, &other_at) == 0u))
    {
        return 0u;
    }
    SplitPiece joined = {.count = (one->count + other->count) - 2u};
    for (unsigned int part = 0u; part < joined.count; part += 1u)
    {
        // the corners of `one` from the end of the edge round to its start, then those of `other` past that start
        joined.corner[part] = (part < one->count) ? one->corner[(at + 1u + part) % one->count]
                                                  : other->corner[(other_at + 2u + (part - one->count)) % other->count];
    }
    for (unsigned int part = 0u; part < joined.count; part += 1u)
    {
        const unsigned int next = split_next(part, joined.count);
        if (split_cross(&work->corners[joined.corner[part]], &work->corners[joined.corner[next]],
                        &work->corners[joined.corner[split_next(next, joined.count)]]) < 0)
        {
            return 0u;
        }
    }
    *one = joined;
    return 1u;
}

static void split_pieces_joined(SplitWork *work)
{
    for (unsigned int one = 0u; one < work->pieces_count; one += 1u)
    {
        unsigned int other = one + 1u;
        while (other < work->pieces_count)
        {
            if (split_merged(work, &work->pieces[one], &work->pieces[other]) != 0u)
            {
                work->pieces_count -= 1u;
                work->pieces[other] = work->pieces[work->pieces_count];
                other = one + 1u;
            }
            else
            {
                other += 1u;
            }
        }
    }
}

// The hull `hull` with no point nearer than 1/16 of a pixel to the point before it on both axes, and with each cross
// product above 0. Two places in two cells of the grid can be nearer than a cell, and the side between them then goes
// another way in 16.16. A hull with fewer than 3 points left has no area, and its count is 0
static void split_hull_kept(PhysicsHull *hull)
{
    unsigned int gone = 1u;
    while ((gone != 0u) && (hull->count >= 3u))
    {
        const unsigned int count = hull->count;
        unsigned int kept = 0u;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            const embed_i32 x = hull->x[at];
            const embed_i32 y = hull->y[at];
            const unsigned int before = (kept != 0u) ? (kept - 1u) : (count - 1u);
            const unsigned int after = split_next(at, count);
            // each side is below 2^31, and the cross product fits 63 bits
            const embed_i64 across = (embed_i64)x - hull->x[before];
            const embed_i64 down = (embed_i64)y - hull->y[before];
            const embed_i64 cross =
                (across * ((embed_i64)hull->y[after] - y)) - (down * ((embed_i64)hull->x[after] - x));
            const int apart = (across >= SPLIT_COARSE) || (across <= -SPLIT_COARSE) || (down >= SPLIT_COARSE) ||
                              (down <= -SPLIT_COARSE);
            hull->x[kept] = x;
            hull->y[kept] = y;
            kept += (unsigned int)(apart && (cross > 0));
        }
        gone = count - kept;
        hull->count = kept;
    }
    hull->count = (hull->count >= 3u) ? hull->count : 0u;
}

// The hull of `piece` in the places of the call. A corner on a straight side goes. A piece with no area in 16.16 has a
// count of 0
static PhysicsHull split_hull(const SplitWork *work, const PhysicsSplitCfg *args, const SplitPiece *piece)
{
    PhysicsHull hull = {.radius = args->radius};
    for (unsigned int at = 0u; at < piece->count; at += 1u)
    {
        const SplitCorner *const corner = &work->corners[piece->corner[at]];
        const embed_i64 cross = split_cross(&work->corners[piece->corner[split_before(at, piece->count)]], corner,
                                            &work->corners[piece->corner[split_next(at, piece->count)]]);
        if (cross != 0)
        {
            hull.x[hull.count] = args->x[corner->point];
            hull.y[hull.count] = args->y[corner->point];
            hull.count += 1u;
        }
    }
    split_hull_kept(&hull);
    return hull;
}

unsigned int physics_split_hulls(const PhysicsSplitCfg *args)
{
    *args->hulls_count_out = 0u;
    if ((args->count > PHYSICS_SPLIT_POINTS) || (args->paths > SPLIT_PATHS))
    {
        return PHYSICS_SPLIT_FULL;
    }
    SplitWork work;
    work.corners_count = 0u;
    unsigned int first = 0u;
    for (unsigned int path = 0u; path < args->paths; path += 1u)
    {
        if (split_path_taken(&work, args, first, args->path_end[path], path) == 0u)
        {
            return PHYSICS_SPLIT_FEW;
        }
        first = args->path_end[path];
    }
    if (args->paths == 0u)
    {
        return PHYSICS_SPLIT_FEW;
    }
    if (split_crossed(&work) != 0u)
    {
        return PHYSICS_SPLIT_CROSSED;
    }
    split_walked(&work, args->paths);
    if ((split_ringed(&work, args->paths) == 0u) || (split_eared(&work) == 0u))
    {
        return PHYSICS_SPLIT_CROSSED;
    }
    if (args->delaunay != 0u)
    {
        split_delaunay(&work);
    }
    split_pieces_joined(&work);
    unsigned int made = 0u;
    for (unsigned int at = 0u; at < work.pieces_count; at += 1u)
    {
        const PhysicsHull hull = split_hull(&work, args, &work.pieces[at]);
        if (hull.count == 0u)
        {
            continue;
        }
        if (made == args->room)
        {
            return PHYSICS_SPLIT_FULL;
        }
        args->hulls_out[made] = hull;
        made += 1u;
    }
    *args->hulls_count_out = made;
    return PHYSICS_SPLIT_DONE;
}

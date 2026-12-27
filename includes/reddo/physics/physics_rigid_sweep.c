// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_rigid_sweep.c: the continuous collision of the bodies. A dynamic body is fast where its move of a step passes
// half of the least half width of its pieces. Each of its pieces then goes the whole move once more, against the other
// bodies at their places after the step. The body stops at its first impact, with its angle and its speeds. The next
// step makes the contact there, and it takes the speed.
//
// A hit counts where the move toward the surface passes that same bound. A body thus slides along its floor, and a body
// that starts in an overlap goes on. A platform lets a body through as its contact does. The table is static at the
// bounds of the bodies, as a world steps on one thread
#include "memoria_operor/memoria_operor.h"
#include "physics_cast.h"
#include "physics_rigid_internal.h"

#define SWEEP_FINE (1LL << PHYSICS_FINE_SHIFT)

// The ways of the fast bodies. `x` and `y` are the places of the rows before the step. `least` is the bound of the move
// of a fast row in 16.16, and `fraction` is the part of its move in 2.30 that it keeps. `box` holds the boxes of the
// whole moves of its pieces, and `boxed` names their pieces
typedef struct
{
    embed_i32 x[PHYSICS_RIGID_BODIES];
    embed_i32 y[PHYSICS_RIGID_BODIES];
    embed_i64 least[PHYSICS_RIGID_BODIES];
    embed_i64 fraction[PHYSICS_RIGID_BODIES];
    RigidBoxed boxed[PHYSICS_RIGID_PIECES];
    PhysicsBox box[PHYSICS_RIGID_PIECES];
    PhysicsBox spare[PHYSICS_RIGID_PIECES];
    unsigned int count;
} RigidWays;

static RigidWays s_ways;

void rigid_ways_begun(const PhysicsRigid *rigid)
{
    const embed_word bytes = rigid->count * EMBED_SIZEOF(embed_i32);
    (void)EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_ways.x, .src = rigid->x, .bytes = bytes);
    (void)EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_ways.y, .src = rigid->y, .bytes = bytes);
}

// The half of the least width of `hull` in 16.16, with its radius. The least width of a polygon is across an edge of it
static embed_i64 sweep_half_width(const PhysicsHull *hull)
{
    embed_i64 least = (hull->count > 2u) ? PHYSICS_WORD_MOST : 0;
    const unsigned int edges = (hull->count > 2u) ? hull->count : 0u;
    for (unsigned int edge = 0u; edge < edges; edge += 1u)
    {
        const unsigned int next = ((edge + 1u) < hull->count) ? (edge + 1u) : 0u;
        embed_i64 unit[2];
        (void)physics_unit((embed_i64)hull->x[next] - (embed_i64)hull->x[edge],
                           (embed_i64)hull->y[next] - (embed_i64)hull->y[edge], unit);
        embed_i64 width = 0;
        for (unsigned int point = 0u; point < hull->count; point += 1u)
        {
            // a side inside 2^31 times a unit of 2^30 fits 61 bits. The points of a clockwise hull have a way of 0 or
            // more
            const embed_i64 across = (embed_i64)hull->x[point] - (embed_i64)hull->x[edge];
            const embed_i64 down = (embed_i64)hull->y[point] - (embed_i64)hull->y[edge];
            const embed_i64 way = ((down * unit[0]) - (across * unit[1])) / SWEEP_FINE;
            width = (way > width) ? way : width;
        }
        least = (width < least) ? width : least;
    }
    return (least / 2) + hull->radius;
}

// The box of the piece `piece` of the row `row` over its whole move into the table. The box has half of the margin of a
// contact round it, and thus a piece with no width has one too. The answer is 1, or 0 past the table
static unsigned int sweep_box_made(const PhysicsRigid *rigid, unsigned int row, unsigned int piece)
{
    if (s_ways.count >= PHYSICS_RIGID_PIECES)
    {
        return 0u;
    }
    PhysicsHull hull;
    PhysicsBox box;
    rigid_hull_placed(rigid, row, &rigid_piece(rigid, row, piece)->hull, 0, 0, &hull);
    EMBED_CALL(physics_hull.boxed, PhysicsHullCfg, .hull = &hull, .box_out = &box);
    const embed_i64 across = rigid_way(rigid->x[row], s_ways.x[row]);
    const embed_i64 down = rigid_way(rigid->y[row], s_ways.y[row]);
    const embed_i64 margin = PHYSICS_CONTACT_MARGIN / 2;
    s_ways.box[s_ways.count] =
        (PhysicsBox){.left = rigid_edge(s_ways.x[row], box.left - margin + ((across < 0) ? across : 0)),
                     .top = rigid_edge(s_ways.y[row], box.top - margin + ((down < 0) ? down : 0)),
                     .right = rigid_edge(s_ways.x[row], box.right + margin + ((across > 0) ? across : 0)),
                     .bottom = rigid_edge(s_ways.y[row], box.bottom + margin + ((down > 0) ? down : 0)),
                     .body = s_ways.count};
    s_ways.boxed[s_ways.count] = (RigidBoxed){.row = row, .piece = piece};
    s_ways.count += 1u;
    return 1u;
}

// the boxes of the moves of each fast row into the table, in the order of their left edges
static void sweep_boxed(PhysicsRigid *rigid)
{
    s_ways.count = 0u;
    for (unsigned int row = 0u; row < rigid->count; row += 1u)
    {
        s_ways.fraction[row] = SWEEP_FINE;
        const int taken = (rigid_active(rigid, row) != 0u) && (rigid->type[row] == PHYSICS_RIGID_DYNAMIC) &&
                          ((rigid->flags[row] & PHYSICS_RIGID_CONTINUOUS) != 0u);
        const unsigned int pieces = taken ? rigid->piece_count[row] : 0u;
        embed_i64 least = PHYSICS_WORD_MOST;
        for (unsigned int piece = 0u; piece < pieces; piece += 1u)
        {
            const embed_i64 width = sweep_half_width(&rigid_piece(rigid, row, piece)->hull);
            least = (width < least) ? width : least;
        }
        s_ways.least[row] = least / 2;
        embed_i64 unit[2];
        const embed_i64 length =
            physics_unit(rigid_way(rigid->x[row], s_ways.x[row]), rigid_way(rigid->y[row], s_ways.y[row]), unit);
        for (unsigned int piece = 0u; (length > s_ways.least[row]) && (piece < pieces); piece += 1u)
        {
            rigid->refused += 1u - sweep_box_made(rigid, row, piece);
        }
    }
    EMBED_CALL(physics_sweep.sorted, PhysicsCfg, .boxes = s_ways.box, .scratch = s_ways.spare, .count = s_ways.count);
}

// The cast of the piece of `box` over its move against the piece of `other_box`. The part of the move goes into the
// table where the hit counts and comes before the others
static void sweep_met(PhysicsRigid *rigid, RigidBoxed box, RigidBoxed other_box)
{
    if (rigid_stops(rigid, box, other_box) == 0u)
    {
        return;
    }
    // each place counts from the center of the body before the step
    const unsigned int row = box.row;
    const PhysicsPiece *const other = rigid_piece(rigid, other_box.row, other_box.piece);
    const embed_i32 x = rigid_way(rigid->x[other_box.row], s_ways.x[row]);
    const embed_i32 y = rigid_way(rigid->y[other_box.row], s_ways.y[row]);
    const embed_i32 across = rigid_way(rigid->x[row], s_ways.x[row]);
    const embed_i32 down = rigid_way(rigid->y[row], s_ways.y[row]);
    PhysicsHull hull;
    PhysicsHull other_hull;
    PhysicsHit hit;
    rigid_hull_placed(rigid, row, &rigid_piece(rigid, row, box.piece)->hull, 0, 0, &hull);
    rigid_hull_placed(rigid, other_box.row, &other->hull, x, y, &other_hull);
    if (EMBED_CALL(physics_cast.hull, PhysicsCastCfg, .cast = &hull, .hull = &other_hull, .delta_x = across,
                   .delta_y = down, .hit_out = &hit) == 0u)
    {
        return;
    }
    embed_i64 normal[2] = {hit.normal_x, hit.normal_y};
    const unsigned int stays = rigid_piece_seams(rigid, other_box.row, other, &other_hull, &hull, x, y, normal);
    // a move inside 2^30 times a unit of 2^30 fits 60 bits. A hit in an overlap has a unit of 0, and thus no way toward
    // the surface
    const embed_i64 toward = -((across * normal[0]) + (down * normal[1])) / SWEEP_FINE;
    if ((stays != 0u) && (toward > s_ways.least[row]) && (hit.fraction < s_ways.fraction[row]) &&
        (rigid_lets_pass(rigid, box, other_box, normal) == 0u))
    {
        s_ways.fraction[row] = hit.fraction;
    }
}

// the hits of the moves against the `count` boxes of `boxes`, whose pieces are in `boxed`
static void sweep_crossed(PhysicsRigid *rigid, const PhysicsBox *boxes, const RigidBoxed *boxed, unsigned int count)
{
    PhysicsSweepPlace place = {0};
    unsigned int answer = PHYSICS_FULL;
    // the sweep stops at each full room of pairs, and thus each pair has its cast
    while (answer == PHYSICS_FULL)
    {
        unsigned int found = 0u;
        answer = EMBED_CALL(physics_sweep.crossed, PhysicsCfg, .boxes = s_ways.box, .count = s_ways.count,
                            .fixed = boxes, .fixed_count = count, .pairs_out = rigid->pairs,
                            .room = PHYSICS_RIGID_CONTACTS, .pairs_count_out = &found, .place = &place);
        for (unsigned int at = 0u; at < found; at += 1u)
        {
            sweep_met(rigid, s_ways.boxed[rigid->pairs[at].one], boxed[rigid->pairs[at].other]);
        }
    }
}

// the place `at` plus the part `fraction` in 2.30 of the way from it to the place `to`
static embed_i32 sweep_place(embed_i32 at, embed_i32 to, embed_i64 fraction)
{
    // a part of a way of 32 bits fits 32 bits. The sum with no sign wraps as the place of a body does
    const embed_i32 part = (embed_i32)((rigid_way(to, at) * fraction) / SWEEP_FINE);
    return (embed_i32)((embed_u32)at + (embed_u32)part);
}

void rigid_ways_stopped(PhysicsRigid *rigid)
{
    if (rigid->rules.continuous == 0u)
    {
        return;
    }
    sweep_boxed(rigid);
    if (s_ways.count == 0u)
    {
        return;
    }
    const RigidBoxes *const boxes = rigid_boxes_moved(rigid);
    sweep_crossed(rigid, boxes->box, boxes->fixed, boxes->fixed_count);
    sweep_crossed(rigid, rigid->boxes, boxes->moving, boxes->moving_count);
    // each body moves after the last cast, and thus the order of the rows changes no value
    for (unsigned int row = 0u; row < rigid->count; row += 1u)
    {
        if (s_ways.fraction[row] < SWEEP_FINE)
        {
            rigid->x[row] = sweep_place(s_ways.x[row], rigid->x[row], s_ways.fraction[row]);
            rigid->y[row] = sweep_place(s_ways.y[row], rigid->y[row], s_ways.fraction[row]);
        }
    }
}

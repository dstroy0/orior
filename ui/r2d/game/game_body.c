// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_body.c: the bodies of the physics of the room in the game editor (game_body.h). The read asks the world to put
// each ragdoll at the pose of its instance, then keeps a box for each instance with a mask. A ragdoll then gives a bone
// for each point with a parent, and two limits for each joint with a range. The table holds each body that the room can
// have, at a bound that the build knows
#include "game_body.h"
#include "game_tree.h"

// the most bodies: a box for each instance, then a bone and two limits for each point of each ragdoll
#define GAME_BODY_MOST (REDDO2D_INSTANCES + (REDDO2D_RAGDOLLS * PHYSICS_POINTS * 3u))

// A body in 16.16 of the room: its two ends or its corners, and its kind, a R2D_GAME_EDITOR_* kind. Then the placement
// of its instance
typedef struct
{
    embed_i32 x0;
    embed_i32 y0;
    embed_i32 x1;
    embed_i32 y1;
    unsigned int kind;
    unsigned int placement;
} GameBody;

// the bodies of the last read and their count
typedef struct
{
    GameBody body[GAME_BODY_MOST];
    unsigned int count;
} GameBodies;

static GameBodies s_bodies = {.count = 0u};

// the body `body` kept, where the table has room
static void body_kept(const GameBody *body)
{
    if (s_bodies.count < GAME_BODY_MOST)
    {
        s_bodies.body[s_bodies.count] = *body;
        s_bodies.count += 1u;
    }
}

// the place at the share `share` of the way from `before` to `after`
static embed_i32 body_between(embed_i32 before, embed_i32 after, embed_i32 share)
{
    // the share is below 65536, and thus the place lies between two numbers of 32 bits
    return before + (embed_i32)((((embed_i64)after - before) * share) / REDDO2D_FIXED(1));
}

// The bones and the limits of the ragdoll of the row `row` of `world`, at the share `share` of its step. A ragdoll that
// has no pose gives none
static void body_ragdoll_kept(Reddo2dWorld *world, unsigned int row, embed_i32 share)
{
    const unsigned int at = world->ragdoll[row];
    if ((at == REDDO2D_NONE) || (world->ragdoll_live[at] == NULL))
    {
        return;
    }
    PhysicsRagdoll *const ragdoll = &world->ragdolls[at];
    const unsigned int placement = world->placement[row];
    embed_i32 spans[PHYSICS_POINTS * 4u];
    const int mirrored = (world->image_xscale[row] < 0) != (world->image_yscale[row] < 0);
    EMBED_CALL(physics_ragdoll.spanned, PhysicsCfg, .ragdoll = ragdoll, .mirrored = mirrored, .spans_out = spans);
    const unsigned int count = (ragdoll->count < PHYSICS_POINTS) ? ragdoll->count : PHYSICS_POINTS;
    for (unsigned int point = 0u; point < count; point += 1u)
    {
        const unsigned int parent = ragdoll->parent[point];
        if (parent >= point)
        {
            continue;
        }
        const embed_i32 joint_x = body_between(ragdoll->x_previous[parent], ragdoll->x[parent], share);
        const embed_i32 joint_y = body_between(ragdoll->y_previous[parent], ragdoll->y[parent], share);
        const embed_i32 end_x = body_between(ragdoll->x_previous[point], ragdoll->x[point], share);
        const embed_i32 end_y = body_between(ragdoll->y_previous[point], ragdoll->y[point], share);
        body_kept(&(GameBody){joint_x, joint_y, end_x, end_y, R2D_GAME_EDITOR_BONE, placement});
        if (((ragdoll->limited >> point) & 1u) != 0u)
        {
            // the limits go with their joint, whose way in one step fits 32 bits
            const embed_i32 *const span = &spans[4u * point];
            const embed_i32 x = joint_x - ragdoll->x[parent];
            const embed_i32 y = joint_y - ragdoll->y[parent];
            body_kept(&(GameBody){joint_x, joint_y, span[0] + x, span[1] + y, R2D_GAME_EDITOR_LIMIT, placement});
            body_kept(&(GameBody){joint_x, joint_y, span[2] + x, span[3] + y, R2D_GAME_EDITOR_LIMIT, placement});
        }
    }
}

void game_body_cleared(const GameBodyCfg *args)
{
    (void)args;
    s_bodies.count = 0u;
}

void game_body_read(const GameBodyCfg *args)
{
    Reddo2dWorld *const world = args->world;
    s_bodies.count = 0u;
    const embed_i32 share = args->live ? args->share : REDDO2D_FIXED(1);
    if (!args->live)
    {
        EMBED_CALL(reddo2d_world.posed, Reddo2dWorldCfg, .world = world);
    }
    for (unsigned int row = 0u; row < world->count; row += 1u)
    {
        if ((world->flags[row] & REDDO2D_ALIVE) == 0u)
        {
            continue;
        }
        PhysicsBox box;
        EMBED_CALL(reddo2d_world.boxed, Reddo2dWorldCfg, .world_read = world, .row = row,
                   .x = body_between(world->xprevious[row], world->x[row], share),
                   .y = body_between(world->yprevious[row], world->y[row], share), .box_out = &box);
        if ((box.right > box.left) && (box.bottom > box.top))
        {
            body_kept(
                &(GameBody){box.left, box.top, box.right, box.bottom, R2D_GAME_EDITOR_BOX, world->placement[row]});
        }
        body_ragdoll_kept(world, row, share);
    }
}

int game_body_body(const GameBodyCfg *args)
{
    if (args->index >= s_bodies.count)
    {
        return 0;
    }
    const GameBody *const body = &s_bodies.body[args->index];
    *args->body_out = (R2dGameEditorBody){
        .x0 = game_lens_across(&args->lens, body->x0),
        .y0 = game_lens_down(&args->lens, body->y0),
        .x1 = game_lens_across(&args->lens, body->x1),
        .y1 = game_lens_down(&args->lens, body->y1),
        .kind = body->kind,
        .hidden = EMBED_CALL(r2d_game_tree.unseen, R2dGameTreeCfg, .index = body->placement) ? 1u : 0u};
    return 1;
}

void game_body_shown(const GameBodyCfg *args)
{
    args->shown_out->bodies = s_bodies.count;
}

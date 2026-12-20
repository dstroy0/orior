// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_body.c: the bodies of the physics of the room in the game editor (game_body.h). The read asks the world to put
// each ragdoll at the pose of its instance, then keeps a box for each instance with a mask. A ragdoll then gives a bone
// for each point with a parent, and two limits for each joint with a range. The table holds each body that the room can
// have, at a bound that the build knows
#include "game_body.h"

// the most bodies: a box for each instance, then a bone and two limits for each point of each ragdoll
#define GAME_BODY_MOST (REDDO2D_INSTANCES + (REDDO2D_RAGDOLLS * PHYSICS_POINTS * 3u))

// A body in 16.16 of the room: its two ends or its corners, and its kind, a CLI_GAME_EDITOR_* kind
typedef struct
{
    embed_i32 x0;
    embed_i32 y0;
    embed_i32 x1;
    embed_i32 y1;
    unsigned int kind;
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

// The bones and the limits of the ragdoll of the row `row` of `world`. A ragdoll that has no pose gives none
static void body_ragdoll_kept(Reddo2dWorld *world, unsigned int row)
{
    const unsigned int at = world->ragdoll[row];
    if ((at == REDDO2D_NONE) || (world->ragdoll_live[at] == NULL))
    {
        return;
    }
    PhysicsRagdoll *const ragdoll = &world->ragdolls[at];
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
        const embed_i32 joint_x = ragdoll->x[parent];
        const embed_i32 joint_y = ragdoll->y[parent];
        body_kept(&(GameBody){joint_x, joint_y, ragdoll->x[point], ragdoll->y[point], CLI_GAME_EDITOR_BONE});
        if (((ragdoll->limited >> point) & 1u) != 0u)
        {
            const embed_i32 *const span = &spans[4u * point];
            body_kept(&(GameBody){joint_x, joint_y, span[0], span[1], CLI_GAME_EDITOR_LIMIT});
            body_kept(&(GameBody){joint_x, joint_y, span[2], span[3], CLI_GAME_EDITOR_LIMIT});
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
    EMBED_CALL(reddo2d_world.posed, Reddo2dWorldCfg, .world = world);
    for (unsigned int row = 0u; row < world->count; row += 1u)
    {
        if ((world->flags[row] & REDDO2D_ALIVE) == 0u)
        {
            continue;
        }
        PhysicsBox box;
        EMBED_CALL(reddo2d_world.boxed, Reddo2dWorldCfg, .world_read = world, .row = row, .x = world->x[row],
                   .y = world->y[row], .box_out = &box);
        if ((box.right > box.left) && (box.bottom > box.top))
        {
            body_kept(&(GameBody){box.left, box.top, box.right, box.bottom, CLI_GAME_EDITOR_BOX});
        }
        body_ragdoll_kept(world, row);
    }
}

// The place `place` across or down, in 16.16 of the room, on the frame whose view starts at `view`, at `scale`
static int body_on_frame(embed_i32 place, embed_i32 view, unsigned int scale)
{
    // a place of a room and a whole scale give a pixel of the window far inside an int
    return (int)((((long long)place - (long long)view) * (long long)scale) >> REDDO2D_FIXED_SHIFT);
}

int game_body_body(const GameBodyCfg *args)
{
    if (args->index >= s_bodies.count)
    {
        return 0;
    }
    const GameBody *const body = &s_bodies.body[args->index];
    const Reddo2dWorld *const world = args->world;
    *args->body_out = (CliGameEditorBody){.x0 = body_on_frame(body->x0, world->view_x, args->scale),
                                          .y0 = body_on_frame(body->y0, world->view_y, args->scale),
                                          .x1 = body_on_frame(body->x1, world->view_x, args->scale),
                                          .y1 = body_on_frame(body->y1, world->view_y, args->scale),
                                          .kind = body->kind};
    return 1;
}

void game_body_shown(const GameBodyCfg *args)
{
    args->shown_out->bodies = s_bodies.count;
}

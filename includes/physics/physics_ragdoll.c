// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_ragdoll.c: one step of an active ragdoll, in 16.16, so that each target gives the same places. Verlet keeps
// the speed of a point as the move from its place before the step. A spring pulls each root toward the place of its
// pose, in the space of the world.
//
// Each other point has a spring at its joint. The spring turns the bone of the pose by the turn of the bone above it.
// Then it pulls the point toward the end of that bone. The point moves by half of the pull, and its parent moves by
// half the other way. A root does not move, and the point takes all of the pull. Thus a hit bends the joints that it
// lands on, and the rest of the body keeps its shape.
//
// The strength of a joint is a share of the strength of the joint above it. The upright line of the body keeps the
// whole strength. Thus the limbs hang looser than the body. The springs hold the body against the share of the gravity
// that their strength gives, and a slack ragdoll falls.
//
// The links then go back to their lengths in a fixed count of passes, the parents first. A root with a strong spring is
// heavy, and the point takes the most of the change. Last, the tiles and the floor stop each point
#include "physics_internal.h"

// the most of a part of a bone in 1/64 of a pixel, 512 pixels
#define RAGDOLL_COARSE_MOST 32767

// the share `share` in 16.16 of `value`, rounded toward 0
static embed_i32 ragdoll_share(embed_i32 value, embed_i32 share)
{
    // a value inside 32768 pixels times a share of at most 65536 fits 64 bits, and the quotient fits the value
    return (embed_i32)(((embed_i64)value * (embed_i64)share) / PHYSICS_ONE);
}

// a part of a bone in 16.16 as 1/64 of a pixel, kept inside 512 pixels
static embed_i64 ragdoll_coarse(embed_i32 value)
{
    const embed_i64 coarse = (embed_i64)(value / 1024);
    const embed_i64 most = RAGDOLL_COARSE_MOST;
    return (coarse > most) ? most : ((coarse < -most) ? -most : coarse);
}

// The point `at` moved one step. The move is the speed of its target and the kept share of the rest of its speed. The
// pull of the spring of a root adds to it. The strength `strength` of its joint holds a share against the whole
// stiffness. The damping takes off that share of its damping, and the gravity adds the share that it does not hold
static void ragdoll_moved(PhysicsRagdoll *ragdoll, unsigned int at, embed_i32 strength, const PhysicsCfg *args)
{
    // a strength is at most the stiffness, and the share that it holds is at most PHYSICS_ONE
    const embed_i32 held =
        (args->stiffness > 0) ? (embed_i32)(((embed_i64)strength * PHYSICS_ONE) / args->stiffness) : 0;
    const embed_i32 gravity = args->pull - ragdoll_share(args->pull, held);
    const embed_i32 damping_kept = PHYSICS_ONE - ragdoll_share(PHYSICS_ONE - args->damping_kept, held);
    const embed_i32 speed_x = ragdoll->x[at] - ragdoll->x_previous[at];
    const embed_i32 speed_y = ragdoll->y[at] - ragdoll->y_previous[at];
    const embed_i32 target_speed_x = ragdoll->target_x[at] - ragdoll->target_x_previous[at];
    const embed_i32 target_speed_y = ragdoll->target_y[at] - ragdoll->target_y_previous[at];
    const embed_i32 kept_x = target_speed_x + ragdoll_share(speed_x - target_speed_x, damping_kept);
    const embed_i32 kept_y = target_speed_y + ragdoll_share(speed_y - target_speed_y, damping_kept);
    const embed_i32 stiffness = (ragdoll->parent[at] < at) ? 0 : args->stiffness;
    const embed_i32 pull_x = ragdoll_share(ragdoll->target_x[at] - ragdoll->x[at], stiffness);
    const embed_i32 pull_y = ragdoll_share(ragdoll->target_y[at] - ragdoll->y[at], stiffness) + gravity;
    ragdoll->x_previous[at] = ragdoll->x[at];
    ragdoll->y_previous[at] = ragdoll->y[at];
    ragdoll->x[at] += kept_x + pull_x;
    ragdoll->y[at] += kept_y + pull_y;
}

// The spring of the joint of the point `at`, at the strength `strength`. The turn takes the bone above the joint in the
// pose onto the same bone in the ragdoll. A joint on a root has no bone above it, and its bone keeps the turn of the
// pose. The point and its parent each move by half of the pull. A root does not move: its point takes all of the pull,
// and the root follows its own spring
static void ragdoll_bent(PhysicsRagdoll *ragdoll, unsigned int at, embed_i32 strength)
{
    const unsigned int parent = ragdoll->parent[at];
    const unsigned int above = ragdoll->parent[parent];
    const unsigned int base = (above < parent) ? above : parent;
    const embed_i64 pose_x = ragdoll_coarse(ragdoll->target_x[parent] - ragdoll->target_x[base]);
    const embed_i64 pose_y = ragdoll_coarse(ragdoll->target_y[parent] - ragdoll->target_y[base]);
    const embed_i64 held_x = ragdoll_coarse(ragdoll->x[parent] - ragdoll->x[base]);
    const embed_i64 held_y = ragdoll_coarse(ragdoll->y[parent] - ragdoll->y[base]);
    // each part is inside 2 to the power 15. Each square sum is then below 2 to the power 31, and their product fits
    const embed_u64 lengths = physics_root((embed_u64)((pose_x * pose_x) + (pose_y * pose_y)) *
                                           (embed_u64)((held_x * held_x) + (held_y * held_y)));
    const int still = lengths == 0ULL;
    const embed_i64 cosine = still ? 1 : ((pose_x * held_x) + (pose_y * held_y));
    const embed_i64 sine = still ? 0 : ((pose_x * held_y) - (pose_y * held_x));
    // the root of a product below 2 to the power 62 fits 31 bits
    const embed_i64 divisor = still ? 1 : (embed_i64)lengths;
    const embed_i64 bone_x = (embed_i64)ragdoll->target_x[at] - (embed_i64)ragdoll->target_x[parent];
    const embed_i64 bone_y = (embed_i64)ragdoll->target_y[at] - (embed_i64)ragdoll->target_y[parent];
    // a bone of a pose inside 512 pixels times a cosine or a sine below 2 to the power 31 fits 64 bits. The turned bone
    // keeps its length
    const embed_i32 aimed_x = ragdoll->x[parent] + (embed_i32)(((cosine * bone_x) - (sine * bone_y)) / divisor);
    const embed_i32 aimed_y = ragdoll->y[parent] + (embed_i32)(((sine * bone_x) + (cosine * bone_y)) / divisor);
    const embed_i32 halves = (above < parent) ? 2 : 1;
    const embed_i32 move_x = ragdoll_share(aimed_x - ragdoll->x[at], strength) / halves;
    const embed_i32 move_y = ragdoll_share(aimed_y - ragdoll->y[at], strength) / halves;
    const embed_i32 kept = halves - 1;
    ragdoll->x[at] += move_x;
    ragdoll->y[at] += move_y;
    ragdoll->x[parent] -= move_x * kept;
    ragdoll->y[parent] -= move_y * kept;
}

// The link of the point `at` back to its length. The point and its parent each move by half of the change. A root
// is heavy by the stiffness `stiffness`. It moves by the share of its half that the stiffness does not hold, and the
// point takes the rest
static void ragdoll_linked(PhysicsRagdoll *ragdoll, unsigned int at, embed_i32 stiffness)
{
    const unsigned int parent = ragdoll->parent[at];
    const embed_i64 across = (embed_i64)ragdoll->x[at] - (embed_i64)ragdoll->x[parent];
    const embed_i64 down = (embed_i64)ragdoll->y[at] - (embed_i64)ragdoll->y[parent];
    // a link inside 16384 pixels has a square below 2 to the power 61
    const embed_i64 length = (embed_i64)physics_root((embed_u64)((across * across) + (down * down)));
    const embed_i64 change = (length - (embed_i64)ragdoll->rest[at]) * (embed_i64)(length != 0);
    const embed_i64 divisor = length + (embed_i64)(length == 0);
    // a change of a link inside 16384 pixels fits 32 bits
    const embed_i32 whole_x = (embed_i32)((across * change) / divisor);
    const embed_i32 whole_y = (embed_i32)((down * change) / divisor);
    const embed_i32 held = (ragdoll->parent[parent] < parent) ? 0 : stiffness;
    const embed_i32 given = (PHYSICS_ONE - held) / 2;
    const embed_i32 parent_x = ragdoll_share(whole_x, given);
    const embed_i32 parent_y = ragdoll_share(whole_y, given);
    ragdoll->x[at] -= whole_x - parent_x;
    ragdoll->y[at] -= whole_y - parent_y;
    ragdoll->x[parent] += parent_x;
    ragdoll->y[parent] += parent_y;
}

// The point `at` moved from its place before the step against the tiles, then kept above the floor. A point that
// stops on a floor loses half of its speed across
static void ragdoll_stopped(PhysicsRagdoll *ragdoll, unsigned int at, const PhysicsCfg *args)
{
    unsigned int hit = 0u;
    if (args->tiles != NULL)
    {
        PhysicsBox box = {.left = ragdoll->x_previous[at],
                          .top = ragdoll->y_previous[at],
                          .right = ragdoll->x_previous[at] + 1,
                          .bottom = ragdoll->y_previous[at] + 1,
                          .body = at};
        hit =
            EMBED_CALL(physics_tiles.moved, PhysicsCfg, .tiles = args->tiles, .box = &box,
                       .dx = ragdoll->x[at] - ragdoll->x_previous[at], .dy = ragdoll->y[at] - ragdoll->y_previous[at]);
        ragdoll->x[at] = box.left;
        ragdoll->y[at] = box.top;
    }
    const int below = (args->floor != 0) && (ragdoll->y[at] > args->floor);
    ragdoll->y[at] = below ? args->floor : ragdoll->y[at];
    const int landed = below || ((hit & PHYSICS_HIT_BOTTOM) != 0u);
    const embed_i32 rubbed = ragdoll->x[at] - ((ragdoll->x[at] - ragdoll->x_previous[at]) / 2);
    ragdoll->x_previous[at] = landed ? rubbed : ragdoll->x_previous[at];
}

void physics_ragdoll_stepped(const PhysicsCfg *args)
{
    PhysicsRagdoll *const ragdoll = args->ragdoll;
    const unsigned int count = (ragdoll->count < PHYSICS_POINTS) ? ragdoll->count : PHYSICS_POINTS;
    // the strength of each joint, the parents first: a root, a joint on a root and an upright point have the whole
    // stiffness
    embed_i32 strength[PHYSICS_POINTS];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int parent = ragdoll->parent[at];
        const int jointed = parent < at;
        const int whole = !jointed || (ragdoll->parent[parent] >= parent) || (ragdoll->upright[at] != 0u);
        strength[at] = whole ? args->stiffness : ragdoll_share(strength[jointed ? parent : at], args->falloff);
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        ragdoll_moved(ragdoll, at, strength[at], args);
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int parent = ragdoll->parent[at];
        // a joint with a bone above it keeps the tone, and a joint on a root turns free
        const embed_i32 least = ((parent < at) && (ragdoll->parent[parent] < parent)) ? PHYSICS_TONE : 0;
        if (parent < at)
        {
            ragdoll_bent(ragdoll, at, (strength[at] > least) ? strength[at] : least);
        }
    }
    for (unsigned int pass = 0u; pass < PHYSICS_PASSES; pass += 1u)
    {
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            if (ragdoll->parent[at] < count)
            {
                ragdoll_linked(ragdoll, at, args->stiffness);
            }
        }
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        ragdoll_stopped(ragdoll, at, args);
    }
}

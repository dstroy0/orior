// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_ragdoll.c: one step of an active ragdoll, in 16.16, so that each target gives the same places. Verlet keeps
// the speed of a point as the move from its place before the step. A spring pulls each root toward the place of its
// pose, in the space of the world.
//
// Each other point has a spring at its joint. The spring turns the bone of the pose by the turn of the bone above it.
// Then it pulls the point toward the end of that bone. The point and its parent share the pull by their masses, and
// the lighter end moves more. A root does not move, and the point takes all of the pull. Thus a hit bends the joints
// that it lands on, and the rest of the body keeps its shape.
//
// The strength of a joint is a share of the strength of the joint above it. The upright line of the body keeps the
// whole strength. Thus the limbs hang looser than the body. The springs hold the body against the share of the gravity
// that their strength gives, and a slack ragdoll falls.
//
// The links then go back to their lengths in a fixed count of passes. A root with a strong spring is heavy, and the
// point takes the most of the change. Last, the tiles and the floor stop each point. The joints and the links go in
// the order of their batches. The vector form solves a batch in lanes, and the scalar form solves it one joint at a
// time, with the same places
#include "physics_ragdoll_internal.h"

// The tables of the step of `ragdoll` into `step`, the parents first. A root, a joint on a root and an upright point
// have the whole stiffness. Each other joint has the share `falloff` of the strength of the joint above it. The share
// that a strength holds against the stiffness takes off that share of the gravity and of the damping
static void ragdoll_tabled(const PhysicsRagdoll *ragdoll, unsigned int count, RagdollStep *step, const PhysicsCfg *args)
{
    embed_i32 strength[PHYSICS_POINTS];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int parent = ragdoll->parent[at];
        const int jointed = parent < at;
        const int above = jointed && (ragdoll->parent[parent] < parent);
        const int whole = !above || (ragdoll->upright[at] != 0u);
        strength[at] = whole ? args->stiffness : ragdoll_share(strength[jointed ? parent : at], args->falloff);
        // a joint with a bone above it keeps the tone, and a joint on a root turns free
        const embed_i32 least = above ? PHYSICS_TONE : 0;
        step->strength[at] = (strength[at] > least) ? strength[at] : least;
        // a root keeps its place in a joint, and is heavy by the stiffness in a link
        const embed_i32 share = ragdoll->parent_share[at];
        step->own[at] = above ? (PHYSICS_ONE - share) : PHYSICS_ONE;
        step->kept[at] = above ? share : 0;
        step->given[at] = ragdoll_share(PHYSICS_ONE - (above ? 0 : args->stiffness), share);
        // a strength is at most the stiffness, and the share that it holds is at most PHYSICS_ONE
        const embed_i32 held =
            (args->stiffness > 0) ? (embed_i32)(((embed_i64)strength[at] * PHYSICS_ONE) / args->stiffness) : 0;
        step->gravity[at] = args->pull - ragdoll_share(args->pull, held);
        step->damping_kept[at] = PHYSICS_ONE - ragdoll_share(PHYSICS_ONE - args->damping_kept, held);
        step->pull[at] = jointed ? 0 : args->stiffness;
    }
    step->landed = 0u;
}

// The point `at` moved one step. The move is the speed of its target and the kept share of the rest of its speed. The
// pull of the spring of a root and the gravity add to it
static void ragdoll_moved(PhysicsRagdoll *ragdoll, const RagdollStep *step, unsigned int at)
{
    const embed_i32 speed_x = ragdoll->x[at] - ragdoll->x_previous[at];
    const embed_i32 speed_y = ragdoll->y[at] - ragdoll->y_previous[at];
    const embed_i32 target_speed_x = ragdoll->target_x[at] - ragdoll->target_x_previous[at];
    const embed_i32 target_speed_y = ragdoll->target_y[at] - ragdoll->target_y_previous[at];
    const embed_i32 kept_x = target_speed_x + ragdoll_share(speed_x - target_speed_x, step->damping_kept[at]);
    const embed_i32 kept_y = target_speed_y + ragdoll_share(speed_y - target_speed_y, step->damping_kept[at]);
    const embed_i32 pull_x = ragdoll_share(ragdoll->target_x[at] - ragdoll->x[at], step->pull[at]);
    const embed_i32 pull_y = ragdoll_share(ragdoll->target_y[at] - ragdoll->y[at], step->pull[at]) + step->gravity[at];
    ragdoll->x_previous[at] = ragdoll->x[at];
    ragdoll->y_previous[at] = ragdoll->y[at];
    ragdoll->x[at] += kept_x + pull_x;
    ragdoll->y[at] += kept_y + pull_y;
}

// The spring of the joint of the point `at`. The turn takes the bone above the joint in the pose onto the same bone in
// the ragdoll. A joint on a root has no bone above it, and its bone keeps the turn of the pose. The point takes its
// `own` share of the pull, and its parent its `kept` share. A root does not move: its point takes all of the pull
static void ragdoll_bent(PhysicsRagdoll *ragdoll, const RagdollStep *step, unsigned int at)
{
    const unsigned int parent = ragdoll->parent[at];
    const unsigned int above = ragdoll->parent[parent];
    const unsigned int base = (above < parent) ? above : parent;
    const embed_i64 pose_x = ragdoll_coarse(ragdoll->target_x[parent] - ragdoll->target_x[base]);
    const embed_i64 pose_y = ragdoll_coarse(ragdoll->target_y[parent] - ragdoll->target_y[base]);
    const embed_i64 held_x = ragdoll_coarse(ragdoll->x[parent] - ragdoll->x[base]);
    const embed_i64 held_y = ragdoll_coarse(ragdoll->y[parent] - ragdoll->y[base]);
    // each part is inside 2 to the power 15. Each square sum is then below 2 to the power 31, and their product fits
    const embed_u64 lengths = arith_root_whole((embed_u64)((pose_x * pose_x) + (pose_y * pose_y)) *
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
    const embed_i32 pull_x = ragdoll_share(aimed_x - ragdoll->x[at], step->strength[at]);
    const embed_i32 pull_y = ragdoll_share(aimed_y - ragdoll->y[at], step->strength[at]);
    ragdoll->x[at] += ragdoll_share(pull_x, step->own[at]);
    ragdoll->y[at] += ragdoll_share(pull_y, step->own[at]);
    ragdoll->x[parent] -= ragdoll_share(pull_x, step->kept[at]);
    ragdoll->y[parent] -= ragdoll_share(pull_y, step->kept[at]);
}

// The link of the point `at` back to its length. The parent takes its `given` share of the change, and the point takes
// the rest. A root is heavy by the stiffness, and takes less than its share
static void ragdoll_linked(PhysicsRagdoll *ragdoll, const RagdollStep *step, unsigned int at)
{
    const unsigned int parent = ragdoll->parent[at];
    const embed_i64 across = (embed_i64)ragdoll->x[at] - (embed_i64)ragdoll->x[parent];
    const embed_i64 down = (embed_i64)ragdoll->y[at] - (embed_i64)ragdoll->y[parent];
    // a link inside 16384 pixels has a square below 2 to the power 61
    const embed_i64 length = (embed_i64)arith_root_whole((embed_u64)((across * across) + (down * down)));
    const embed_i64 change = (length - (embed_i64)ragdoll->rest[at]) * (embed_i64)(length != 0);
    const embed_i64 divisor = length + (embed_i64)(length == 0);
    // a change of a link inside 16384 pixels fits 32 bits
    const embed_i32 whole_x = (embed_i32)((across * change) / divisor);
    const embed_i32 whole_y = (embed_i32)((down * change) / divisor);
    const embed_i32 parent_x = ragdoll_share(whole_x, step->given[at]);
    const embed_i32 parent_y = ragdoll_share(whole_y, step->given[at]);
    ragdoll->x[at] -= whole_x - parent_x;
    ragdoll->y[at] -= whole_y - parent_y;
    ragdoll->x[parent] += parent_x;
    ragdoll->y[parent] += parent_y;
}

// The point `at` moved from its place before the step against the tiles. A point that stops on the bottom of a tile
// sets its bit in `landed`
static void ragdoll_tiled(PhysicsRagdoll *ragdoll, RagdollStep *step, unsigned int at, const PhysicsTiles *tiles)
{
    PhysicsBox box = {.left = ragdoll->x_previous[at],
                      .top = ragdoll->y_previous[at],
                      .right = ragdoll->x_previous[at] + 1,
                      .bottom = ragdoll->y_previous[at] + 1,
                      .body = at};
    const unsigned int hit =
        EMBED_CALL(physics_tiles.moved, PhysicsCfg, .tiles = tiles, .box = &box,
                   .dx = ragdoll->x[at] - ragdoll->x_previous[at], .dy = ragdoll->y[at] - ragdoll->y_previous[at]);
    ragdoll->x[at] = box.left;
    ragdoll->y[at] = box.top;
    step->landed |= ((hit & PHYSICS_HIT_BOTTOM) != 0u) ? (1u << at) : 0u;
}

// The point `at` kept above the floor `floor`, 0 for none. A point that stops on a floor or a tile loses half of its
// speed across
static void ragdoll_floored(PhysicsRagdoll *ragdoll, const RagdollStep *step, unsigned int at, embed_i32 floor)
{
    const int below = (floor != 0) && (ragdoll->y[at] > floor);
    ragdoll->y[at] = below ? floor : ragdoll->y[at];
    const int landed = below || (((step->landed >> at) & 1u) != 0u);
    const embed_i32 rubbed = ragdoll->x[at] - ((ragdoll->x[at] - ragdoll->x_previous[at]) / 2);
    ragdoll->x_previous[at] = landed ? rubbed : ragdoll->x_previous[at];
}

// One step of the ragdoll of `args`, in lanes where `lanes` is 1 and the target has vectors, else one joint and one
// point at a time
static void ragdoll_step(const PhysicsCfg *args, int lanes)
{
    PhysicsRagdoll *const ragdoll = args->ragdoll;
    const unsigned int count = (ragdoll->count < PHYSICS_POINTS) ? ragdoll->count : PHYSICS_POINTS;
    const unsigned int batches = (ragdoll->batches < PHYSICS_POINTS) ? ragdoll->batches : PHYSICS_POINTS;
    const int vector = RAGDOLL_VECTOR && lanes;
    RagdollStep step;
    ragdoll_tabled(ragdoll, count, &step, args);
    unsigned int at = 0u;
#if RAGDOLL_VECTOR
    for (; vector && ((at + PHYSICS_LANES) <= count); at += PHYSICS_LANES)
    {
        physics_ragdoll_moved_lanes(ragdoll, &step, at);
    }
#endif
    for (; at < count; at += 1u)
    {
        ragdoll_moved(ragdoll, &step, at);
    }
    for (unsigned int pass = 0u; pass <= PHYSICS_PASSES; pass += 1u)
    {
        unsigned int first = 0u;
        for (unsigned int batch = 0u; batch < batches; batch += 1u)
        {
            const unsigned int end = ragdoll->batch_end[batch];
#if RAGDOLL_VECTOR
            if (vector && (pass == 0u))
            {
                physics_ragdoll_bent_lanes(ragdoll, &step, first, end);
            }
            if (vector && (pass != 0u))
            {
                physics_ragdoll_linked_lanes(ragdoll, &step, first, end);
            }
#endif
            // the first pass bends each joint, and each pass after it puts each link back to its length
            for (unsigned int joint = first; !vector && (joint < end); joint += 1u)
            {
                if (pass == 0u)
                {
                    ragdoll_bent(ragdoll, &step, ragdoll->order[joint]);
                }
                else
                {
                    ragdoll_linked(ragdoll, &step, ragdoll->order[joint]);
                }
            }
            first = end;
        }
    }
    for (unsigned int point = 0u; (args->tiles != NULL) && (point < count); point += 1u)
    {
        ragdoll_tiled(ragdoll, &step, point, args->tiles);
    }
    at = 0u;
#if RAGDOLL_VECTOR
    for (; vector && ((at + PHYSICS_LANES) <= count); at += PHYSICS_LANES)
    {
        physics_ragdoll_floored_lanes(ragdoll, &step, at, args->floor);
    }
#endif
    for (; at < count; at += 1u)
    {
        ragdoll_floored(ragdoll, &step, at, args->floor);
    }
}

void physics_ragdoll_stepped(const PhysicsCfg *args)
{
    ragdoll_step(args, 1);
}

void physics_ragdoll_stepped_scalar(const PhysicsCfg *args)
{
    ragdoll_step(args, 0);
}

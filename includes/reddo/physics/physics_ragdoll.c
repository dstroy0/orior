// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_ragdoll.c: one step of an active ragdoll, in 16.16, so that each target gives the same places. The step has
// PHYSICS_SUBSTEPS substeps, as extended position based dynamics with small steps solves a body. Each substep moves
// each point by its speed and its gravity. Then it solves each constraint once, and the links again after the
// contacts. The move of the point is then its speed, and the restitution and the dynamic friction change that speed.
//
// A drive is a spring with a damper. Its stiffness is the share of the gap that the spring closes in one step, and its
// damping a ratio of the critical damping. The shares of one substep come from them. Thus a drive is the same for each
// mass and for each count of substeps. A stiffness of PHYSICS_ONE is a rigid drive.
//
// The drive of a root pulls it toward its target. The drive of a joint turns the bone of the pose by the turn of its
// reference bone. Then it pulls the point toward the end of that bone. The point and its parent share the pull by
// their masses. A root does not move in a joint, and the point takes all of the pull.
//
// The strength of a joint is a share of the strength of the joint above it. The upright line of the body keeps the
// whole strength. Thus the limbs hang looser than the body. The drives hold the body against the share of the gravity
// that their strength gives, and a slack ragdoll falls.
//
// A limit turns a bone back inside the angles of its joint. Each link then goes back to its length. Then the tiles
// and the floor stop each point, and static friction holds a point in a contact. A stop is a contact with friction and
// restitution. Last, the links go back to their lengths again, and the tiles stop each of those moves. Thus a foot
// that friction holds does not pull its leg apart, and a link does not pull a point into a wall.
//
// The joints, the limits and the links go in the order of their batches. The vector form solves a batch in
// lanes, and the scalar form solves it one joint at a time, with the same places
#include "memoria_operor/memoria_operor.h"
#include "physics_ragdoll_internal.h"

_Static_assert((PHYSICS_SUBSTEPS & (PHYSICS_SUBSTEPS - 1u)) == 0u, "a drive takes the root of a step for each half");

// The tables of the step of `ragdoll` into `step`, the parents first. A root, a joint on a root and an upright point
// have the whole stiffness. Each other joint has the share `falloff` of the strength of the joint above it. A joint
// with a base keeps PHYSICS_TONE. The share that a strength holds against the stiffness takes off that share of the
// gravity
static void ragdoll_tabled(const PhysicsRagdoll *ragdoll, unsigned int count, RagdollStep *step, const PhysicsCfg *args)
{
    const embed_i64 squares = (embed_i64)PHYSICS_SUBSTEPS * (embed_i64)PHYSICS_SUBSTEPS;
    embed_i32 strength[PHYSICS_POINTS];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int parent = ragdoll->parent[at];
        const int jointed = parent < at;
        const int above = jointed && (ragdoll->parent[parent] < parent);
        const int whole = !above || (ragdoll->upright[at] != 0u);
        const int based = jointed && (ragdoll->base[at] < PHYSICS_POINTS);
        strength[at] = whole ? args->stiffness : ragdoll_share(strength[jointed ? parent : at], args->falloff);
        const embed_i32 least = based ? PHYSICS_TONE : 0;
        const embed_i32 drive = (strength[at] > least) ? strength[at] : least;
        // a root keeps its place in a joint, and is heavy by the stiffness in a link
        const embed_i32 share = ragdoll->parent_share[at];
        step->own[at] = above ? (PHYSICS_ONE - share) : PHYSICS_ONE;
        step->kept[at] = above ? share : 0;
        step->given[at] = ragdoll_share(PHYSICS_ONE - (above ? 0 : args->stiffness), share);
        // a strength is at most the stiffness, and the share that it holds is at most PHYSICS_ONE
        const embed_i32 held =
            (args->stiffness > 0) ? (embed_i32)(((embed_i64)strength[at] * PHYSICS_ONE) / args->stiffness) : 0;
        step->gravity_x[at] = (embed_i32)((args->pull_x - ragdoll_share(args->pull_x, held)) / squares);
        step->gravity_y[at] = (embed_i32)((args->pull_y - ragdoll_share(args->pull_y, held)) / squares);
        // the share of the gap that the spring leaves in one substep is the root of the share that it leaves in a step
        embed_i64 left = (embed_i64)PHYSICS_ONE - (embed_i64)drive;
        for (unsigned int part = PHYSICS_SUBSTEPS; part > 1u; part /= 2u)
        {
            // a share of 16.16 is at most 2 to the power 16, and its product with PHYSICS_ONE fits 33 bits
            left = (embed_i64)arith_root_whole((embed_u64)(left * PHYSICS_ONE));
        }
        const int rigid = left <= 0;
        const embed_i64 closed = (embed_i64)PHYSICS_ONE - left;
        // the spring a = closed / left of a share below PHYSICS_ONE is below 2 to the power 32, and its root below 2
        // to the power 24. Thus each sum and product fits 64 bits
        const embed_i64 spring = rigid ? 0 : ((closed * PHYSICS_ONE) / left);
        const embed_i64 frequency = (embed_i64)arith_root_whole((embed_u64)(spring * PHYSICS_ONE));
        const embed_i64 damper = (2 * frequency * (embed_i64)args->damping_ratio) / PHYSICS_ONE;
        const embed_i64 whole_share = PHYSICS_ONE + spring + damper;
        // each share is at most PHYSICS_ONE, which fits 32 bits. A rigid drive takes the whole gap
        step->spring[at] = rigid ? PHYSICS_ONE : (embed_i32)((spring * PHYSICS_ONE) / whole_share);
        step->damper[at] = rigid ? 0 : (embed_i32)((damper * PHYSICS_ONE) / whole_share);
        step->rooted[at] = jointed ? 0 : -1;
        step->speed_x[at] = (ragdoll->x[at] - ragdoll->x_previous[at]) / (embed_i32)PHYSICS_SUBSTEPS;
        step->speed_y[at] = (ragdoll->y[at] - ragdoll->y_previous[at]) / (embed_i32)PHYSICS_SUBSTEPS;
        // a mirror turns each angle of a joint the other way, and the low limit comes from the high
        const embed_i32 low = args->mirrored ? -ragdoll->high[at] : ragdoll->low[at];
        const embed_i32 high = args->mirrored ? -ragdoll->low[at] : ragdoll->high[at];
        // a sine and a cosine in 2.30 are at most 2 to the power 30, and in 16.16 they fit 32 bits
        step->low_cosine[at] = (embed_i32)(physics_cosine(low) / (1LL << (PHYSICS_FINE_SHIFT - 16)));
        step->low_sine[at] = (embed_i32)(physics_sine(low) / (1LL << (PHYSICS_FINE_SHIFT - 16)));
        step->high_cosine[at] = (embed_i32)(physics_cosine(high) / (1LL << (PHYSICS_FINE_SHIFT - 16)));
        step->high_sine[at] = (embed_i32)(physics_sine(high) / (1LL << (PHYSICS_FINE_SHIFT - 16)));
        step->wide[at] = (((embed_i64)high - (embed_i64)low) > PHYSICS_PI) ? -1 : 0;
        step->limit[at] = (based && (((ragdoll->limited >> at) & 1u) != 0u)) ? -1 : 0;
    }
    step->static_friction = args->static_friction;
    step->dynamic_friction = args->dynamic_friction;
    step->restitution = args->restitution;
    // twice the gravity of a substep, the least speed into a contact that comes back
    step->rebound_x = (embed_i32)((2 * (embed_i64)ragdoll_size(args->pull_x)) / squares);
    step->rebound_y = (embed_i32)((2 * (embed_i64)ragdoll_size(args->pull_y)) / squares);
}

// The point `at` moved in the substep `substep`, from 1. The move is its speed and its gravity. The drive of a root
// then pulls it toward its target at the end of the substep. It also damps its speed from the speed of the target
static void ragdoll_moved(PhysicsRagdoll *ragdoll, RagdollStep *step, unsigned int at, unsigned int substep)
{
    const embed_i32 reach_x = ragdoll_part(ragdoll->target_x_previous[at], ragdoll->target_x[at], substep);
    const embed_i32 reach_y = ragdoll_part(ragdoll->target_y_previous[at], ragdoll->target_y[at], substep);
    const embed_i32 shift_x =
        reach_x - ragdoll_part(ragdoll->target_x_previous[at], ragdoll->target_x[at], substep - 1u);
    const embed_i32 shift_y =
        reach_y - ragdoll_part(ragdoll->target_y_previous[at], ragdoll->target_y[at], substep - 1u);
    const embed_i32 place_x = ragdoll->target_x_previous[at] + reach_x;
    const embed_i32 place_y = ragdoll->target_y_previous[at] + reach_y;
    const embed_i32 before_x = step->speed_x[at] + step->gravity_x[at];
    const embed_i32 before_y = step->speed_y[at] + step->gravity_y[at];
    const embed_i32 spring = step->spring[at] & step->rooted[at];
    const embed_i32 damper = step->damper[at] & step->rooted[at];
    const embed_i32 moved_x = ragdoll->x[at] + before_x;
    const embed_i32 moved_y = ragdoll->y[at] + before_y;
    step->move_x[at] = shift_x;
    step->move_y[at] = shift_y;
    step->before_x[at] = before_x;
    step->before_y[at] = before_y;
    step->start_x[at] = ragdoll->x[at];
    step->start_y[at] = ragdoll->y[at];
    ragdoll->x[at] = moved_x - ragdoll_share(moved_x - place_x, spring) - ragdoll_share(before_x - shift_x, damper);
    ragdoll->y[at] = moved_y - ragdoll_share(moved_y - place_y, spring) - ragdoll_share(before_y - shift_y, damper);
}

// The drive of the joint of the point `at`. The turn takes the reference bone in the pose onto the same bone in the
// ragdoll. A joint with no base has no reference bone, and its bone keeps the turn of the pose. The drive takes its
// share of the gap to the end of the turned bone and of the change of that gap in the substep. The point takes its
// `own` share of the pull, and its parent its `kept` share
static void ragdoll_bent(PhysicsRagdoll *ragdoll, const RagdollStep *step, unsigned int at)
{
    const unsigned int parent = ragdoll->parent[at];
    const unsigned int base = ragdoll_base(ragdoll, at);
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
    const embed_i32 change_x = ((ragdoll->x[at] - step->start_x[at]) - (ragdoll->x[parent] - step->start_x[parent])) -
                               (step->move_x[at] - step->move_x[parent]);
    const embed_i32 change_y = ((ragdoll->y[at] - step->start_y[at]) - (ragdoll->y[parent] - step->start_y[parent])) -
                               (step->move_y[at] - step->move_y[parent]);
    const embed_i32 pull_x =
        ragdoll_share(ragdoll->x[at] - aimed_x, step->spring[at]) + ragdoll_share(change_x, step->damper[at]);
    const embed_i32 pull_y =
        ragdoll_share(ragdoll->y[at] - aimed_y, step->spring[at]) + ragdoll_share(change_y, step->damper[at]);
    ragdoll->x[at] -= ragdoll_share(pull_x, step->own[at]);
    ragdoll->y[at] -= ragdoll_share(pull_y, step->own[at]);
    ragdoll->x[parent] += ragdoll_share(pull_x, step->kept[at]);
    ragdoll->y[parent] += ragdoll_share(pull_y, step->kept[at]);
}

// The limit of the joint of the point `at`. The bone is inside the limits where it lies after the low limit and
// before the high limit, as the cross products give it. A span past half a turn needs one of the two. A bone outside
// them turns about the parent onto the nearer limit, and keeps its length. The point takes the whole turn
static void ragdoll_limited(PhysicsRagdoll *ragdoll, const RagdollStep *step, unsigned int at)
{
    const unsigned int parent = ragdoll->parent[at];
    const unsigned int base = ragdoll_base(ragdoll, at);
    const embed_i64 reference_x = ragdoll_coarse(ragdoll->x[parent] - ragdoll->x[base]);
    const embed_i64 reference_y = ragdoll_coarse(ragdoll->y[parent] - ragdoll->y[base]);
    const embed_i64 bone_x = (embed_i64)ragdoll->x[at] - (embed_i64)ragdoll->x[parent];
    const embed_i64 bone_y = (embed_i64)ragdoll->y[at] - (embed_i64)ragdoll->y[parent];
    const embed_i64 coarse_x = ragdoll_coarse((embed_i32)bone_x);
    const embed_i64 coarse_y = ragdoll_coarse((embed_i32)bone_y);
    // each part is inside 2 to the power 15, and each product and sum fits 31 bits
    const embed_i64 along = (reference_x * coarse_x) + (reference_y * coarse_y);
    const embed_i64 across = (reference_x * coarse_y) - (reference_y * coarse_x);
    // a limit in 16.16 is at most 2 to the power 16, and each product with a part of 31 bits fits 48 bits
    const embed_i64 after_low = ((embed_i64)step->low_cosine[at] * across) - ((embed_i64)step->low_sine[at] * along);
    const embed_i64 before_high =
        (along * (embed_i64)step->high_sine[at]) - (across * (embed_i64)step->high_cosine[at]);
    const int narrow_inside = (after_low >= 0) && (before_high >= 0);
    const int wide_inside = (after_low >= 0) || (before_high >= 0);
    const int inside = (step->wide[at] != 0) ? wide_inside : narrow_inside;
    const embed_i64 near_low = ((embed_i64)step->low_cosine[at] * along) + ((embed_i64)step->low_sine[at] * across);
    const embed_i64 near_high = ((embed_i64)step->high_cosine[at] * along) + ((embed_i64)step->high_sine[at] * across);
    const int low = near_low >= near_high;
    const embed_i64 limit_cosine = low ? step->low_cosine[at] : step->high_cosine[at];
    const embed_i64 limit_sine = low ? step->low_sine[at] : step->high_sine[at];
    // the reference turned by the limit: a part of 2 to the power 15 times a limit of 2 to the power 16 fits 32 bits
    const embed_i64 aimed_x = (reference_x * limit_cosine) - (reference_y * limit_sine);
    const embed_i64 aimed_y = (reference_x * limit_sine) + (reference_y * limit_cosine);
    // the square of a reference inside 2 to the power 15 fits 31 bits, and the square of a bone inside 512 pixels 51
    const embed_i64 reference =
        (embed_i64)arith_root_whole((embed_u64)((reference_x * reference_x) + (reference_y * reference_y)));
    const embed_i64 length = (embed_i64)arith_root_whole((embed_u64)((bone_x * bone_x) + (bone_y * bone_y)));
    const int some = reference != 0;
    const embed_i64 divisor = some ? (reference * PHYSICS_ONE) : 1;
    // an aimed part of 32 bits times a length of 25 bits fits 57 bits, and the quotient keeps the length of the bone
    const embed_i32 turned_x = ragdoll->x[parent] + (embed_i32)((aimed_x * length) / divisor);
    const embed_i32 turned_y = ragdoll->y[parent] + (embed_i32)((aimed_y * length) / divisor);
    const int turns = (step->limit[at] != 0) && some && !inside;
    ragdoll->x[at] = turns ? turned_x : ragdoll->x[at];
    ragdoll->y[at] = turns ? turned_y : ragdoll->y[at];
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

// The point `at` moved from its place at the start of the substep against the tiles. The part of each axis of the
// move that the tiles stop goes into `block`
static void ragdoll_tiled(PhysicsRagdoll *ragdoll, RagdollStep *step, unsigned int at, const PhysicsTiles *tiles)
{
    PhysicsBox box = {.left = step->start_x[at],
                      .top = step->start_y[at],
                      .right = step->start_x[at] + 1,
                      .bottom = step->start_y[at] + 1,
                      .body = at};
    (void)EMBED_CALL(physics_tiles.moved, PhysicsCfg, .tiles = tiles, .box = &box,
                     .dx = ragdoll->x[at] - step->start_x[at], .dy = ragdoll->y[at] - step->start_y[at]);
    step->block_x[at] = ragdoll->x[at] - box.left;
    step->block_y[at] = ragdoll->y[at] - box.top;
    ragdoll->x[at] = box.left;
    ragdoll->y[at] = box.top;
}

// The point `at` moved by the last links from its place after the contacts, against the tiles. Thus a link does not
// pull a point into a solid tile
static void ragdoll_relinked(PhysicsRagdoll *ragdoll, const RagdollStep *step, unsigned int at,
                             const PhysicsTiles *tiles)
{
    PhysicsBox box = {.left = step->contact_x[at],
                      .top = step->contact_y[at],
                      .right = step->contact_x[at] + 1,
                      .bottom = step->contact_y[at] + 1,
                      .body = at};
    (void)EMBED_CALL(physics_tiles.moved, PhysicsCfg, .tiles = tiles, .box = &box,
                     .dx = ragdoll->x[at] - step->contact_x[at], .dy = ragdoll->y[at] - step->contact_y[at]);
    ragdoll->x[at] = box.left;
    ragdoll->y[at] = box.top;
}

// The point `at` kept above the floor `floor`, 0 for none, and its contacts. The depth below the floor goes into
// `block`. Static friction cancels a move along a contact up to its share of the depth
static void ragdoll_floored(PhysicsRagdoll *ragdoll, RagdollStep *step, unsigned int at, embed_i32 floor)
{
    const int below = (floor != 0) && (ragdoll->y[at] > floor);
    const embed_i32 block_y = step->block_y[at] + (below ? (ragdoll->y[at] - floor) : 0);
    const embed_i32 block_x = step->block_x[at];
    step->block_y[at] = block_y;
    ragdoll->y[at] = below ? floor : ragdoll->y[at];
    const embed_i32 grip_y = ragdoll_share(ragdoll_size(block_y), step->static_friction);
    const embed_i32 grip_x = ragdoll_share(ragdoll_size(block_x), step->static_friction);
    const int held_x = (block_y != 0) && (ragdoll_size(ragdoll->x[at] - step->start_x[at]) <= grip_y);
    ragdoll->x[at] = held_x ? step->start_x[at] : ragdoll->x[at];
    const int held_y = (block_x != 0) && (ragdoll_size(ragdoll->y[at] - step->start_y[at]) <= grip_x);
    ragdoll->y[at] = held_y ? step->start_y[at] : ragdoll->y[at];
}

// The speed of the point `at` after the solve of the substep. The move of the substep is the speed. A speed into a
// contact past the rebound comes back by the restitution. Dynamic friction takes its share of the depth off the speed
// along a contact
static void ragdoll_sped(const PhysicsRagdoll *ragdoll, RagdollStep *step, unsigned int at)
{
    const embed_i32 block_x = step->block_x[at];
    const embed_i32 block_y = step->block_y[at];
    const int back_x = (block_x != 0) && (ragdoll_size(step->before_x[at]) > step->rebound_x);
    const int back_y = (block_y != 0) && (ragdoll_size(step->before_y[at]) > step->rebound_y);
    const embed_i32 speed_x =
        back_x ? -ragdoll_share(step->before_x[at], step->restitution) : (ragdoll->x[at] - step->start_x[at]);
    const embed_i32 speed_y =
        back_y ? -ragdoll_share(step->before_y[at], step->restitution) : (ragdoll->y[at] - step->start_y[at]);
    const embed_i32 rub_x = ragdoll_share(ragdoll_size(block_y), step->dynamic_friction);
    const embed_i32 rub_y = ragdoll_share(ragdoll_size(block_x), step->dynamic_friction);
    step->speed_x[at] = speed_x - ragdoll_clamped(speed_x, rub_x);
    step->speed_y[at] = speed_y - ragdoll_clamped(speed_y, rub_y);
}

// The kinds of a pass over the joints of the batches
#define RAGDOLL_BENT 0u
#define RAGDOLL_LIMITED 1u
#define RAGDOLL_LINKED 2u

// One pass of the kind `kind` over the joints of `ragdoll` in the order of its batches, in lanes where `vector` is 1
static void ragdoll_pass(PhysicsRagdoll *ragdoll, const RagdollStep *step, unsigned int batches, int vector,
                         unsigned int kind)
{
    unsigned int first = 0u;
    for (unsigned int batch = 0u; batch < batches; batch += 1u)
    {
        const unsigned int end = ragdoll->batch_end[batch];
#if RAGDOLL_VECTOR
        if (vector && (kind == RAGDOLL_BENT))
        {
            physics_ragdoll_bent_lanes(ragdoll, step, first, end);
        }
        if (vector && (kind == RAGDOLL_LIMITED))
        {
            physics_ragdoll_limited_lanes(ragdoll, step, first, end);
        }
        if (vector && (kind == RAGDOLL_LINKED))
        {
            physics_ragdoll_linked_lanes(ragdoll, step, first, end);
        }
#endif
        for (unsigned int joint = first; !vector && (joint < end); joint += 1u)
        {
            const unsigned int at = ragdoll->order[joint];
            if (kind == RAGDOLL_BENT)
            {
                ragdoll_bent(ragdoll, step, at);
            }
            if (kind == RAGDOLL_LIMITED)
            {
                ragdoll_limited(ragdoll, step, at);
            }
            if (kind == RAGDOLL_LINKED)
            {
                ragdoll_linked(ragdoll, step, at);
            }
        }
        first = end;
    }
}

// One substep `substep`, from 1, of the ragdoll of `args` with `count` points and `batches` batches
static void ragdoll_substep(const PhysicsCfg *args, RagdollStep *step, unsigned int count, unsigned int batches,
                            int vector, unsigned int substep)
{
    PhysicsRagdoll *const ragdoll = args->ragdoll;
    unsigned int at = 0u;
#if RAGDOLL_VECTOR
    for (; vector && ((at + PHYSICS_LANES) <= count); at += PHYSICS_LANES)
    {
        physics_ragdoll_moved_lanes(ragdoll, step, at, substep);
    }
#endif
    for (; at < count; at += 1u)
    {
        ragdoll_moved(ragdoll, step, at, substep);
    }
    ragdoll_pass(ragdoll, step, batches, vector, RAGDOLL_BENT);
    ragdoll_pass(ragdoll, step, batches, vector, RAGDOLL_LIMITED);
    ragdoll_pass(ragdoll, step, batches, vector, RAGDOLL_LINKED);
    for (unsigned int point = 0u; point < count; point += 1u)
    {
        step->block_x[point] = 0;
        step->block_y[point] = 0;
        if (args->tiles != EMBED_NULL)
        {
            ragdoll_tiled(ragdoll, step, point, args->tiles);
        }
    }
    at = 0u;
#if RAGDOLL_VECTOR
    for (; vector && ((at + PHYSICS_LANES) <= count); at += PHYSICS_LANES)
    {
        physics_ragdoll_floored_lanes(ragdoll, step, at, args->floor);
    }
#endif
    for (; at < count; at += 1u)
    {
        ragdoll_floored(ragdoll, step, at, args->floor);
    }
    const embed_word bytes = (embed_word)count * EMBED_SIZEOF(embed_i32);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = step->contact_x, .src = ragdoll->x, .bytes = bytes);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = step->contact_y, .src = ragdoll->y, .bytes = bytes);
    ragdoll_pass(ragdoll, step, batches, vector, RAGDOLL_LINKED);
    for (unsigned int point = 0u; (args->tiles != EMBED_NULL) && (point < count); point += 1u)
    {
        ragdoll_relinked(ragdoll, step, point, args->tiles);
    }
    at = 0u;
#if RAGDOLL_VECTOR
    for (; vector && ((at + PHYSICS_LANES) <= count); at += PHYSICS_LANES)
    {
        physics_ragdoll_sped_lanes(ragdoll, step, at);
    }
#endif
    for (; at < count; at += 1u)
    {
        ragdoll_sped(ragdoll, step, at);
    }
}

// One step of the ragdoll of `args`, in lanes where `lanes` is 1 and the target has vectors, else one joint and one
// point at a time. The place one step before is the place less the speed of the last substep for each substep
static void ragdoll_step(const PhysicsCfg *args, int lanes)
{
    PhysicsRagdoll *const ragdoll = args->ragdoll;
    const unsigned int count = (ragdoll->count < PHYSICS_POINTS) ? ragdoll->count : PHYSICS_POINTS;
    const unsigned int batches = (ragdoll->batches < PHYSICS_POINTS) ? ragdoll->batches : PHYSICS_POINTS;
    const int vector = RAGDOLL_VECTOR && lanes;
    RagdollStep step;
    ragdoll_tabled(ragdoll, count, &step, args);
    for (unsigned int substep = 1u; substep <= PHYSICS_SUBSTEPS; substep += 1u)
    {
        ragdoll_substep(args, &step, count, batches, vector, substep);
    }
    for (unsigned int point = 0u; point < count; point += 1u)
    {
        ragdoll->x_previous[point] = ragdoll->x[point] - (step.speed_x[point] * (embed_i32)PHYSICS_SUBSTEPS);
        ragdoll->y_previous[point] = ragdoll->y[point] - (step.speed_y[point] * (embed_i32)PHYSICS_SUBSTEPS);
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

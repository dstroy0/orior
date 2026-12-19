// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_ragdoll_lanes.c: the ragdoll step in vectors of PHYSICS_LANES lanes. A move and a floor take PHYSICS_LANES
// points that follow each other. A batch of joints reads the places of its points into lanes, solves each lane, and
// writes the places back. The joints of a batch do not meet. Thus no lane reads a place that another lane writes.
#include "physics_ragdoll_lanes.h"

#if RAGDOLL_VECTOR
// each lane of `value` as 1/64 of a pixel, kept inside 512 pixels, as ragdoll_coarse gives it
static RagdollWides lanes_coarse(RagdollWords value)
{
    const RagdollWides coarse = __builtin_convertvector(value / 1024, RagdollWides);
    return __builtin_elementwise_max(__builtin_elementwise_min(coarse, lanes_splat(RAGDOLL_COARSE_MOST)),
                                     lanes_splat(-RAGDOLL_COARSE_MOST));
}

// The points of the joints in `order` from `first` to `end` into `points`, their parents into `parents`, and their
// bases into `bases`. A lane past the end takes the first joint, and the batch does not write it back
static void lanes_points(const PhysicsRagdoll *ragdoll, unsigned int first, unsigned int end, unsigned char *points,
                         unsigned char *parents, unsigned char *bases)
{
    for (unsigned int lane = 0u; lane < PHYSICS_LANES; lane += 1u)
    {
        const unsigned int joint = ((first + lane) < end) ? (first + lane) : first;
        points[lane] = ragdoll->order[joint];
        parents[lane] = ragdoll->parent[points[lane]];
        // a base is below PHYSICS_POINTS, which fits a byte
        bases[lane] = (unsigned char)ragdoll_base(ragdoll, points[lane]);
    }
}

// The places `x` and `y` of the joints of the lanes before `count` put back in the table of `ragdoll` at `points`.
// Each lane writes its own point, and that write is the step of the scatter itself
static void lanes_scattered(PhysicsRagdoll *ragdoll, const unsigned char *points, unsigned int count, RagdollWords x,
                            RagdollWords y)
{
    for (unsigned int lane = 0u; lane < count; lane += 1u)
    {
        ragdoll->x[points[lane]] = x[lane];
        ragdoll->y[points[lane]] = y[lane];
    }
}

// The move of each lane of a target from `before` to `after` up to the end of the substep `substep`, as ragdoll_part
// gives it
static RagdollWords lanes_part(RagdollWords before, RagdollWords after, unsigned int substep)
{
    const RagdollWides gap = lanes_wide(after) - lanes_wide(before);
    return __builtin_convertvector((gap * (embed_i64)substep) / (embed_i64)PHYSICS_SUBSTEPS, RagdollWords);
}

void physics_ragdoll_bent_lanes(PhysicsRagdoll *ragdoll, const RagdollStep *step, unsigned int first, unsigned int end)
{
    unsigned char points[PHYSICS_LANES];
    unsigned char parents[PHYSICS_LANES];
    unsigned char bases[PHYSICS_LANES];
    lanes_points(ragdoll, first, end, points, parents, bases);
    const RagdollWords parent_x = lanes_gathered(ragdoll->x, parents);
    const RagdollWords parent_y = lanes_gathered(ragdoll->y, parents);
    const RagdollWords target_parent_x = lanes_gathered(ragdoll->target_x, parents);
    const RagdollWords target_parent_y = lanes_gathered(ragdoll->target_y, parents);
    const RagdollWides pose_x = lanes_coarse(target_parent_x - lanes_gathered(ragdoll->target_x, bases));
    const RagdollWides pose_y = lanes_coarse(target_parent_y - lanes_gathered(ragdoll->target_y, bases));
    const RagdollWides held_x = lanes_coarse(parent_x - lanes_gathered(ragdoll->x, bases));
    const RagdollWides held_y = lanes_coarse(parent_y - lanes_gathered(ragdoll->y, bases));
    // each part is inside 2 to the power 15. Each square sum is then below 2 to the power 31, and their product fits
    const RagdollRoots lengths = lanes_root((RagdollRoots)((pose_x * pose_x) + (pose_y * pose_y)) *
                                            (RagdollRoots)((held_x * held_x) + (held_y * held_y)));
    // a compare of lanes without a sign gives lanes of all ones or of 0, and those bits hold with a sign
    const RagdollWides still = (RagdollWides)(lengths == 0ULL);
    const RagdollWides cosine = lanes_select(still, lanes_splat(1), (pose_x * held_x) + (pose_y * held_y));
    const RagdollWides sine = lanes_select(still, lanes_splat(0), (pose_x * held_y) - (pose_y * held_x));
    // the root of a product below 2 to the power 62 fits 31 bits, and holds with a sign
    const RagdollWides divisor = lanes_select(still, lanes_splat(1), (RagdollWides)lengths);
    const RagdollWords x = lanes_gathered(ragdoll->x, points);
    const RagdollWords y = lanes_gathered(ragdoll->y, points);
    const RagdollWides bone_x = lanes_wide(lanes_gathered(ragdoll->target_x, points)) - lanes_wide(target_parent_x);
    const RagdollWides bone_y = lanes_wide(lanes_gathered(ragdoll->target_y, points)) - lanes_wide(target_parent_y);
    // a bone of a pose inside 512 pixels times a cosine or a sine below 2 to the power 31 fits 64 bits
    const RagdollWords aimed_x =
        parent_x + __builtin_convertvector(((cosine * bone_x) - (sine * bone_y)) / divisor, RagdollWords);
    const RagdollWords aimed_y =
        parent_y + __builtin_convertvector(((sine * bone_x) + (cosine * bone_y)) / divisor, RagdollWords);
    const RagdollWords change_x =
        ((x - lanes_gathered(step->start_x, points)) - (parent_x - lanes_gathered(step->start_x, parents))) -
        (lanes_gathered(step->move_x, points) - lanes_gathered(step->move_x, parents));
    const RagdollWords change_y =
        ((y - lanes_gathered(step->start_y, points)) - (parent_y - lanes_gathered(step->start_y, parents))) -
        (lanes_gathered(step->move_y, points) - lanes_gathered(step->move_y, parents));
    const RagdollWords spring = lanes_gathered(step->spring, points);
    const RagdollWords damper = lanes_gathered(step->damper, points);
    const RagdollWords pull_x = lanes_share(x - aimed_x, spring) + lanes_share(change_x, damper);
    const RagdollWords pull_y = lanes_share(y - aimed_y, spring) + lanes_share(change_y, damper);
    const RagdollWords own = lanes_gathered(step->own, points);
    const RagdollWords kept = lanes_gathered(step->kept, points);
    const unsigned int count = end - first;
    lanes_scattered(ragdoll, points, count, x - lanes_share(pull_x, own), y - lanes_share(pull_y, own));
    lanes_scattered(ragdoll, parents, count, parent_x + lanes_share(pull_x, kept),
                    parent_y + lanes_share(pull_y, kept));
}

void physics_ragdoll_limited_lanes(PhysicsRagdoll *ragdoll, const RagdollStep *step, unsigned int first,
                                   unsigned int end)
{
    unsigned char points[PHYSICS_LANES];
    unsigned char parents[PHYSICS_LANES];
    unsigned char bases[PHYSICS_LANES];
    lanes_points(ragdoll, first, end, points, parents, bases);
    const RagdollWords parent_x = lanes_gathered(ragdoll->x, parents);
    const RagdollWords parent_y = lanes_gathered(ragdoll->y, parents);
    const RagdollWords x = lanes_gathered(ragdoll->x, points);
    const RagdollWords y = lanes_gathered(ragdoll->y, points);
    const RagdollWides reference_x = lanes_coarse(parent_x - lanes_gathered(ragdoll->x, bases));
    const RagdollWides reference_y = lanes_coarse(parent_y - lanes_gathered(ragdoll->y, bases));
    const RagdollWides bone_x = lanes_wide(x) - lanes_wide(parent_x);
    const RagdollWides bone_y = lanes_wide(y) - lanes_wide(parent_y);
    const RagdollWides coarse_x = lanes_coarse(x - parent_x);
    const RagdollWides coarse_y = lanes_coarse(y - parent_y);
    // each part is inside 2 to the power 15, and each product and sum fits 31 bits
    const RagdollWides along = (reference_x * coarse_x) + (reference_y * coarse_y);
    const RagdollWides across = (reference_x * coarse_y) - (reference_y * coarse_x);
    const RagdollWides low_cosine = lanes_wide(lanes_gathered(step->low_cosine, points));
    const RagdollWides low_sine = lanes_wide(lanes_gathered(step->low_sine, points));
    const RagdollWides high_cosine = lanes_wide(lanes_gathered(step->high_cosine, points));
    const RagdollWides high_sine = lanes_wide(lanes_gathered(step->high_sine, points));
    // a limit in 16.16 is at most 2 to the power 16, and each product with a part of 31 bits fits 48 bits
    const RagdollWides after_low = (low_cosine * across) - (low_sine * along);
    const RagdollWides before_high = (along * high_sine) - (across * high_cosine);
    // a compare gives all ones in a lane where it holds
    const RagdollWides narrow_inside = (RagdollWides)(after_low >= 0) & (RagdollWides)(before_high >= 0);
    const RagdollWides wide_inside = (RagdollWides)(after_low >= 0) | (RagdollWides)(before_high >= 0);
    const RagdollWides wide = lanes_wide(lanes_gathered(step->wide, points));
    const RagdollWides inside = lanes_select(wide, wide_inside, narrow_inside);
    const RagdollWides near_low = (low_cosine * along) + (low_sine * across);
    const RagdollWides near_high = (high_cosine * along) + (high_sine * across);
    const RagdollWides low = (RagdollWides)(near_low >= near_high);
    const RagdollWides limit_cosine = lanes_select(low, low_cosine, high_cosine);
    const RagdollWides limit_sine = lanes_select(low, low_sine, high_sine);
    // the reference turned by the limit: a part of 2 to the power 15 times a limit of 2 to the power 16 fits 32 bits
    const RagdollWides aimed_x = (reference_x * limit_cosine) - (reference_y * limit_sine);
    const RagdollWides aimed_y = (reference_x * limit_sine) + (reference_y * limit_cosine);
    // the square of a reference inside 2 to the power 15 fits 31 bits, and the square of a bone inside 512 pixels 51
    const RagdollWides reference = lanes_length((reference_x * reference_x) + (reference_y * reference_y));
    const RagdollWides length = lanes_length((bone_x * bone_x) + (bone_y * bone_y));
    const RagdollWides some = (RagdollWides)(reference != 0);
    const RagdollWides divisor = lanes_select(some, reference * (embed_i64)PHYSICS_ONE, lanes_splat(1));
    // an aimed part of 32 bits times a length of 25 bits fits 57 bits, and the quotient keeps the length of the bone
    const RagdollWords turned_x = parent_x + __builtin_convertvector((aimed_x * length) / divisor, RagdollWords);
    const RagdollWords turned_y = parent_y + __builtin_convertvector((aimed_y * length) / divisor, RagdollWords);
    const RagdollWides turns = lanes_wide(lanes_gathered(step->limit, points)) & some & ~inside;
    const RagdollWords chosen = __builtin_convertvector(turns, RagdollWords);
    lanes_scattered(ragdoll, points, end - first, lanes_pick(chosen, turned_x, x), lanes_pick(chosen, turned_y, y));
}

void physics_ragdoll_linked_lanes(PhysicsRagdoll *ragdoll, const RagdollStep *step, unsigned int first,
                                  unsigned int end)
{
    unsigned char points[PHYSICS_LANES];
    unsigned char parents[PHYSICS_LANES];
    unsigned char bases[PHYSICS_LANES];
    lanes_points(ragdoll, first, end, points, parents, bases);
    const RagdollWords x = lanes_gathered(ragdoll->x, points);
    const RagdollWords y = lanes_gathered(ragdoll->y, points);
    const RagdollWords parent_x = lanes_gathered(ragdoll->x, parents);
    const RagdollWords parent_y = lanes_gathered(ragdoll->y, parents);
    const RagdollWides across = lanes_wide(x) - lanes_wide(parent_x);
    const RagdollWides down = lanes_wide(y) - lanes_wide(parent_y);
    // a link inside 16384 pixels has a square below 2 to the power 61, which holds without a sign
    const RagdollWides length = lanes_length((across * across) + (down * down));
    // a compare gives all ones in a lane where it holds, and the mask with 1 is then 1
    const RagdollWides some = (RagdollWides)(length != 0) & (embed_i64)1;
    const RagdollWides change = (length - lanes_wide(lanes_gathered(ragdoll->rest, points))) * some;
    const RagdollWides divisor = length + ((embed_i64)1 - some);
    // a change of a link inside 16384 pixels fits 32 bits
    const RagdollWords whole_x = __builtin_convertvector((across * change) / divisor, RagdollWords);
    const RagdollWords whole_y = __builtin_convertvector((down * change) / divisor, RagdollWords);
    const RagdollWords given = lanes_gathered(step->given, points);
    const RagdollWords moved_x = lanes_share(whole_x, given);
    const RagdollWords moved_y = lanes_share(whole_y, given);
    const unsigned int count = end - first;
    lanes_scattered(ragdoll, points, count, x - (whole_x - moved_x), y - (whole_y - moved_y));
    lanes_scattered(ragdoll, parents, count, parent_x + moved_x, parent_y + moved_y);
}

void physics_ragdoll_moved_lanes(PhysicsRagdoll *ragdoll, RagdollStep *step, unsigned int at, unsigned int substep)
{
    const RagdollWords before_target_x = lanes_loaded(ragdoll->target_x_previous, at);
    const RagdollWords before_target_y = lanes_loaded(ragdoll->target_y_previous, at);
    const RagdollWords target_x = lanes_loaded(ragdoll->target_x, at);
    const RagdollWords target_y = lanes_loaded(ragdoll->target_y, at);
    const RagdollWords reach_x = lanes_part(before_target_x, target_x, substep);
    const RagdollWords reach_y = lanes_part(before_target_y, target_y, substep);
    const RagdollWords shift_x = reach_x - lanes_part(before_target_x, target_x, substep - 1u);
    const RagdollWords shift_y = reach_y - lanes_part(before_target_y, target_y, substep - 1u);
    const RagdollWords place_x = before_target_x + reach_x;
    const RagdollWords place_y = before_target_y + reach_y;
    const RagdollWords before_x = lanes_loaded(step->speed_x, at) + lanes_loaded(step->gravity_x, at);
    const RagdollWords before_y = lanes_loaded(step->speed_y, at) + lanes_loaded(step->gravity_y, at);
    const RagdollWords rooted = lanes_loaded(step->rooted, at);
    const RagdollWords spring = lanes_loaded(step->spring, at) & rooted;
    const RagdollWords damper = lanes_loaded(step->damper, at) & rooted;
    const RagdollWords x = lanes_loaded(ragdoll->x, at);
    const RagdollWords y = lanes_loaded(ragdoll->y, at);
    const RagdollWords moved_x = x + before_x;
    const RagdollWords moved_y = y + before_y;
    lanes_stored(step->move_x, at, shift_x);
    lanes_stored(step->move_y, at, shift_y);
    lanes_stored(step->before_x, at, before_x);
    lanes_stored(step->before_y, at, before_y);
    lanes_stored(step->start_x, at, x);
    lanes_stored(step->start_y, at, y);
    lanes_stored(ragdoll->x, at,
                 moved_x - lanes_share(moved_x - place_x, spring) - lanes_share(before_x - shift_x, damper));
    lanes_stored(ragdoll->y, at,
                 moved_y - lanes_share(moved_y - place_y, spring) - lanes_share(before_y - shift_y, damper));
}

void physics_ragdoll_floored_lanes(PhysicsRagdoll *ragdoll, RagdollStep *step, unsigned int at, embed_i32 floor)
{
    const RagdollWords zero = {0};
    const RagdollWords start_x = lanes_loaded(step->start_x, at);
    const RagdollWords start_y = lanes_loaded(step->start_y, at);
    const RagdollWords block_x = lanes_loaded(step->block_x, at);
    const RagdollWords y_moved = lanes_loaded(ragdoll->y, at);
    const embed_i32 some = (floor != 0) ? -1 : 0;
    // a compare gives all ones in a lane where it holds
    const RagdollWords below = (y_moved > floor) & some;
    const RagdollWords block_y = lanes_loaded(step->block_y, at) + ((y_moved - floor) & below);
    const RagdollWords y_floored = lanes_pick(below, zero + floor, y_moved);
    const RagdollWords grip_y = lanes_share(lanes_size(block_y), zero + step->static_friction);
    const RagdollWords grip_x = lanes_share(lanes_size(block_x), zero + step->static_friction);
    const RagdollWords x_moved = lanes_loaded(ragdoll->x, at);
    const RagdollWords held_x = (block_y != 0) & (lanes_size(x_moved - start_x) <= grip_y);
    const RagdollWords x = lanes_pick(held_x, start_x, x_moved);
    const RagdollWords held_y = (block_x != 0) & (lanes_size(y_floored - start_y) <= grip_x);
    const RagdollWords y = lanes_pick(held_y, start_y, y_floored);
    lanes_stored(step->block_y, at, block_y);
    lanes_stored(ragdoll->x, at, x);
    lanes_stored(ragdoll->y, at, y);
}

void physics_ragdoll_sped_lanes(const PhysicsRagdoll *ragdoll, RagdollStep *step, unsigned int at)
{
    const RagdollWords zero = {0};
    const RagdollWords x = lanes_loaded(ragdoll->x, at);
    const RagdollWords y = lanes_loaded(ragdoll->y, at);
    const RagdollWords start_x = lanes_loaded(step->start_x, at);
    const RagdollWords start_y = lanes_loaded(step->start_y, at);
    const RagdollWords before_x = lanes_loaded(step->before_x, at);
    const RagdollWords before_y = lanes_loaded(step->before_y, at);
    const RagdollWords block_x = lanes_loaded(step->block_x, at);
    const RagdollWords block_y = lanes_loaded(step->block_y, at);
    // a compare gives all ones in a lane where it holds
    const RagdollWords back_x = (block_x != 0) & (lanes_size(before_x) > step->rebound_x);
    const RagdollWords back_y = (block_y != 0) & (lanes_size(before_y) > step->rebound_y);
    const RagdollWords restitution = zero + step->restitution;
    const RagdollWords speed_x = lanes_pick(back_x, -lanes_share(before_x, restitution), x - start_x);
    const RagdollWords speed_y = lanes_pick(back_y, -lanes_share(before_y, restitution), y - start_y);
    const RagdollWords rub_x = lanes_share(lanes_size(block_y), zero + step->dynamic_friction);
    const RagdollWords rub_y = lanes_share(lanes_size(block_x), zero + step->dynamic_friction);
    lanes_stored(step->speed_x, at, speed_x - lanes_clamped(speed_x, rub_x));
    lanes_stored(step->speed_y, at, speed_y - lanes_clamped(speed_y, rub_y));
}
#endif

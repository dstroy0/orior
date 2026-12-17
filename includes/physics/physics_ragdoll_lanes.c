// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_ragdoll_lanes.c: the ragdoll step in vectors of PHYSICS_LANES lanes. A move and a floor take PHYSICS_LANES
// points that follow each other. A batch of joints reads the places of its points into lanes, solves each lane, and
// writes the places back. The joints of a batch do not meet. Thus no lane reads a place that another lane writes.
//
// Each lane takes the operators of C that the scalar form takes, in the same order. A compare gives a lane of all ones
// or of 0, and a select takes the bits of one side through it. The whole root takes the root of the double in each
// lane, then one correction down and one up, as physics_root does
#include "physics_ragdoll_internal.h"

#if RAGDOLL_VECTOR
#include "memoria_operor/memoria_operor.h"

// eight values of 32 bits with a sign, and eight of 64 bits with a sign and without
typedef embed_i32 RagdollWords EMBED_VECTOR(32);
typedef embed_i64 RagdollWides EMBED_VECTOR(64);
typedef embed_u64 RagdollRoots EMBED_VECTOR(64);
typedef double RagdollDoubles EMBED_VECTOR(64);

// the lanes of the table `table` from the point `at`
static RagdollWords lanes_loaded(const embed_i32 *table, unsigned int at)
{
    RagdollWords lanes = {0};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &lanes, .src = &table[at], .bytes = sizeof(lanes));
    return lanes;
}

// the lanes `lanes` put back in the table `table` from the point `at`
static void lanes_stored(embed_i32 *table, unsigned int at, RagdollWords lanes)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &table[at], .src = &lanes, .bytes = sizeof(lanes));
}

// The lanes of the table `table` at the points `points`. Each lane reads its own point, and that read is the step of
// the gather itself
static RagdollWords lanes_gathered(const embed_i32 *table, const unsigned char *points)
{
    RagdollWords lanes = {0};
    for (unsigned int lane = 0u; lane < PHYSICS_LANES; lane += 1u)
    {
        lanes[lane] = table[points[lane]];
    }
    return lanes;
}

// the share `share` of each lane of `value`, rounded toward 0, as ragdoll_share gives it
static RagdollWords lanes_share(RagdollWords value, RagdollWords share)
{
    const RagdollWides product =
        __builtin_convertvector(value, RagdollWides) * __builtin_convertvector(share, RagdollWides);
    return __builtin_convertvector(product / (embed_i64)PHYSICS_ONE, RagdollWords);
}

// the value `value` in each lane
static RagdollWides lanes_splat(embed_i64 value)
{
    const RagdollWides lanes = {0};
    return lanes + value;
}

// each lane of `one` where the lane of `mask` is all ones, else the lane of `other`
static RagdollWides lanes_select(RagdollWides mask, RagdollWides one, RagdollWides other)
{
    return (one & mask) | (other & ~mask);
}

// each lane of `value` as 1/64 of a pixel, kept inside 512 pixels, as ragdoll_coarse gives it
static RagdollWides lanes_coarse(RagdollWords value)
{
    const RagdollWides coarse = __builtin_convertvector(value / 1024, RagdollWides);
    return __builtin_elementwise_max(__builtin_elementwise_min(coarse, lanes_splat(RAGDOLL_COARSE_MOST)),
                                     lanes_splat(-RAGDOLL_COARSE_MOST));
}

// the whole root of each lane of `square`, each below 2 to the power 62, as physics_root gives it
static RagdollRoots lanes_root(RagdollRoots square)
{
    RagdollRoots root = __builtin_convertvector(
        __builtin_elementwise_sqrt(__builtin_convertvector(square, RagdollDoubles)), RagdollRoots);
    // a compare gives all ones in a lane where it holds, and the mask with 1 is then 1
    root -= (RagdollRoots)((root * root) > square) & 1ULL;
    root += (RagdollRoots)(((root + 1ULL) * (root + 1ULL)) <= square) & 1ULL;
    return root;
}

// The points of the joints in `order` from `first` to `end` into `points`, and their parents into `parents`. A lane
// past the end takes the first joint, and the batch does not write it back
static void lanes_points(const PhysicsRagdoll *ragdoll, unsigned int first, unsigned int end, unsigned char *points,
                         unsigned char *parents)
{
    for (unsigned int lane = 0u; lane < PHYSICS_LANES; lane += 1u)
    {
        const unsigned int joint = ((first + lane) < end) ? (first + lane) : first;
        points[lane] = ragdoll->order[joint];
        parents[lane] = ragdoll->parent[points[lane]];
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

void physics_ragdoll_bent_lanes(PhysicsRagdoll *ragdoll, const RagdollStep *step, unsigned int first, unsigned int end)
{
    unsigned char points[PHYSICS_LANES];
    unsigned char parents[PHYSICS_LANES];
    unsigned char bases[PHYSICS_LANES];
    lanes_points(ragdoll, first, end, points, parents);
    for (unsigned int lane = 0u; lane < PHYSICS_LANES; lane += 1u)
    {
        const unsigned int above = ragdoll->parent[parents[lane]];
        // a point is below PHYSICS_POINTS, which fits a byte
        bases[lane] = (unsigned char)((above < parents[lane]) ? above : parents[lane]);
    }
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
    const RagdollWides bone_x = __builtin_convertvector(lanes_gathered(ragdoll->target_x, points), RagdollWides) -
                                __builtin_convertvector(target_parent_x, RagdollWides);
    const RagdollWides bone_y = __builtin_convertvector(lanes_gathered(ragdoll->target_y, points), RagdollWides) -
                                __builtin_convertvector(target_parent_y, RagdollWides);
    // a bone of a pose inside 512 pixels times a cosine or a sine below 2 to the power 31 fits 64 bits
    const RagdollWords aimed_x =
        parent_x + __builtin_convertvector(((cosine * bone_x) - (sine * bone_y)) / divisor, RagdollWords);
    const RagdollWords aimed_y =
        parent_y + __builtin_convertvector(((sine * bone_x) + (cosine * bone_y)) / divisor, RagdollWords);
    const RagdollWords strength = lanes_gathered(step->strength, points);
    const RagdollWords halves = lanes_gathered(step->halves, points);
    const RagdollWords move_x = lanes_share(aimed_x - x, strength) / halves;
    const RagdollWords move_y = lanes_share(aimed_y - y, strength) / halves;
    const RagdollWords kept = halves - 1;
    const unsigned int count = end - first;
    lanes_scattered(ragdoll, points, count, x + move_x, y + move_y);
    lanes_scattered(ragdoll, parents, count, parent_x - (move_x * kept), parent_y - (move_y * kept));
}

void physics_ragdoll_linked_lanes(PhysicsRagdoll *ragdoll, const RagdollStep *step, unsigned int first,
                                  unsigned int end)
{
    unsigned char points[PHYSICS_LANES];
    unsigned char parents[PHYSICS_LANES];
    lanes_points(ragdoll, first, end, points, parents);
    const RagdollWords x = lanes_gathered(ragdoll->x, points);
    const RagdollWords y = lanes_gathered(ragdoll->y, points);
    const RagdollWords parent_x = lanes_gathered(ragdoll->x, parents);
    const RagdollWords parent_y = lanes_gathered(ragdoll->y, parents);
    const RagdollWides across =
        __builtin_convertvector(x, RagdollWides) - __builtin_convertvector(parent_x, RagdollWides);
    const RagdollWides down =
        __builtin_convertvector(y, RagdollWides) - __builtin_convertvector(parent_y, RagdollWides);
    // a link inside 16384 pixels has a square below 2 to the power 61, which holds without a sign
    const RagdollWides length = (RagdollWides)lanes_root((RagdollRoots)((across * across) + (down * down)));
    // a compare gives all ones in a lane where it holds, and the mask with 1 is then 1
    const RagdollWides some = (RagdollWides)(length != 0) & (embed_i64)1;
    const RagdollWides change =
        (length - __builtin_convertvector(lanes_gathered(ragdoll->rest, points), RagdollWides)) * some;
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

void physics_ragdoll_moved_lanes(PhysicsRagdoll *ragdoll, const RagdollStep *step, unsigned int at)
{
    const RagdollWords x = lanes_loaded(ragdoll->x, at);
    const RagdollWords y = lanes_loaded(ragdoll->y, at);
    const RagdollWords target_x = lanes_loaded(ragdoll->target_x, at);
    const RagdollWords target_y = lanes_loaded(ragdoll->target_y, at);
    const RagdollWords target_speed_x = target_x - lanes_loaded(ragdoll->target_x_previous, at);
    const RagdollWords target_speed_y = target_y - lanes_loaded(ragdoll->target_y_previous, at);
    const RagdollWords damping_kept = lanes_loaded(step->damping_kept, at);
    const RagdollWords pull = lanes_loaded(step->pull, at);
    const RagdollWords kept_x =
        target_speed_x + lanes_share((x - lanes_loaded(ragdoll->x_previous, at)) - target_speed_x, damping_kept);
    const RagdollWords kept_y =
        target_speed_y + lanes_share((y - lanes_loaded(ragdoll->y_previous, at)) - target_speed_y, damping_kept);
    const RagdollWords pull_x = lanes_share(target_x - x, pull);
    const RagdollWords pull_y = lanes_share(target_y - y, pull) + lanes_loaded(step->gravity, at);
    lanes_stored(ragdoll->x_previous, at, x);
    lanes_stored(ragdoll->y_previous, at, y);
    lanes_stored(ragdoll->x, at, x + kept_x + pull_x);
    lanes_stored(ragdoll->y, at, y + kept_y + pull_y);
}

void physics_ragdoll_floored_lanes(PhysicsRagdoll *ragdoll, const RagdollStep *step, unsigned int at, embed_i32 floor)
{
    const RagdollWords y = lanes_loaded(ragdoll->y, at);
    const RagdollWords x = lanes_loaded(ragdoll->x, at);
    const RagdollWords x_previous = lanes_loaded(ragdoll->x_previous, at);
    const embed_i32 some = (floor != 0) ? -1 : 0;
    // a compare gives all ones in a lane where it holds
    const RagdollWords below = (y > floor) & some;
    RagdollWords tiled = {0};
    for (unsigned int lane = 0u; lane < PHYSICS_LANES; lane += 1u)
    {
        // each lane takes the bit of its own point, and that bit is a step of the floor itself
        tiled[lane] = -(embed_i32)((step->landed >> (at + lane)) & 1u);
    }
    const RagdollWords landed = below | tiled;
    const RagdollWords rubbed = x - ((x - x_previous) / 2);
    lanes_stored(ragdoll->y, at, (floor & below) | (y & ~below));
    lanes_stored(ragdoll->x_previous, at, (rubbed & landed) | (x_previous & ~landed));
}
#endif

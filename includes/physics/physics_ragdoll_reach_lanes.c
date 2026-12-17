// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_ragdoll_reach_lanes.c: a batch of reaches in one vector of PHYSICS_LANES lanes. Each lane reads the targets
// of the root, the joint and the end of one reach, and it solves that reach as reach_solved does. Then each lane
// writes its joint and its end. Last, the points under each end move by blocks of PHYSICS_LANES points. No two
// reaches of a batch meet, and so no lane reads a target that another lane writes
#include "physics_ragdoll_lanes.h"

#if RAGDOLL_VECTOR
_Static_assert((PHYSICS_POINTS % PHYSICS_LANES) == 0u, "the points of a ragdoll fill whole blocks of lanes");

// the place of each lane in a block of points
static const RagdollWords s_lane_places = {0, 1, 2, 3, 4, 5, 6, 7};

// A reach of one lane before its solve: its points, and its place, softness, mix and bend. A lane past the end of
// the batch takes the first reach, and it writes nothing back
typedef struct
{
    unsigned char roots[PHYSICS_LANES];
    unsigned char joints[PHYSICS_LANES];
    unsigned char ends[PHYSICS_LANES];
    RagdollWords target_x;
    RagdollWords target_y;
    RagdollWords softness;
    RagdollWords mix;
    RagdollWords bend;
} ReachLanes;

// the reaches in `order` of `batched` from `first` to `end` into `lanes`
static void reach_lanes_read(const PhysicsReach *reaches, const RagdollReaches *batched, unsigned int first,
                             unsigned int end, ReachLanes *lanes)
{
    for (unsigned int lane = 0u; lane < PHYSICS_LANES; lane += 1u)
    {
        const unsigned int at = ((first + lane) < end) ? (first + lane) : first;
        const PhysicsReach *const reach = &reaches[batched->order[at]];
        lanes->roots[lane] = reach->root;
        lanes->joints[lane] = (reach->joint != PHYSICS_NO_PARENT) ? reach->joint : reach->root;
        lanes->ends[lane] = reach->end;
        lanes->target_x[lane] = reach->target_x;
        lanes->target_y[lane] = reach->target_y;
        lanes->softness[lane] = reach->softness;
        lanes->mix[lane] = reach->mix;
        lanes->bend[lane] = reach->bend;
    }
}

// The move `move_x`, `move_y` of each lane before `count` added to the targets of `ragdoll` at the points under its
// end, in blocks of PHYSICS_LANES points. A point under no end of the batch adds 0
static void reach_lanes_carried(PhysicsRagdoll *ragdoll, const RagdollReaches *batched, const ReachLanes *lanes,
                                unsigned int count, RagdollWords move_x, RagdollWords move_y)
{
    for (unsigned int block = 0u; block < ragdoll->count; block += PHYSICS_LANES)
    {
        RagdollWords x = lanes_loaded(ragdoll->target_x, block);
        RagdollWords y = lanes_loaded(ragdoll->target_y, block);
        for (unsigned int lane = 0u; lane < count; lane += 1u)
        {
            // the bits of a set of points keep their place as a word with a sign, and a shift keeps its low bits
            const RagdollWords bits = (RagdollWords){0} + (embed_i32)batched->below[lanes->ends[lane]];
            const RagdollWords under = -((bits >> (s_lane_places + (embed_i32)block)) & 1);
            x += move_x[lane] & under;
            y += move_y[lane] & under;
        }
        lanes_stored(ragdoll->target_x, block, x);
        lanes_stored(ragdoll->target_y, block, y);
    }
}

void physics_ragdoll_reached_lanes(PhysicsRagdoll *ragdoll, const PhysicsReach *reaches, const RagdollReaches *batched,
                                   unsigned int first, unsigned int end)
{
    ReachLanes lanes;
    reach_lanes_read(reaches, batched, first, end, &lanes);
    const RagdollWides one = lanes_splat(PHYSICS_ONE);
    const RagdollWides root_x = lanes_wide(lanes_gathered(ragdoll->target_x, lanes.roots));
    const RagdollWides root_y = lanes_wide(lanes_gathered(ragdoll->target_y, lanes.roots));
    const RagdollWides joint_x = lanes_wide(lanes_gathered(ragdoll->target_x, lanes.joints));
    const RagdollWides joint_y = lanes_wide(lanes_gathered(ragdoll->target_y, lanes.joints));
    const RagdollWides end_x = lanes_wide(lanes_gathered(ragdoll->target_x, lanes.ends));
    const RagdollWides end_y = lanes_wide(lanes_gathered(ragdoll->target_y, lanes.ends));
    const RagdollWides upper_x = joint_x - root_x;
    const RagdollWides upper_y = joint_y - root_y;
    const RagdollWides lower_x = end_x - joint_x;
    const RagdollWides lower_y = end_y - joint_y;
    const RagdollWides upper = lanes_length((upper_x * upper_x) + (upper_y * upper_y));
    const RagdollWides lower = lanes_length((lower_x * lower_x) + (lower_y * lower_y));
    const RagdollWides across = lanes_wide(lanes.target_x) - root_x;
    const RagdollWides down = lanes_wide(lanes.target_y) - root_y;
    const RagdollWides distance = lanes_length((across * across) + (down * down));
    const RagdollWides whole = upper + lower;
    const RagdollWides softness = lanes_wide(lanes.softness);
    const RagdollWides over = (distance - whole) + softness;
    // a compare of lanes of 64 bits gives lanes of 64 bits, all ones or 0
    const RagdollWides soft = (RagdollWides)(softness > 0);
    const RagdollWides span = lanes_select(soft, 2 * softness, lanes_splat(1));
    const RagdollWides part = (over * PHYSICS_ONE) / span;
    const RagdollWides short_share = __builtin_elementwise_min(part, one) - one;
    const RagdollWides eased = over - ((softness * (one - ((short_share * short_share) / PHYSICS_ONE))) / PHYSICS_ONE);
    const RagdollWides wanted = lanes_select(soft & (RagdollWides)(over > 0), distance - eased, distance);
    const RagdollWides apart = lanes_select((RagdollWides)(upper > lower), upper - lower, lower - upper);
    const RagdollWides length = __builtin_elementwise_max(__builtin_elementwise_min(wanted, whole), apart);
    const RagdollWides chord = length + ((RagdollWides)(length == 0) & 1);
    const RagdollWides along = ((upper * upper) - (lower * lower) + (length * length)) / (2 * chord);
    const RagdollWides rise_square = (upper * upper) - (along * along);
    const RagdollWides rise = lanes_length(__builtin_elementwise_max(rise_square, lanes_splat(0)));
    const RagdollWides turn = (upper_x * (end_y - root_y)) - (upper_y * (end_x - root_x));
    const RagdollWides side =
        lanes_select((RagdollWides)(turn > 0), lanes_splat(1),
                     lanes_select((RagdollWides)(turn < 0), lanes_splat(-1), lanes_wide(lanes.bend)));
    const RagdollWides lift = rise * side;
    const RagdollWides divisor = distance + ((RagdollWides)(distance == 0) & 1);
    const RagdollWords joint_across =
        __builtin_convertvector((root_x + (((along * across) + (lift * down)) / divisor)) - joint_x, RagdollWords);
    const RagdollWords joint_down =
        __builtin_convertvector((root_y + (((along * down) - (lift * across)) / divisor)) - joint_y, RagdollWords);
    const RagdollWords end_across =
        __builtin_convertvector((root_x + ((length * across) / divisor)) - end_x, RagdollWords);
    const RagdollWords end_down = __builtin_convertvector((root_y + ((length * down) / divisor)) - end_y, RagdollWords);
    const RagdollWords mix = __builtin_convertvector(
        lanes_select((RagdollWides)(distance != 0), lanes_wide(lanes.mix), lanes_splat(0)), RagdollWords);
    const RagdollWords joint_to_x = __builtin_convertvector(joint_x, RagdollWords) + lanes_share(joint_across, mix);
    const RagdollWords joint_to_y = __builtin_convertvector(joint_y, RagdollWords) + lanes_share(joint_down, mix);
    const RagdollWords move_x = lanes_share(end_across, mix);
    const RagdollWords move_y = lanes_share(end_down, mix);
    const RagdollWords end_to_x = __builtin_convertvector(end_x, RagdollWords) + move_x;
    const RagdollWords end_to_y = __builtin_convertvector(end_y, RagdollWords) + move_y;
    const unsigned int count = end - first;
    // each lane writes its own joint and its own end, and that write is the step of the scatter itself
    for (unsigned int lane = 0u; lane < count; lane += 1u)
    {
        ragdoll->target_x[lanes.joints[lane]] = joint_to_x[lane];
        ragdoll->target_y[lanes.joints[lane]] = joint_to_y[lane];
        ragdoll->target_x[lanes.ends[lane]] = end_to_x[lane];
        ragdoll->target_y[lanes.ends[lane]] = end_to_y[lane];
    }
    reach_lanes_carried(ragdoll, batched, &lanes, count, move_x, move_y);
}
#endif

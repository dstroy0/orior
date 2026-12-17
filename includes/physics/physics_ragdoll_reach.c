// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_ragdoll_reach.c: the reaches of a ragdoll, as the ik constraint of Spine reaches, on the targets of the
// ragdoll before its step. A limb of two bones has an exact answer with no angle. Its end goes along the line from
// its root to the place. Its joint goes off that line by the root of l1 squared less a squared. Here a is the
// part of l1 along the line. A limb of one bone is a limb of two whose first bone has the length 0.
//
// Two reaches meet where one writes a point that the other reads or writes. A reach reads its root, its joint and its
// end, and it writes its joint, its end and each point under its end. The reaches that do not meet go in one batch,
// as the joints of the step do
#include "physics_ragdoll_internal.h"

_Static_assert(PHYSICS_POINTS <= 32u, "the points of a ragdoll fit the bits of one word");
_Static_assert(PHYSICS_REACHES <= PHYSICS_LANES, "the reaches of one call fit one vector of lanes");

// the bit of the point `at` in a set of points
static embed_u32 reach_bit(unsigned int at)
{
    return (embed_u32)1u << at;
}

// The points under each point of `ragdoll` into `below`, the children first. A parent comes before its child. Thus
// a walk from the last point gives each child its points before its parent takes them
static void reach_below(const PhysicsRagdoll *ragdoll, embed_u32 *below)
{
    for (unsigned int at = 0u; at < PHYSICS_POINTS; at += 1u)
    {
        below[at] = 0u;
    }
    for (unsigned int at = ragdoll->count; at > 1u; at -= 1u)
    {
        const unsigned int point = at - 1u;
        const unsigned int parent = ragdoll->parent[point];
        // a parent past its point is a root, and its bits go to no point
        const unsigned int into = (parent < point) ? parent : point;
        below[into] |= (parent < point) ? (below[point] | reach_bit(point)) : 0u;
    }
}

// The batches of the `count` reaches at `reaches` into `batched`. The answer is 0 where a reach names a point past the
// count of `ragdoll`, else 1
static int reach_batched(const PhysicsRagdoll *ragdoll, const PhysicsReach *reaches, unsigned int count,
                         RagdollReaches *batched)
{
    reach_below(ragdoll, batched->below);
    embed_u32 writes[PHYSICS_REACHES] = {0u};
    embed_u32 reads[PHYSICS_REACHES] = {0u};
    unsigned int sizes[PHYSICS_REACHES] = {0u};
    unsigned char batch_of[PHYSICS_REACHES] = {0u};
    unsigned int batches = 0u;
    int named = 1;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const PhysicsReach *const reach = &reaches[at];
        const int two = reach->joint != PHYSICS_NO_PARENT;
        named = named && (reach->root < ragdoll->count) && (reach->end < ragdoll->count) &&
                (!two || (reach->joint < ragdoll->count));
        const unsigned int joint = (two && (reach->joint < PHYSICS_POINTS)) ? reach->joint : reach->root;
        const unsigned int end = (reach->end < PHYSICS_POINTS) ? reach->end : 0u;
        const embed_u32 written = reach_bit(joint % PHYSICS_POINTS) | reach_bit(end) | batched->below[end];
        const embed_u32 read =
            reach_bit(reach->root % PHYSICS_POINTS) | reach_bit(joint % PHYSICS_POINTS) | reach_bit(end);
        unsigned int batch = 0u;
        for (unsigned int other = 0u; other < batches; other += 1u)
        {
            const int meets = ((written & (writes[other] | reads[other])) != 0u) || ((read & writes[other]) != 0u);
            batch = meets ? (other + 1u) : batch;
        }
        // each step of this search passes one full batch
        while ((batch < batches) && (sizes[batch] >= PHYSICS_LANES))
        {
            batch += 1u;
        }
        batches += (batch == batches) ? 1u : 0u;
        writes[batch] |= written;
        reads[batch] |= read;
        sizes[batch] += 1u;
        // a batch is below PHYSICS_REACHES, which fits a byte
        batch_of[at] = (unsigned char)batch;
    }
    unsigned int filled = 0u;
    for (unsigned int batch = 0u; batch < batches; batch += 1u)
    {
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            // a reach is below PHYSICS_REACHES, which fits a byte
            batched->order[filled] = (unsigned char)at;
            filled += (batch_of[at] == batch) ? 1u : 0u;
        }
        // an end is at most PHYSICS_REACHES, which fits a byte
        batched->batch_end[batch] = (unsigned char)filled;
    }
    batched->batches = batches;
    return named;
}

// The reach `reach` on the targets of `ragdoll`, with `below` the points under its end
static void reach_solved(PhysicsRagdoll *ragdoll, const PhysicsReach *reach, embed_u32 below)
{
    const unsigned int joint = (reach->joint != PHYSICS_NO_PARENT) ? reach->joint : reach->root;
    const embed_i64 root_x = ragdoll->target_x[reach->root];
    const embed_i64 root_y = ragdoll->target_y[reach->root];
    const embed_i64 joint_x = ragdoll->target_x[joint];
    const embed_i64 joint_y = ragdoll->target_y[joint];
    const embed_i64 end_x = ragdoll->target_x[reach->end];
    const embed_i64 end_y = ragdoll->target_y[reach->end];
    const embed_i64 upper_x = joint_x - root_x;
    const embed_i64 upper_y = joint_y - root_y;
    const embed_i64 lower_x = end_x - joint_x;
    const embed_i64 lower_y = end_y - joint_y;
    // a bone inside 512 pixels squared is below 2 to the power 51, and its root holds with a sign
    const embed_i64 upper = (embed_i64)physics_root((embed_u64)((upper_x * upper_x) + (upper_y * upper_y)));
    const embed_i64 lower = (embed_i64)physics_root((embed_u64)((lower_x * lower_x) + (lower_y * lower_y)));
    const embed_i64 across = (embed_i64)reach->target_x - root_x;
    const embed_i64 down = (embed_i64)reach->target_y - root_y;
    // a place inside 16384 pixels squared is below 2 to the power 62, and its root holds with a sign
    const embed_i64 distance = (embed_i64)physics_root((embed_u64)((across * across) + (down * down)));
    const embed_i64 whole = upper + lower;
    const embed_i64 softness = reach->softness;
    const embed_i64 over = (distance - whole) + softness;
    const embed_i64 span = (softness > 0) ? (2 * softness) : 1;
    const embed_i64 part = (over * PHYSICS_ONE) / span;
    const embed_i64 short_share = ((part < PHYSICS_ONE) ? part : PHYSICS_ONE) - PHYSICS_ONE;
    const embed_i64 eased =
        over - ((softness * (PHYSICS_ONE - ((short_share * short_share) / PHYSICS_ONE))) / PHYSICS_ONE);
    const embed_i64 wanted = ((softness > 0) && (over > 0)) ? (distance - eased) : distance;
    const embed_i64 apart = (upper > lower) ? (upper - lower) : (lower - upper);
    const embed_i64 kept = (wanted < whole) ? wanted : whole;
    const embed_i64 length = (kept > apart) ? kept : apart;
    const embed_i64 chord = length + ((length == 0) ? 1 : 0);
    const embed_i64 along = ((upper * upper) - (lower * lower) + (length * length)) / (2 * chord);
    const embed_i64 rise_square = (upper * upper) - (along * along);
    // a square at least 0 and below 2 to the power 51 has a root that holds with a sign
    const embed_i64 rise = (embed_i64)physics_root((embed_u64)((rise_square > 0) ? rise_square : 0));
    const embed_i64 turn = (upper_x * (end_y - root_y)) - (upper_y * (end_x - root_x));
    const embed_i64 side = (turn > 0) ? 1 : ((turn < 0) ? -1 : (embed_i64)reach->bend);
    const embed_i64 lift = rise * side;
    const embed_i64 divisor = distance + ((distance == 0) ? 1 : 0);
    // each new place lies inside 1024 pixels of the root, and each change of a target fits 32 bits
    const embed_i32 joint_across = (embed_i32)((root_x + (((along * across) + (lift * down)) / divisor)) - joint_x);
    const embed_i32 joint_down = (embed_i32)((root_y + (((along * down) - (lift * across)) / divisor)) - joint_y);
    const embed_i32 end_across = (embed_i32)((root_x + ((length * across) / divisor)) - end_x);
    const embed_i32 end_down = (embed_i32)((root_y + ((length * down) / divisor)) - end_y);
    const embed_i32 mix = (distance != 0) ? reach->mix : 0;
    ragdoll->target_x[joint] += ragdoll_share(joint_across, mix);
    ragdoll->target_y[joint] += ragdoll_share(joint_down, mix);
    const embed_i32 move_x = ragdoll_share(end_across, mix);
    const embed_i32 move_y = ragdoll_share(end_down, mix);
    ragdoll->target_x[reach->end] += move_x;
    ragdoll->target_y[reach->end] += move_y;
    for (unsigned int at = 0u; at < ragdoll->count; at += 1u)
    {
        const embed_i32 under = -(embed_i32)((below >> at) & 1u);
        ragdoll->target_x[at] += move_x & under;
        ragdoll->target_y[at] += move_y & under;
    }
}

// The reaches of `args`, in the order of their batches. `lanes` takes each batch in one vector, where the target has
// vectors
static void reach_all(const PhysicsCfg *args, int lanes)
{
    PhysicsRagdoll *const ragdoll = args->ragdoll;
    RagdollReaches batched = {0};
    const unsigned int count = args->count;
    if ((count == 0u) || (count > PHYSICS_REACHES) || (ragdoll->count > PHYSICS_POINTS) ||
        !reach_batched(ragdoll, args->reaches, count, &batched))
    {
        return;
    }
    unsigned int first = 0u;
    for (unsigned int batch = 0u; batch < batched.batches; batch += 1u)
    {
        const unsigned int end = batched.batch_end[batch];
#if RAGDOLL_VECTOR
        if (lanes)
        {
            physics_ragdoll_reached_lanes(ragdoll, args->reaches, &batched, first, end);
            first = end;
            continue;
        }
#else
        (void)lanes;
#endif
        for (unsigned int at = first; at < end; at += 1u)
        {
            const PhysicsReach *const reach = &args->reaches[batched.order[at]];
            reach_solved(ragdoll, reach, batched.below[reach->end]);
        }
        first = end;
    }
}

void physics_ragdoll_reached(const PhysicsCfg *args)
{
    reach_all(args, 1);
}

void physics_ragdoll_reached_scalar(const PhysicsCfg *args)
{
    reach_all(args, 0);
}

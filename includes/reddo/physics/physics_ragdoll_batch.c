// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_ragdoll_batch.c: the batches of the joints of a ragdoll, as a coloring of the graph of its links gives them.
// The joint of a point writes the point and its parent, and it reads the base of the joint. Two joints go in one
// batch only where neither writes a point that the other reads or writes. Thus the lanes of a batch read their points
// at once, solve, and write at once. The places are then the same as one joint after the other in the batch.
//
// A word of 32 bits holds a set of points, one bit for each point. Each joint takes the first batch whose sets do not
// meet its own, and that has fewer than PHYSICS_LANES joints
#include "physics_internal.h"

// the set of the one point `at`, as a bit of a word
static embed_u32 batch_bit(unsigned int at)
{
    return 1u << at;
}

// The share of the move of a link that the parent of each point takes, by the masses of the two ends. Each end of a
// bone takes half of its mass, and a root takes the whole lump. The lighter end moves more: the parent takes the mass
// of the point over the sum of both. Two ends with no mass share the move by half
static void batch_shared(PhysicsRagdoll *ragdoll, unsigned int count)
{
    embed_i64 point_mass[PHYSICS_POINTS] = {0};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int parent = ragdoll->parent[at];
        const int jointed = parent < at;
        const embed_i64 mass = ragdoll->mass[at];
        // a mass below 2^25 and its half sum below 2^30 for 32 points
        point_mass[at] += jointed ? (mass / 2) : mass;
        point_mass[jointed ? parent : at] += jointed ? (mass - (mass / 2)) : 0;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int parent = ragdoll->parent[at];
        const embed_i64 own = point_mass[at];
        const embed_i64 other = point_mass[(parent < at) ? parent : at];
        const embed_i64 sum = own + other;
        const int some = sum > 0;
        // a mass below 2^30 times 2^16 fits 46 bits, and a sum of 0 divides by 1
        const embed_i64 share = (own * PHYSICS_ONE) / (sum + (embed_i64)(some == 0));
        // the share is at most PHYSICS_ONE, which fits 32 bits
        ragdoll->parent_share[at] = some ? (embed_i32)share : (PHYSICS_ONE / 2);
    }
}

// The base of each joint of `ragdoll` is the parent of its parent. For a joint on a root, it is the first upright
// child of the root other than the joint. A point with no such base has PHYSICS_NO_PARENT
static void batch_based(PhysicsRagdoll *ragdoll, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int parent = ragdoll->parent[at];
        const int jointed = parent < at;
        const unsigned int above = jointed ? ragdoll->parent[parent] : PHYSICS_NO_PARENT;
        unsigned int base = (above < parent) ? above : PHYSICS_NO_PARENT;
        // each step of this search tests one point for an upright child of the root, and the first ends it
        for (unsigned int child = 0u; jointed && (base == PHYSICS_NO_PARENT) && (child < count); child += 1u)
        {
            const int upright = (ragdoll->parent[child] == parent) && (child != at) && (ragdoll->upright[child] != 0u);
            base = upright ? child : base;
        }
        // a base is below PHYSICS_POINTS or PHYSICS_NO_PARENT, which a byte holds
        ragdoll->base[at] = (unsigned char)base;
    }
}

void physics_ragdoll_batched(const PhysicsCfg *args)
{
    PhysicsRagdoll *const ragdoll = args->ragdoll;
    const unsigned int count = (ragdoll->count < PHYSICS_POINTS) ? ragdoll->count : PHYSICS_POINTS;
    embed_u32 writes[PHYSICS_POINTS] = {0u};
    embed_u32 reads[PHYSICS_POINTS] = {0u};
    unsigned char sizes[PHYSICS_POINTS] = {0u};
    unsigned char batch_of[PHYSICS_POINTS] = {0u};
    unsigned int batches = 0u;
    batch_based(ragdoll, count);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int parent = ragdoll->parent[at];
        if (parent >= at)
        {
            continue;
        }
        const unsigned int base = ragdoll->base[at];
        const embed_u32 written = batch_bit(at) | batch_bit(parent);
        const embed_u32 read = (base < PHYSICS_POINTS) ? batch_bit(base) : 0u;
        unsigned int batch = 0u;
        // each step of this search tests the sets of one batch, and a free batch is the end of it
        while ((batch < batches) && (((written & (writes[batch] | reads[batch])) != 0u) ||
                                     ((read & writes[batch]) != 0u) || (sizes[batch] >= PHYSICS_LANES)))
        {
            batch += 1u;
        }
        batches += (batch == batches) ? 1u : 0u;
        writes[batch] |= written;
        reads[batch] |= read;
        sizes[batch] += 1u;
        // a batch is below PHYSICS_POINTS, which fits a byte
        batch_of[at] = (unsigned char)batch;
    }
    // the joints in the order of their batches, each batch in the order of its points
    unsigned int end = 0u;
    for (unsigned int batch = 0u; batch < batches; batch += 1u)
    {
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            const int joins = (ragdoll->parent[at] < at) && (batch_of[at] == batch);
            // a point is below PHYSICS_POINTS, which fits a byte
            ragdoll->order[end] = (unsigned char)at;
            end += joins ? 1u : 0u;
        }
        // an end is at most PHYSICS_POINTS, which fits a byte
        ragdoll->batch_end[batch] = (unsigned char)end;
    }
    ragdoll->batches = batches;
    batch_shared(ragdoll, count);
}

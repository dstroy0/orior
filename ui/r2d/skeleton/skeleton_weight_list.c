// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_weight_list.c: the bones list of the Weights view, with its locks and its names
#include "skeleton_weight_list.h"

#include "../../../includes/reddo/reddo2d/edit_weights_tool.h"

#include "cellularum_laboro/cellularum_laboro.h"

// 1 where the names `name` and `other` are the same
static int names_equal(const char *name, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = other, .cap = REDDO2D_CHAIN_BYTES);
}

static void name_put(char *out, const char *name)
{
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = out, .src = name, .cap = REDDO2D_CHAIN_BYTES);
}

// 1 where the lock `lock` is on the attachment of `args`
static int lock_attached(const R2dSkeletonWeightListCfg *args, const R2dSkeletonWeightsLock *lock)
{
    return names_equal(lock->slot, args->slot) && names_equal(lock->item, args->item);
}

unsigned long long r2d_skeleton_weight_list_locked(const R2dSkeletonWeightListCfg *args)
{
    unsigned long long locked = 0ULL;
    for (unsigned int at = 0u; at < args->lock_count; at += 1u)
    {
        const R2dSkeletonWeightsLock *const lock = &args->locks[at];
        const unsigned int bones = lock_attached(args, lock) ? args->count : 0u;
        for (unsigned int bone = 0u; bone < bones; bone += 1u)
        {
            locked |= names_equal(lock->bone, args->names[bone]) ? (1ULL << bone) : 0ULL;
        }
    }
    return locked;
}

unsigned int r2d_skeleton_weight_list_turned(const R2dSkeletonWeightListCfg *args)
{
    const char *const bone = args->names[args->bone];
    unsigned int at = 0u;
    while ((at < args->lock_count) &&
           !(lock_attached(args, &args->locks[at]) && names_equal(args->locks[at].bone, bone)))
    {
        at += 1u;
    }
    if (at < args->lock_count)
    {
        // the last lock takes the room of the one that goes
        args->locks[at] = args->locks[args->lock_count - 1u];
        return args->lock_count - 1u;
    }
    if (at == R2D_SKELETON_WEIGHTS_LOCKS)
    {
        return args->lock_count;
    }
    name_put(args->locks[at].slot, args->slot);
    name_put(args->locks[at].item, args->item);
    name_put(args->locks[at].bone, bone);
    return args->lock_count + 1u;
}

unsigned long long r2d_skeleton_weight_list_named(const R2dSkeletonWeightListCfg *args)
{
    unsigned long long named = 0ULL;
    for (unsigned int other = 0u; other < args->others; other += 1u)
    {
        const unsigned int bones = (((args->picks >> other) & 1ULL) != 0ULL) ? args->count : 0u;
        for (unsigned int bone = 0u; bone < bones; bone += 1u)
        {
            named |= names_equal(args->other_names[other], args->names[bone]) ? (1ULL << bone) : 0ULL;
        }
    }
    return named;
}

unsigned int r2d_skeleton_weight_list_copied(const R2dSkeletonWeightListCfg *args)
{
    const int every = args->every && (args->picks == 0ULL);
    unsigned int count = 0u;
    for (unsigned int bone = 0u; bone < args->count; bone += 1u)
    {
        if (every || (((args->picks >> bone) & 1ULL) != 0ULL))
        {
            name_put(args->other_names[count], args->names[bone]);
            count += 1u;
        }
    }
    return count;
}

R2dSkeletonWeightsRow r2d_skeleton_weight_list_row(const R2dSkeletonWeightListCfg *args)
{
    const unsigned int bone = args->bone;
    const Reddo2dWeightsRow held =
        EMBED_CALL(reddo2d_weights_tool.row, Reddo2dWeightsToolCfg, .weights_read = args->weights_read, .bone = bone,
                   .vertex_picks = args->vertex_picks);
    const char *const name = args->names[bone];
    const char *const dot =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES, .byte = '.');
    return (R2dSkeletonWeightsRow){.name = (dot != EMBED_NULL) ? (dot + 1) : name,
                                   .line = args->lines_read[bone],
                                   .bone = bone,
                                   // a bit is 1 or 0
                                   .picked = (unsigned int)((args->picks >> bone) & 1ULL),
                                   .locked = (unsigned int)((args->locked >> bone) & 1ULL),
                                   .weight = held.weight,
                                   .mixed = held.mixed,
                                   .has = held.has,
                                   .weighs = held.weighs};
}

void r2d_skeleton_weight_list_shared(const R2dSkeletonWeightListCfg *args)
{
    for (unsigned int bone = 0u; bone < args->count; bone += 1u)
    {
        const unsigned char place = args->places_read[bone];
        const int common = (place != 0u) && (((args->common >> (place - 1u)) & 1ULL) != 0ULL);
        args->places_out[bone] = common ? place : 0u;
    }
}

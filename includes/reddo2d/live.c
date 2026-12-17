// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// live.c: whether a skeleton plays live, and the tables of its live limbs. The count reads each attachment and each
// shape once, and each `slot` once. The tables lie in one cell, which the caller takes at the count
#include "live.h"

// the bytes of `count` records of `size` bytes, aligned to 8
static unsigned long long live_part_bytes(unsigned long long count, unsigned long long size)
{
    return ((count * size) + 7ULL) & ~7ULL;
}

// The capsules of `shape` into `capsules`. The answer is 1, or 0 for a shape that is no stroke. A line with no pen
// draws nothing, and has no capsule
static unsigned int live_shape_counted(const Reddo2dShape *shape, unsigned int *capsules)
{
    const int pen = shape->stroke > 0.0f;
    switch (shape->kind)
    {
    case REDDO2D_SHAPE_LINE:
        *capsules += pen ? 1u : 0u;
        return 1u;
    case REDDO2D_SHAPE_QUAD:
    case REDDO2D_SHAPE_CUBIC:
        *capsules += REDDO2D_LIVE_STEPS;
        return pen ? 1u : 0u;
    case REDDO2D_SHAPE_DOT:
        *capsules += 1u;
        return 1u;
    case REDDO2D_SHAPE_CIRCLE:
        *capsules += 1u;
        return pen ? 0u : 1u;
    default:
        return 0u;
    }
}

unsigned int reddo2d_live_counted(const Reddo2dLiveCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    unsigned int capsules = 0u;
    *args->capsules_out = 0u;
    for (unsigned int at = 0u; at < skeleton->count.slots; at += 1u)
    {
        const Reddo2dSlot *const slot = &skeleton->slots[at];
        if (((slot->given & (1u << REDDO2D_SLOT_DARK)) != 0u) || (slot->value[REDDO2D_SLOT_BLEND] != 0.0))
        {
            return 0u;
        }
    }
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
        const unsigned int type = attachment->type;
        const int kept = (type == REDDO2D_ATTACHMENT_BOUNDINGBOX) || (type == REDDO2D_ATTACHMENT_POINT);
        const int region = (type == REDDO2D_ATTACHMENT_REGION) && (attachment->shapes > 0u);
        if (!kept && !region)
        {
            return 0u;
        }
        for (unsigned int shape = 0u; region && (shape < attachment->shapes); shape += 1u)
        {
            if (live_shape_counted(&skeleton->shapes[attachment->first_shape + shape], &capsules) == 0u)
            {
                return 0u;
            }
        }
    }
    *args->capsules_out = capsules;
    return 1u;
}

unsigned long long reddo2d_live_bytes(const Reddo2dLiveCfg *args)
{
    const unsigned long long cells = (unsigned long long)args->frames * args->slots;
    return live_part_bytes(args->capsules, sizeof(Reddo2dLiveCapsule)) +
           live_part_bytes(cells, sizeof(Reddo2dLiveJoint)) + live_part_bytes(cells, 1ULL);
}

void reddo2d_live_laid(const Reddo2dLiveCfg *args)
{
    unsigned char *const cell = (unsigned char *)args->cell;
    const unsigned long long cells = (unsigned long long)args->frames * args->slots;
    const unsigned long long capsules = live_part_bytes(args->capsules, sizeof(Reddo2dLiveCapsule));
    const unsigned long long joints = live_part_bytes(cells, sizeof(Reddo2dLiveJoint));
    *args->live = (Reddo2dLive){.capsules = (Reddo2dLiveCapsule *)(void *)cell,
                                .capsules_count = args->capsules,
                                .joints = (Reddo2dLiveJoint *)(void *)(cell + capsules),
                                .order = cell + capsules + joints,
                                .slots = args->slots,
                                .frames = args->frames};
}

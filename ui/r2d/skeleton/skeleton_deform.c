// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_deform.c: the places of the numbers of each attachment in the table of deforms, and the pose that takes them
#include "skeleton_deform.h"

#include "skeleton_bits.h"

unsigned int r2d_skeleton_deform_keyer(const R2dSkeletonDeformCfg *args)
{
    const Reddo2dAttachment *const attachment = &args->skeleton->attachments[args->at];
    const int linked =
        (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH) && (attachment->value[REDDO2D_ATTACHMENT_TIMELINES] != 0.0);
    return linked ? attachment->parent : args->at;
}

// the attachment whose numbers the attachment `at` shows: the parent of a linked mesh, else itself
static const Reddo2dAttachment *deform_source(const Reddo2dSkeleton *skeleton, unsigned int at)
{
    const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
    return (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH) ? &skeleton->attachments[attachment->parent]
                                                               : attachment;
}

unsigned int r2d_skeleton_deform_numbers(const R2dSkeletonDeformCfg *args)
{
    return deform_source(args->skeleton, args->at)->numbers;
}

unsigned int r2d_skeleton_deform_first(const R2dSkeletonDeformCfg *args)
{
    unsigned int first = 0u;
    for (unsigned int before = 0u; before < args->at; before += 1u)
    {
        first += deform_source(args->skeleton, before)->numbers;
    }
    return first;
}

// 1 where the numbers `held` have the bones of each vertex of `source` in `skeleton`. An edit of the text from outside
// can change them before the changes go
static int deform_fits(const Reddo2dSkeleton *skeleton, const Reddo2dAttachment *source, const float *held)
{
    const float *const setup = &skeleton->numbers[source->first_number];
    int fits = 1;
    unsigned int number = 0u;
    for (unsigned int vertex = 0u; fits && (source->weighted != 0u) && (vertex < source->vertices); vertex += 1u)
    {
        fits = held[number] == setup[number];
        // the count of the bones of a vertex is a whole number that the read keeps from 1 to 7
        number += 1u + (3u * (unsigned int)setup[number]);
    }
    return fits;
}

void r2d_skeleton_deform_given(const R2dSkeletonDeformCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->pose->skeleton;
    for (unsigned int slot = 0u; slot < skeleton->count.slots; slot += 1u)
    {
        Reddo2dPoseSlot *const own = &args->pose->slots[slot];
        const unsigned int target = (own->attachment < skeleton->count.attachments)
                                        ? EMBED_CALL(r2d_skeleton_deform_keyer, R2dSkeletonDeformCfg,
                                                     .skeleton = skeleton, .at = own->attachment)
                                        : REDDO2D_NONE;
        own->numbers = args->alone ? EMBED_NULL : own->numbers;
        if (!EMBED_CALL(r2d_skeleton_bits.held, R2dSkeletonBitsCfg, .bits_read = args->bits_read,
                        .words = R2D_SKELETON_DEFORM_WORDS, .at = target))
        {
            continue;
        }
        const Reddo2dAttachment *const source = deform_source(skeleton, target);
        const unsigned int first =
            EMBED_CALL(r2d_skeleton_deform_first, R2dSkeletonDeformCfg, .skeleton = skeleton, .at = target);
        const int fits =
            ((first + source->numbers) <= args->room) && deform_fits(skeleton, source, args->numbers + first);
        own->numbers = fits ? (args->numbers + first) : own->numbers;
    }
}

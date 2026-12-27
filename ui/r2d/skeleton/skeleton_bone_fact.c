// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_bone_fact.c: what the text says of each bone
#include "skeleton_bone_fact.h"

#include "cellularum_laboro/cellularum_laboro.h"

void r2d_skeleton_bone_fact_read(const R2dSkeletonBoneFactCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        const double *const value = skeleton->bones[at].value;
        args->facts_out[at] = (R2dSkeletonBoneFact){// a code of REDDO2D_INHERIT_* is a small whole number
                                                    .inherit = (unsigned int)value[REDDO2D_BONE_INHERIT],
                                                    .named = value[REDDO2D_BONE_NAME] != 0.0,
                                                    .selects = value[REDDO2D_BONE_SELECT] != 0.0,
                                                    .rooted = skeleton->bones[at].parent == REDDO2D_NONE,
                                                    // a length of a few thousand pixels fits a float
                                                    .length = (float)value[REDDO2D_BONE_LENGTH]};
    }
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        // a color of eight digits fits an unsigned int
        args->looks_out[at].color = (unsigned int)skeleton->bones[at].value[REDDO2D_BONE_COLOR];
        args->looks_out[at].constrained = 0u;
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->looks_out[at].icon, .src = skeleton->bones[at].icon,
                   .cap = REDDO2D_CHAIN_BYTES);
    }
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        const Reddo2dConstraint *const constraint = &skeleton->constraints[at];
        const int chained = constraint->kind == REDDO2D_CONSTRAINT_IK;
        // a slider reads its bone, and does not move it
        const unsigned int links = (constraint->kind == REDDO2D_CONSTRAINT_SLIDER) ? 0u : constraint->links;
        for (unsigned int link = 0u; link < links; link += 1u)
        {
            const unsigned int bone = REDDO2D_SKELETON_INDEX(skeleton->links[constraint->first_link + link]);
            if (bone < skeleton->count.bones)
            {
                args->facts_out[bone].bound |= chained;
                args->looks_out[bone].constrained = 1u;
            }
        }
    }
}

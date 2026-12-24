// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_separate.c: which bones and slots hold the parts of their keys apart
#include "skeleton_separate.h"

#include "../../../includes/reddo/reddo2d/dopesheet.h"
#include "skeleton_key_put.h"

#include "cellularum_laboro/cellularum_laboro.h"

void r2d_skeleton_separate_followed(const R2dSkeletonSeparateCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dAnimation *const held = &skeleton->animations[args->animation];
    const int same = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->before_read->animation, .other = held->name,
                                .cap = REDDO2D_CHAIN_BYTES);
    *args->after_out = same ? *args->before_read : (R2dSkeletonSeparate){{0u}, {0u}, {'\0'}};
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->after_out->animation, .src = held->name,
               .cap = REDDO2D_CHAIN_BYTES);
    unsigned int apart[REDDO2D_BONES] = {0u};
    unsigned int joined[REDDO2D_BONES] = {0u};
    // for each `slot`, 1 for a key of the color with its alpha, and 2 for a key of one of them
    unsigned int colors[REDDO2D_SLOTS] = {0u};
    for (unsigned int at = 0u; at < held->keys; at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[held->first_key + at];
        const unsigned int tool = EMBED_CALL(reddo2d_dopesheet.tool, Reddo2dDopesheetCfg, .timeline = key->timeline);
        const unsigned int bone = REDDO2D_SKELETON_INDEX(key->target);
        if ((REDDO2D_SKELETON_KIND(key->target) == REDDO2D_SKELETON_BONE) && (tool != REDDO2D_NONE) &&
            (bone < REDDO2D_BONES))
        {
            unsigned int *const bits = (R2D_SKELETON_KEY_AXIS(key->timeline) != 0u) ? apart : joined;
            bits[bone] |= 1u << tool;
        }
        const int color = (key->timeline >= REDDO2D_TIMELINE_RGBA) && (key->timeline <= REDDO2D_TIMELINE_RGB2);
        const int whole = (key->timeline == REDDO2D_TIMELINE_RGBA) || (key->timeline == REDDO2D_TIMELINE_RGBA2);
        if (color && (bone < REDDO2D_SLOTS))
        {
            // the target of a color key is a `slot`, and its place is that of the `slot`
            colors[bone] |= whole ? 1u : 2u;
        }
    }
    for (unsigned int bone = 0u; bone < REDDO2D_BONES; bone += 1u)
    {
        args->after_out->tools[bone] = (args->after_out->tools[bone] & ~joined[bone]) | apart[bone];
    }
    for (unsigned int slot = 0u; slot < REDDO2D_SLOTS; slot += 1u)
    {
        args->after_out->faded[slot] = (colors[slot] != 0u) ? (colors[slot] >> 1u) : args->after_out->faded[slot];
    }
}

void r2d_skeleton_separate_turned(const R2dSkeletonSeparateCfg *args)
{
    *args->after_out = *args->before_read;
    for (unsigned int bone = 0u; bone < REDDO2D_BONES; bone += 1u)
    {
        const int picked = ((args->picks_read[bone / 64u] >> (bone % 64u)) & 1ULL) != 0ULL;
        const unsigned int own = picked ? (1u << args->tool) : 0u;
        const unsigned int kept = args->before_read->tools[bone] & ~own;
        args->after_out->tools[bone] = kept | ((args->separate != 0u) ? own : 0u);
    }
}

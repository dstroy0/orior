// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_preview_name.c: the names of the animations that the tracks of the Preview play
#include "skeleton_preview_name.h"

#include "cellularum_laboro/cellularum_laboro.h"

void r2d_skeleton_preview_name_kept(const R2dSkeletonPreviewNameCfg *args)
{
    for (unsigned int track = 0u; track < REDDO2D_TRACKS; track += 1u)
    {
        const Reddo2dStateTrack *const held = &args->state_read->tracks[track];
        for (unsigned int entry = 0u; entry < held->count; entry += 1u)
        {
            const unsigned int animation = held->entries[entry].play.animation;
            const char *const name = ((args->skeleton_read != EMBED_NULL) && (animation != REDDO2D_NONE))
                                         ? args->skeleton_read->animations[animation].name
                                         : "";
            EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->names[track][entry], .src = name,
                       .cap = REDDO2D_CHAIN_BYTES);
        }
    }
}

void r2d_skeleton_preview_name_found(const R2dSkeletonPreviewNameCfg *args)
{
    for (unsigned int track = 0u; track < REDDO2D_TRACKS; track += 1u)
    {
        Reddo2dStateTrack *const held = &args->state->tracks[track];
        for (unsigned int entry = 0u; entry < held->count; entry += 1u)
        {
            const char *const name = args->names_read[track][entry];
            const unsigned int place =
                (name[0] != '\0')
                    ? EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = args->skeleton_read,
                                 .name = name, .scopes = REDDO2D_SCOPE_BIT(REDDO2D_SCOPE_ANIMATION))
                    : REDDO2D_NONE;
            const int animation =
                (place != REDDO2D_NONE) && (REDDO2D_SKELETON_KIND(place) == REDDO2D_SKELETON_ANIMATION);
            held->entries[entry].play.animation = animation ? REDDO2D_SKELETON_INDEX(place) : REDDO2D_NONE;
        }
    }
}

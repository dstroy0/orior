// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_skin_copy.c: Duplicate of Spine for a skin
#include "skeleton_skin_copy.h"

#include "../../../includes/platform/platform.h"

// the place of the skin with the name `name` in `skeleton`, REDDO2D_NONE where no skin has it
static unsigned int skin_named(const Reddo2dSkeleton *skeleton, const char *name)
{
    const unsigned int found = (name[0] != '\0')
                                   ? EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                                .name = name, .scopes = REDDO2D_SCOPE_BIT(REDDO2D_SCOPE_SKIN))
                                   : REDDO2D_NONE;
    return ((found != REDDO2D_NONE) && (REDDO2D_SKELETON_KIND(found) == REDDO2D_SKELETON_SKIN))
               ? REDDO2D_SKELETON_INDEX(found)
               : REDDO2D_NONE;
}

void r2d_skeleton_skin_copy_offered(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonSkinCopy *const copy = (R2dSkeletonSkinCopy *)context;
    const unsigned int skin = skin_named(skeleton, copy->skin);
    unsigned int offers = 0u;
    for (unsigned int at = 0u; (skin != REDDO2D_NONE) && (at < skeleton->count.attachments); at += 1u)
    {
        const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
        const int mesh = attachment->type == REDDO2D_ATTACHMENT_MESH;
        const int imaged = mesh || (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH) ||
                           ((attachment->type == REDDO2D_ATTACHMENT_REGION) && (attachment->shapes == 0u));
        const int held = attachment->skin == skin;
        offers |= (held && mesh) ? (REDDO2D_DUPLICATE_LINKED | REDDO2D_DUPLICATE_INHERIT) : 0u;
        offers |= (held && imaged) ? REDDO2D_DUPLICATE_RENAME : 0u;
    }
    for (unsigned int at = 0u; (skin != REDDO2D_NONE) && (at < skeleton->count.keys); at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[at];
        offers |= (REDDO2D_TIMELINE_ATTACHED(key->timeline) && (key->skin == skin)) ? REDDO2D_DUPLICATE_KEYS : 0u;
    }
    copy->options = offers;
}

void r2d_skeleton_skin_copy_made(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonSkinCopy *const copy = (R2dSkeletonSkinCopy *)context;
    const unsigned int skin = skin_named(skeleton, copy->skin);
    if (skin == REDDO2D_NONE)
    {
        return;
    }
    const Reddo2dEditCfg values = {
        .skeleton_read = skeleton, .skin = skin, .options = copy->options, .name_out = copy->name};
    (void)EMBED_CALL(r2d_skeleton_run.edited, R2dSkeletonRunCfg, .run = &copy->run, .way = REDDO2D_PIECES_COME,
                     .edit = reddo2d_edit.skin_duplicated, .values_read = &values);
}

// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_skin_copy.c: Duplicate of Spine for a skin, and the copies of a drop on another skin
#include "skeleton_skin_copy.h"

#include "../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"

unsigned int r2d_skeleton_skin_copy_place(const Reddo2dSkeleton *skeleton, const char *name)
{
    const unsigned int found = (name[0] != '\0')
                                   ? EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                                .name = name, .scopes = REDDO2D_SCOPE_BIT(REDDO2D_SCOPE_SKIN))
                                   : REDDO2D_NONE;
    return ((found != REDDO2D_NONE) && (REDDO2D_SKELETON_KIND(found) == REDDO2D_SKELETON_SKIN))
               ? REDDO2D_SKELETON_INDEX(found)
               : REDDO2D_NONE;
}

int r2d_skeleton_skin_copy_takes(const Reddo2dSkeleton *skeleton, const R2dSkeletonSkinCopy *copy, unsigned int at)
{
    const Reddo2dAttachment *const one = &skeleton->attachments[at];
    return (copy->into == EMBED_NULL) || (copy->slot == REDDO2D_NONE) ||
           ((one->slot == copy->slot) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one->name,
                                                    .other = copy->attachment, .cap = REDDO2D_CHAIN_BYTES));
}

void r2d_skeleton_skin_copy_offered(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonSkinCopy *const copy = (R2dSkeletonSkinCopy *)context;
    const unsigned int skin = r2d_skeleton_skin_copy_place(skeleton, copy->skin);
    unsigned int offers = 0u;
    for (unsigned int at = 0u; (skin != REDDO2D_NONE) && (at < skeleton->count.attachments); at += 1u)
    {
        const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
        const int mesh = attachment->type == REDDO2D_ATTACHMENT_MESH;
        const int imaged = mesh || (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH) ||
                           ((attachment->type == REDDO2D_ATTACHMENT_REGION) && (attachment->shapes == 0u));
        const int held = (attachment->skin == skin) && r2d_skeleton_skin_copy_takes(skeleton, copy, at);
        offers |= (held && mesh) ? (REDDO2D_DUPLICATE_LINKED | REDDO2D_DUPLICATE_INHERIT) : 0u;
        offers |= (held && imaged) ? REDDO2D_DUPLICATE_RENAME : 0u;
    }
    for (unsigned int at = 0u; (skin != REDDO2D_NONE) && (at < skeleton->count.keys); at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[at];
        const int attached = REDDO2D_TIMELINE_ATTACHED(key->timeline) && (key->skin == skin);
        const unsigned int one =
            attached ? EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                  .name = key->name, .skin = skin, .slot = REDDO2D_SKELETON_INDEX(key->target))
                     : REDDO2D_NONE;
        const int held = (one != REDDO2D_NONE) && r2d_skeleton_skin_copy_takes(skeleton, copy, one);
        offers |= held ? REDDO2D_DUPLICATE_KEYS : 0u;
    }
    copy->options = offers;
}

void r2d_skeleton_skin_copy_made(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonSkinCopy *const copy = (R2dSkeletonSkinCopy *)context;
    const unsigned int skin = r2d_skeleton_skin_copy_place(skeleton, copy->skin);
    if (skin == REDDO2D_NONE)
    {
        return;
    }
    Reddo2dEditCfg values = {.skeleton_read = skeleton,
                             .skin = skin,
                             .attachment = REDDO2D_NONE,
                             .options = copy->options,
                             .name_out = copy->name};
    const int drops = copy->into != EMBED_NULL;
    if (drops)
    {
        values.skin_to = r2d_skeleton_skin_copy_place(skeleton, copy->into);
        for (unsigned int at = 0u; (copy->slot != REDDO2D_NONE) && (at < skeleton->count.attachments); at += 1u)
        {
            const int own =
                (skeleton->attachments[at].skin == skin) && r2d_skeleton_skin_copy_takes(skeleton, copy, at);
            values.attachment = own ? at : values.attachment;
        }
    }
    (void)EMBED_CALL(r2d_skeleton_run.edited, R2dSkeletonRunCfg, .run = &copy->run, .way = REDDO2D_PIECES_COME,
                     .edit = drops ? reddo2d_edit_skin.merged : reddo2d_edit.skin_duplicated, .values_read = &values);
}

// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_skin_copy.c: Duplicate of Spine for a skin
#include "skeleton_skin_copy.h"

#include "../../../includes/platform/platform.h"

// the bytes that a copied statement adds at most, past its own bytes: three names, a number and the words between them
#define SKIN_COPY_ADDS ((3u * REDDO2D_CHAIN_BYTES) + 64u)

// the place of the skin with the name `name` in `skeleton`, REDDO2D_NONE where no skin has it
static unsigned int skin_named(const Reddo2dSkeleton *skeleton, const char *name)
{
    const unsigned int found = (name[0] != '\0') ? EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg,
                                                              .skeleton_read = skeleton, .name = name)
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

// A copied statement is a statement of the text with new names. Thus the text twice, with the names of each copy,
// bounds the run
void r2d_skeleton_skin_copy_made(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonSkinCopy *const copy = (R2dSkeletonSkinCopy *)context;
    const unsigned int skin = skin_named(skeleton, copy->skin);
    if (skin == REDDO2D_NONE)
    {
        return;
    }
    const size_t keys = ((copy->options & REDDO2D_DUPLICATE_KEYS) != 0u) ? skeleton->count.keys : 0u;
    // a text is under REDDO2D_FILE_BYTES, and so the bytes are far inside a size
    const size_t room =
        (2u * (size_t)copy->run.length) + (((size_t)skeleton->count.attachments + keys + 2u) * SKIN_COPY_ADDS);
    copy->run.cell = g_platform_guard->temporary_buf_alloc(room, copy->run.owner);
    if (copy->run.cell == NULL)
    {
        return;
    }
    VerbaLinea out = mmgr_line_over(copy->run.cell, room);
    unsigned int places[2] = {0u, 0u};
    unsigned int line = 0u;
    const int made = EMBED_CALL(reddo2d_edit.skin_duplicated, Reddo2dEditCfg, .skeleton_read = skeleton,
                                // a text under REDDO2D_FILE_BYTES fits an unsigned int
                                .text = copy->run.text, .length = (unsigned int)copy->run.length, .skin = skin,
                                .options = copy->options, .out = &out, .places_out = places, .lines_out = &line,
                                .name_out = copy->name, .owner = copy->run.owner);
    EMBED_CALL(r2d_skeleton_run.made, R2dSkeletonRunCfg, .run = &copy->run, .places_read = places, .bytes = out.at,
               .line = made ? line : 0u);
}

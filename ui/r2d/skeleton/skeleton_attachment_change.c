// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_attachment_change.c: Set Parent and Mesh of an attachment, each one as a run of the text
#include "skeleton_attachment_change.h"

#include "../../../includes/platform/platform.h"
#include "../../../includes/reddo/reddo2d/edit_mesh.h"
#include "../../../includes/reddo/reddo2d/skeleton_line.h"

// the bytes that a statement adds at most, past its own bytes: three names, a number and the words between them
#define ATTACHMENT_PARENT_ADDS ((3u * REDDO2D_CHAIN_BYTES) + 64u)
// the bytes that a mesh of four corners or the transform of a region adds at most, past the bytes of the text
#define ATTACHMENT_MESH_ADDS 1024u

// the place of the attachment at the line of `args`, REDDO2D_NONE for none
static unsigned int attachment_found(const R2dSkeletonAttachmentChangeCfg *args)
{
    return EMBED_CALL(reddo2d_skeleton_line.found, Reddo2dSkeletonLineCfg, .skeleton_read = args->skeleton_read,
                      .kind = REDDO2D_LINE_ATTACHMENT, .line = args->line);
}

void r2d_skeleton_attachment_change_parented(const R2dSkeletonAttachmentChangeCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    R2dSkeletonRun *const run = args->run;
    const int renewed = args->target == REDDO2D_NONE;
    const unsigned int source = attachment_found(args);
    const unsigned int place = renewed ? source : args->target;
    if ((args->skin == REDDO2D_NONE) || (source == REDDO2D_NONE) || (place >= skeleton->count.attachments))
    {
        return;
    }
    const Reddo2dAttachment *const target = &skeleton->attachments[place];
    // The moved text is text of the file, and each changed statement adds names. Thus the text twice, with names for
    // each statement, bounds the change
    const size_t statements = (size_t)skeleton->count.attachments + skeleton->count.keys + 2u;
    // a text is under REDDO2D_FILE_BYTES, and so the bytes are far inside a size
    const size_t room = (2u * (size_t)run->length) + (statements * ATTACHMENT_PARENT_ADDS);
    run->cell = g_platform_guard->temporary_buf_alloc(room, run->owner);
    if (run->cell == NULL)
    {
        return;
    }
    VerbaLinea out = mmgr_line_over(run->cell, room);
    unsigned int places[2] = {0u, 0u};
    unsigned int line = 0u;
    int (*const move)(const Reddo2dEditCfg *) =
        renewed ? reddo2d_edit.placeholder_parented : reddo2d_edit.attachment_parented;
    const int made =
        EMBED_CALL(move, Reddo2dEditCfg, .skeleton_read = skeleton, .text = run->text,
                   // a text under REDDO2D_FILE_BYTES fits an unsigned int
                   .length = (unsigned int)run->length, .attachment = source, .skin = args->skin, .slot = target->slot,
                   .value_word = target->name, .options = args->copies ? REDDO2D_PARENT_TRANSFORM : 0u, .out = &out,
                   .places_out = places, .lines_out = &line, .owner = run->owner);
    EMBED_CALL(r2d_skeleton_run.made, R2dSkeletonRunCfg, .run = run, .places_read = places, .bytes = out.at,
               .line = made ? line : 0u);
}

void r2d_skeleton_attachment_change_meshed(const R2dSkeletonAttachmentChangeCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    R2dSkeletonRun *const run = args->run;
    const unsigned int at = attachment_found(args);
    // a text is under REDDO2D_FILE_BYTES, and so the bytes are far inside a size
    const size_t room = (size_t)run->length + ATTACHMENT_MESH_ADDS;
    run->cell = (at != REDDO2D_NONE) ? g_platform_guard->temporary_buf_alloc(room, run->owner) : NULL;
    if (run->cell == NULL)
    {
        return;
    }
    VerbaLinea out = mmgr_line_over(run->cell, room);
    unsigned int places[2] = {0u, 0u};
    unsigned int line = 0u;
    int (*const change)(const Reddo2dEditCfg *) = (skeleton->attachments[at].type == REDDO2D_ATTACHMENT_REGION)
                                                      ? reddo2d_edit_mesh.made
                                                      : reddo2d_edit_mesh.unmade;
    const int made = EMBED_CALL(
        change, Reddo2dEditCfg, .skeleton_read = skeleton, .pose_read = args->pose_read, .text = run->text,
        // a text under REDDO2D_FILE_BYTES fits an unsigned int
        .length = (unsigned int)run->length, .attachment = at, .image_width = args->size_read[0],
        .image_height = args->size_read[1], .out = &out, .places_out = places, .lines_out = &line, .owner = run->owner);
    EMBED_CALL(r2d_skeleton_run.made, R2dSkeletonRunCfg, .run = run, .places_read = places, .bytes = out.at,
               .line = made ? line : 0u);
}

// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_attachment_change.c: Set Parent and Mesh of an attachment, each one as a run of the text
#include "skeleton_attachment_change.h"

#include "../../../includes/platform/platform.h"
#include "../../../includes/reddo/reddo2d/edit_mesh.h"
#include "../../../includes/reddo/reddo2d/skeleton_line.h"
#include "skeleton_change.h"

#include "cellularum_laboro/cellularum_laboro.h"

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

// a new place of an attachment: the attachment, its skin, its `slot` and its name there, and REDDO2D_PARENT_*
typedef struct
{
    unsigned int attachment;
    unsigned int skin;
    unsigned int slot;
    const char *name;
    unsigned int options;
} AttachmentPlace;

// The run of the move of an attachment to `place`, made by the call `move` of the engine
static void attachment_moved(const R2dSkeletonAttachmentChangeCfg *args, const AttachmentPlace *place,
                             int (*move)(const Reddo2dEditCfg *args))
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    R2dSkeletonRun *const run = args->run;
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
    const int made =
        EMBED_CALL(move, Reddo2dEditCfg, .skeleton_read = skeleton, .text = run->text,
                   // a text under REDDO2D_FILE_BYTES fits an unsigned int
                   .length = (unsigned int)run->length, .attachment = place->attachment, .skin = place->skin,
                   .slot = place->slot, .value_word = place->name, .options = place->options, .out = &out,
                   .places_out = places, .lines_out = &line, .owner = run->owner);
    EMBED_CALL(r2d_skeleton_run.made, R2dSkeletonRunCfg, .run = run, .places_read = places, .bytes = out.at,
               .line = made ? line : 0u);
}

void r2d_skeleton_attachment_change_parented(const R2dSkeletonAttachmentChangeCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const int renewed = args->target == REDDO2D_NONE;
    const unsigned int source = attachment_found(args);
    const unsigned int place = renewed ? source : args->target;
    if ((args->skin == REDDO2D_NONE) || (source == REDDO2D_NONE) || (place >= skeleton->count.attachments))
    {
        return;
    }
    const Reddo2dAttachment *const target = &skeleton->attachments[place];
    const AttachmentPlace to = {.attachment = source,
                                .skin = args->skin,
                                .slot = target->slot,
                                .name = target->name,
                                .options = args->copies ? REDDO2D_PARENT_TRANSFORM : 0u};
    attachment_moved(args, &to, renewed ? reddo2d_edit.placeholder_parented : reddo2d_edit.attachment_parented);
}

void r2d_skeleton_attachment_change_slotted(const R2dSkeletonAttachmentChangeCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const unsigned int source = attachment_found(args);
    if ((source == REDDO2D_NONE) || (args->slot >= skeleton->count.slots) ||
        (skeleton->attachments[source].slot == args->slot))
    {
        return;
    }
    const Reddo2dAttachment *const own = &skeleton->attachments[source];
    char name[REDDO2D_CHAIN_BYTES];
    int vacant = 0;
    int fits = 1;
    // each attachment takes at most one of the names, and thus one past their count is free
    for (unsigned int number = 1u; fits && !vacant && (number <= (skeleton->count.attachments + 1u)); number += 1u)
    {
        VerbaLinea line = mmgr_line_over(name, sizeof(name));
        mmgr_line_put(&line, own->name);
        if (number > 1u)
        {
            mmgr_line_decimal(&line, number, 1u);
        }
        fits = mmgr_line_finish(&line) != 0u;
        vacant = fits && (EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                     .name = name, .skin = own->skin, .slot = args->slot) == REDDO2D_NONE);
    }
    const AttachmentPlace to = {.attachment = source, .skin = own->skin, .slot = args->slot, .name = name};
    if (vacant)
    {
        attachment_moved(args, &to, reddo2d_edit.attachment_parented);
    }
}

void r2d_skeleton_attachment_change_slot_made(const R2dSkeletonAttachmentChangeCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    R2dSkeletonRun *const run = args->run;
    const unsigned int source = attachment_found(args);
    const size_t room = ATTACHMENT_PARENT_ADDS;
    run->cell = (source != REDDO2D_NONE) ? g_platform_guard->temporary_buf_alloc(room, run->owner) : NULL;
    if (run->cell == NULL)
    {
        return;
    }
    const char *const name = skeleton->attachments[source].name;
    const char *const slash =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES, .byte = '/');
    VerbaLinea out = mmgr_line_over(run->cell, room);
    unsigned int places[2] = {0u, 0u};
    unsigned int line = 0u;
    const int made = EMBED_CALL(
        reddo2d_edit_bone.slot_made, Reddo2dEditCfg, .skeleton_read = skeleton, .text = run->text,
        // a text under REDDO2D_FILE_BYTES fits an unsigned int
        .length = (unsigned int)run->length, .bone = args->bone, .value_word = (slash != NULL) ? (slash + 1) : name,
        .out = &out, .places_out = places, .lines_out = &line);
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

// 1 where the names `one` and `other` are the same
static int attachment_names_equal(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .other = other, .cap = REDDO2D_CHAIN_BYTES) !=
           EMBED_FALSE;
}

// the place of the attachment of `read` in `skeleton`, REDDO2D_NONE for none
static unsigned int attachment_moved_found(const Reddo2dSkeleton *skeleton, const R2dSkeletonAttachmentMove *read)
{
    return EMBED_CALL(reddo2d_skeleton_line.found, Reddo2dSkeletonLineCfg, .skeleton_read = skeleton,
                      .kind = REDDO2D_LINE_ATTACHMENT, .line = read->line);
}

// the run of the new `slot` in `skeleton`
void r2d_skeleton_attachment_change_goes_slotted(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonAttachmentMove *const read = (R2dSkeletonAttachmentMove *)context;
    // the new `slot` is the last one of the table
    read->slot = skeleton->count.slots;
    EMBED_CALL(r2d_skeleton_attachment_change.slot_made, R2dSkeletonAttachmentChangeCfg, .skeleton_read = skeleton,
               .run = &read->run, .line = read->line, .bone = read->bone);
}

// the run of the move to the `slot` in `skeleton`
void r2d_skeleton_attachment_change_goes_moved(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonAttachmentMove *const read = (R2dSkeletonAttachmentMove *)context;
    const unsigned int at = attachment_moved_found(skeleton, read);
    if (at == REDDO2D_NONE)
    {
        return;
    }
    read->from = skeleton->attachments[at].slot;
    read->rode = skeleton->slots[read->from].bone;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = read->name, .src = skeleton->attachments[at].name,
               .cap = REDDO2D_CHAIN_BYTES);
    EMBED_CALL(r2d_skeleton_attachment_change.slotted, R2dSkeletonAttachmentChangeCfg, .skeleton_read = skeleton,
               .run = &read->run, .line = read->line, .slot = read->slot);
}

// the run of the `slot` that shows the attachment in `skeleton`, where it shows nothing
void r2d_skeleton_attachment_change_goes_shown(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonAttachmentMove *const read = (R2dSkeletonAttachmentMove *)context;
    const unsigned int at = attachment_moved_found(skeleton, read);
    if ((at == REDDO2D_NONE) || (skeleton->slots[read->slot].attachment[0] != '\0'))
    {
        return;
    }
    R2dSkeletonChangeWord word = {.run = read->run, .slot = read->slot, .attachment = at};
    r2d_skeleton_change.word(skeleton, &word);
    read->run = word.run;
}

// the run of the old `slot` with no attachment in `skeleton`, where it shows the old name and no skin has it there
void r2d_skeleton_attachment_change_goes_hidden(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonAttachmentMove *const read = (R2dSkeletonAttachmentMove *)context;
    int shown = attachment_names_equal(skeleton->slots[read->from].attachment, read->name);
    for (unsigned int at = 0u; shown && (at < skeleton->count.attachments); at += 1u)
    {
        const Reddo2dAttachment *const other = &skeleton->attachments[at];
        shown = (other->slot != read->from) || !attachment_names_equal(other->name, read->name);
    }
    if (!shown)
    {
        return;
    }
    R2dSkeletonChangeWord word = {.run = read->run, .slot = read->from, .attachment = REDDO2D_NONE};
    r2d_skeleton_change.word(skeleton, &word);
    read->run = word.run;
}

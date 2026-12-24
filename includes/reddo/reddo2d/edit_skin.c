// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_skin.c: New Skin and New Skin Placeholder of Spine. The new skin takes the name `skin`, or `skin` and the first
// number from 2 that no other thing has. Its block has no keys and no attachments.
//
// The block goes after the last skin, before the next statement of the file. A skeleton with no skin takes the block
// before its first constraint, event or animation. Where no such statement follows, the block goes at the end.
//
// A new skin placeholder is a `placeholder` statement after the statement of its `slot`. It takes the name
// `placeholder`, or `placeholder` and the first number from 2 that no attachment of the `slot` has. With an attachment,
// the attachment moves onto the new placeholder in place of the statement (edit_parent.c)
#include "edit_internal.h"
#include "skeleton_internal.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#include <stddef.h>

// the stems of the names of a new skin and a new skin placeholder
#define SKIN_STEM "skin"
#define PLACEHOLDER_STEM "placeholder"

// The first line of a statement in `records` past the line `after` and before the line `before`, else `before`. Each
// record is `size` bytes, and its line is at `line_at` bytes from its start
static unsigned int skin_line_next(const void *records, unsigned int count, size_t size, size_t line_at,
                                   unsigned int after, unsigned int before)
{
    const unsigned char *const bytes = (const unsigned char *)records;
    unsigned int next = before;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        unsigned int line = 0u;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &line, .src = bytes + ((size_t)at * size) + line_at,
                   .bytes = sizeof(line));
        next = ((line > after) && (line < next)) ? line : next;
    }
    return next;
}

unsigned int edit_skin_line(const Reddo2dSkeleton *skeleton)
{
    const Reddo2dSkeletonCounts *const count = &skeleton->count;
    const unsigned int skins = count->skins;
    const unsigned int after = (skins > 0u) ? skeleton->skins[skins - 1u].line : 0u;
    unsigned int next = 0xffffffffu;
    if (skins > 0u)
    {
        next = skin_line_next(skeleton->bones, count->bones, sizeof(Reddo2dBone), offsetof(Reddo2dBone, line), after,
                              next);
        next = skin_line_next(skeleton->slots, count->slots, sizeof(Reddo2dSlot), offsetof(Reddo2dSlot, line), after,
                              next);
        next = skin_line_next(skeleton->skins, skins, sizeof(Reddo2dSkin), offsetof(Reddo2dSkin, line), after, next);
    }
    next = skin_line_next(skeleton->constraints, count->constraints, sizeof(Reddo2dConstraint),
                          offsetof(Reddo2dConstraint, line), after, next);
    next = skin_line_next(skeleton->events, count->events, sizeof(Reddo2dEvent), offsetof(Reddo2dEvent, line), after,
                          next);
    next = skin_line_next(skeleton->animations, count->animations, sizeof(Reddo2dAnimation),
                          offsetof(Reddo2dAnimation, line), after, next);
    return (next != 0xffffffffu) ? next : 0u;
}

// The name `stem` into `name`, with the number `number` after it from 2 on. 1, or 0 where the name is too long
static int edit_name_numbered(char *name, const char *stem, unsigned int number)
{
    VerbaLinea line = mmgr_line_over(name, REDDO2D_CHAIN_BYTES);
    (void)mmgr_line_put(&line, stem);
    if (number > 1u)
    {
        mmgr_line_decimal(&line, number, 1u);
    }
    return mmgr_line_ok(&line) ? 1 : 0;
}

int edit_name_free(const Reddo2dSkeleton *skeleton, const char *stem, unsigned int first, char *name)
{
    const Reddo2dSkeletonCounts *const count = &skeleton->count;
    // Each name of the file takes at most one of the names that the walk tries. Thus one past their count is free
    const unsigned int names =
        count->bones + count->slots + count->skins + count->constraints + count->events + count->animations + 1u;
    int vacant = 0;
    int fits = 1;
    for (unsigned int number = first; !vacant && fits && (number < (first + names)); number += 1u)
    {
        fits = edit_name_numbered(name, stem, number);
        vacant = fits && (EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                     .name = name) == REDDO2D_NONE);
    }
    return vacant;
}

int reddo2d_edit_skin_made(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    char name[REDDO2D_CHAIN_BYTES];
    if (!edit_name_free(skeleton, SKIN_STEM, 1u, name))
    {
        return 0;
    }
    const size_t length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = sizeof(name)});
    const size_t put = mmgr_line_put(args->out, "skin ") + mmgr_line_put_n(args->out, name, length) +
                       mmgr_line_put(args->out, "\nend\n");
    *args->lines_out = edit_skin_line(skeleton);
    // the block is the word, the name, a line break, `end` and a line break
    return put == (length + 10u);
}

// 1 where no skin and no `placeholder` statement gives the `slot` `slot` an attachment named `name`, else 0
static int placeholder_vacant(const Reddo2dSkeleton *skeleton, unsigned int slot, const char *name)
{
    int vacant = EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                            .skin = REDDO2D_NONE, .slot = slot, .name = name) == REDDO2D_NONE;
    for (unsigned int skin = 0u; vacant && (skin < skeleton->count.skins); skin += 1u)
    {
        vacant = EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .skin = skin,
                            .slot = slot, .name = name) == REDDO2D_NONE;
    }
    return vacant;
}

int edit_attachment_free(const Reddo2dSkeleton *skeleton, unsigned int slot, const char *stem, char *name)
{
    // Each attachment takes at most one of the names that the walk tries. Thus one past their count is free
    const unsigned int names = skeleton->count.attachments + 1u;
    int vacant = 0;
    for (unsigned int number = 1u; !vacant && (number <= names); number += 1u)
    {
        // the stem and a number of the table of attachments are far inside REDDO2D_CHAIN_BYTES
        (void)edit_name_numbered(name, stem, number);
        vacant = placeholder_vacant(skeleton, slot, name);
    }
    return vacant;
}

unsigned int edit_attachment_end(const Reddo2dEditCfg *args, unsigned int at, unsigned int *lines)
{
    const StatementLine first = statement_line(args->text, args->length, at);
    unsigned int end = edit_text_next(args, &first);
    unsigned int next = end;
    unsigned int passed = 1u;
    int body = 0;
    int open = 1;
    *lines = 1u;
    while (open && (next < args->length))
    {
        const StatementLine line = statement_line(args->text, args->length, next);
        const int said = (line.length != 0u) && (line.text[0] != ';');
        const int ends = said && statement_begins(line, "end");
        next = edit_text_next(args, &line);
        passed += 1u;
        // an `end` or an attachment before each other statement is past an attachment with no body
        open = !ends && (body || !(said && statement_begins(line, "attachment")));
        end = (ends && body) ? next : end;
        *lines = (ends && body) ? passed : *lines;
        body = body || said;
    }
    return end;
}

int edit_key_deforms(const Reddo2dKey *key, const Reddo2dAttachment *attachment)
{
    return (key->timeline == REDDO2D_TIMELINE_DEFORM) && edit_key_attached(key, attachment);
}

int edit_key_attached(const Reddo2dKey *key, const Reddo2dAttachment *attachment)
{
    return REDDO2D_TIMELINE_ATTACHED(key->timeline) && (key->skin == attachment->skin) &&
           (REDDO2D_SKELETON_INDEX(key->target) == attachment->slot) &&
           (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = key->name, .other = attachment->name,
                       .cap = REDDO2D_CHAIN_BYTES) != EMBED_FALSE);
}

void edit_key_words_put(VerbaLinea *out, const Reddo2dKey *key)
{
    if (key->timeline == REDDO2D_TIMELINE_SEQUENCE)
    {
        // the read holds the mode as a place in the table of its words, and the index as a whole number
        const unsigned int mode = (unsigned int)key->value[REDDO2D_SEQUENCE_MODE];
        mmgr_line_ch(out, ' ');
        mmgr_line_put(out, skeleton_words()[SKELETON_WORDS_SEQUENCE].words[mode]);
        mmgr_line_ch(out, ' ');
        mmgr_line_decimal(out, (unsigned int)key->value[REDDO2D_SEQUENCE_INDEX], 1u);
        mmgr_line_ch(out, ' ');
        statement_seconds_put(out, key->value[REDDO2D_SEQUENCE_DELAY]);
    }
    else if (key->value[REDDO2D_DEFORM_OFFSET] != 0.0)
    {
        mmgr_line_put(out, " offset ");
        // the read takes a whole offset under REDDO2D_FILE_BYTES alone
        mmgr_line_decimal(out, (unsigned int)key->value[REDDO2D_DEFORM_OFFSET], 1u);
    }
}

int reddo2d_edit_placeholder_parented(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    char name[REDDO2D_CHAIN_BYTES];
    if ((args->attachment >= skeleton->count.attachments) ||
        !edit_attachment_free(skeleton, skeleton->attachments[args->attachment].slot, PLACEHOLDER_STEM, name))
    {
        return 0;
    }
    Reddo2dEditCfg move = *args;
    move.slot = skeleton->attachments[args->attachment].slot;
    move.value_word = name;
    return reddo2d_edit_attachment_parented(&move);
}

int reddo2d_edit_placeholder_made(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    char name[REDDO2D_CHAIN_BYTES];
    const int vacant =
        (args->slot < skeleton->count.slots) && edit_attachment_free(skeleton, args->slot, PLACEHOLDER_STEM, name);
    if (!vacant)
    {
        return 0;
    }
    const Reddo2dSlot *const slot = &skeleton->slots[args->slot];
    const size_t chain = cellul.len(&(CatenaFinitaCfg){.src = slot->name, .cap = REDDO2D_CHAIN_BYTES});
    const size_t length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = sizeof(name)});
    // the chain of the statement is the chain of the `slot`, a dot and the name, inside REDDO2D_CHAIN_BYTES
    if ((chain + 1u + length) >= REDDO2D_CHAIN_BYTES)
    {
        return 0;
    }
    const size_t put = mmgr_line_put(args->out, "placeholder ") + mmgr_line_put_n(args->out, slot->name, chain) +
                       mmgr_line_put(args->out, ".") + mmgr_line_put_n(args->out, name, length) +
                       mmgr_line_put(args->out, "\n");
    *args->lines_out = slot->line + 1u;
    // the statement is the word and a blank, the chain, a dot, the name and a line break
    return put == (chain + length + 14u);
}

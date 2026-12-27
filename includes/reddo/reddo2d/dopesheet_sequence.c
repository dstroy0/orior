// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_sequence.c: a sequence key of an attachment put among the keys of a take. The key button next to the
// sequence field of Spine puts one thus. The key holds its mode, the place of its first image, and the seconds of each
// image
#include "dopesheet_internal.h"
#include "skeleton_internal.h"

#include "cellularum_laboro/cellularum_laboro.h"

// The group of the sequence keys of the first attachment. It comes after those of the constraints
// (dopesheet_constraint.c), with their eleven timelines
#define SEQUENCE_GROUPS                                                                                                \
    (REDDO2D_KEY_GROUPS + (3u * REDDO2D_BONES * REDDO2D_TOOLS) + (7u * REDDO2D_SLOTS) + REDDO2D_BONES + 1u +           \
     REDDO2D_EVENTS + (REDDO2D_CONSTRAINTS * 11u))
_Static_assert((SEQUENCE_GROUPS + REDDO2D_ATTACHMENTS) <=
                   (REDDO2D_KEY_GROUPS + (REDDO2D_BONES * REDDO2D_TOOLS) + 8192u),
               "dopesheet_sequence.c: the groups of the sequences stay under the groups of a paste");

// whether the key `key` is a sequence key of the attachment of the put
static int dopesheet_sequence_hit(const Reddo2dDopesheetCfg *args, const Reddo2dKey *key)
{
    const Reddo2dAttachment *const attachment = &args->skeleton_read->attachments[args->attachment];
    return (key->target == REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_SLOT, attachment->slot)) &&
           (key->timeline == REDDO2D_TIMELINE_SEQUENCE) && (key->skin == attachment->skin) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = key->name, .other = attachment->name,
                      .cap = REDDO2D_CHAIN_BYTES);
}

// The statement of the sequence key of the put. It names its skin where that is not `default`, and it leaves out the
// seconds of an image where they are 0
static int dopesheet_sequence_put(const Reddo2dDopesheetCfg *args, VerbaLinea *out, unsigned int *lines)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dAttachment *const attachment = &skeleton->attachments[args->attachment];
    const double *const amounts = args->amounts_read;
    statement_name_put(out, skeleton->slots[attachment->slot].name);
    mmgr_line_put(out, ".sequence(");
    statement_name_put(out, attachment->name);
    const char *const skin = skeleton->skins[attachment->skin].name;
    if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = skin, .other = "default", .cap = REDDO2D_CHAIN_BYTES))
    {
        mmgr_line_put(out, " skin ");
        statement_name_put(out, skin);
    }
    mmgr_line_ch(out, ' ');
    // the put holds the mode as a place in the table of its words, and the index as a whole number
    mmgr_line_put(out, skeleton_words()[SKELETON_WORDS_SEQUENCE].words[(unsigned int)amounts[REDDO2D_SEQUENCE_MODE]]);
    mmgr_line_ch(out, ' ');
    mmgr_line_decimal(out, (unsigned int)amounts[REDDO2D_SEQUENCE_INDEX], 1u);
    if (amounts[REDDO2D_SEQUENCE_DELAY] > 0.0)
    {
        mmgr_line_ch(out, ' ');
        statement_seconds_put(out, amounts[REDDO2D_SEQUENCE_DELAY]);
    }
    mmgr_line_put(out, ")\n");
    *lines = 1u;
    return mmgr_line_ok(out) ? 1 : 0;
}

int reddo2d_dopesheet_sequenced(const Reddo2dDopesheetCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    if ((args->attachment >= skeleton->count.attachments) || (skeleton->fps <= 0.0))
    {
        return 0;
    }
    const Reddo2dAttachment *const attachment = &skeleton->attachments[args->attachment];
    const double *const amounts = args->amounts_read;
    const double mode = amounts[REDDO2D_SEQUENCE_MODE];
    const int sequenced = ((attachment->given & (1u << REDDO2D_ATTACHMENT_SEQUENCE_COUNT)) != 0u) &&
                          (attachment->skin < skeleton->count.skins);
    // a mode that plays needs the seconds of an image
    const int plays = (mode == (double)REDDO2D_SEQUENCE_HOLD) || (amounts[REDDO2D_SEQUENCE_DELAY] > 0.0);
    if (!sequenced || !plays || (mode < 0.0) || (mode > (double)REDDO2D_SEQUENCE_PINGPONG_REVERSE) ||
        (amounts[REDDO2D_SEQUENCE_INDEX] < 0.0))
    {
        return 0;
    }
    Reddo2dDopesheetEntry *const entry =
        dopesheet_key_placed(args, dopesheet_sequence_hit, dopesheet_sequence_put, REDDO2D_TIMELINE_SEQUENCE);
    if (entry == EMBED_NULL)
    {
        return 0;
    }
    // the timeline of a sequence is the place of its first key in the animation, or a group of its own with no key yet
    const Reddo2dAnimation *const animation = &skeleton->animations[args->animation];
    entry->group = SEQUENCE_GROUPS + args->attachment;
    for (unsigned int key = animation->keys; key > 0u; key -= 1u)
    {
        const unsigned int place = animation->first_key + key - 1u;
        entry->group = dopesheet_sequence_hit(args, &skeleton->keys[place]) ? place : entry->group;
    }
    // a sequence changes at its key, and so its key has no curve
    entry->curves = 0u;
    return 1;
}

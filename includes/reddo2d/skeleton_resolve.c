// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_resolve.c: the names of the first walk of a skeleton found in its sorted names. A bone, a `slot` and an
// attachment each find their parent through the longest front of their chain that names a thing of the right kind. A
// link and a target find the thing of their whole name. Then each value that a record leaves out takes its value. A
// bone takes it from its parent, and each other record takes the value of Spine
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "skeleton_internal.h"

// the blanks that end a word of a link
static const char s_blanks[] = " \t\r\n";

// the values of a root bone, of a `slot` and of an attachment, where they leave a value out
static const double s_root[REDDO2D_BONE_VALUES] = {0.0, 0.0, 0.0, 1.0, 1.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0x989898ffu, 1.0};
static const double s_slot[REDDO2D_SLOT_VALUES] = {0xffffffffu, 0.0, 0.0, 1.0};
static const double s_attachment[REDDO2D_ATTACHMENT_VALUES] = {0.0, 0.0, 0.0, 1.0, 1.0, 0.0, 0.0, 0xffffffffu};

// The values of each kind of constraint where it leaves a value out. A mix of y that a constraint leaves out takes its
// mix of x after this, as Spine gives it
static const double s_constraint[4][REDDO2D_CONSTRAINT_VALUES] = {
    {0.0, 0.0, 1.0, 0.0, 1.0},
    {0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0},
    {0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0},
    {0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 5000.0, 60.0, 1.0, 100.0, 1.0, 1.0, 0.0, 0.0, 1.0}};

// the values that `given` leaves out taken from `from`
static void skeleton_values_filled(double *value, unsigned int given, const double *from, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        value[at] = ((given & (1u << at)) != 0u) ? value[at] : from[at];
    }
}

// the place of the thing of the terminated `name`, REDDO2D_NONE where none has it
static unsigned int skeleton_place(const Reddo2dSkeleton *skeleton, const char *name)
{
    return EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = name);
}

// The place of the thing of the kind `kind` that the longest front of `name` names, REDDO2D_NONE where none. The front
// ends before a dot, and `cut_out` takes the length of the front
static unsigned int skeleton_front(const Reddo2dSkeleton *skeleton, const char *name, unsigned int kind,
                                   unsigned int *cut_out)
{
    char front[REDDO2D_CHAIN_BYTES];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = front, .src = name, .bytes = REDDO2D_CHAIN_BYTES);
    // a name is below REDDO2D_CHAIN_BYTES bytes
    unsigned int length =
        (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = front, .cap = REDDO2D_CHAIN_BYTES);
    const char *dot = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = front, .cap = length, .byte = '.');
    while (dot != NULL)
    {
        // the dot lies inside the name, and the bytes from it to the end become 0
        length = (unsigned int)(dot - front);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = front + length, .val = 0, .bytes = REDDO2D_CHAIN_BYTES - length);
        const unsigned int place = skeleton_place(skeleton, front);
        if ((place != REDDO2D_NONE) && (REDDO2D_SKELETON_KIND(place) == kind))
        {
            *cut_out = length;
            return place;
        }
        dot = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = front, .cap = length, .byte = '.');
    }
    return REDDO2D_NONE;
}

// The links from `first`, `count` of them, each a place of a word in the text, found as the places of the things that
// they name. A thing must be of a kind of the bits of `kinds`. The answer is REDDO2D_READ, REDDO2D_TEXT_LONG, or
// REDDO2D_NAME_UNKNOWN
static unsigned int skeleton_links_found(Reddo2dSkeleton *skeleton, unsigned int first, unsigned int count,
                                         unsigned int kinds)
{
    for (unsigned int at = first; at < (first + count); at += 1u)
    {
        const char *const word = skeleton->text + skeleton->links[at];
        // a word lies in its line, which is below REDDO2D_STATEMENT bytes
        const unsigned int length = (unsigned int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = word,
                                                             .cap = REDDO2D_STATEMENT, .other = s_blanks);
        char name[REDDO2D_CHAIN_BYTES];
        if (skeleton_name_set(name, (SkeletonWord){.text = word, .length = length}) != REDDO2D_READ)
        {
            return REDDO2D_TEXT_LONG;
        }
        const unsigned int place = skeleton_place(skeleton, name);
        if ((place == REDDO2D_NONE) || ((kinds & (1u << REDDO2D_SKELETON_KIND(place))) == 0u))
        {
            return REDDO2D_NAME_UNKNOWN;
        }
        skeleton->links[at] = place;
    }
    return REDDO2D_READ;
}

// Each bone with its parent and the values that it leaves out. The answer is REDDO2D_READ, or REDDO2D_NAME_UNKNOWN at
// the line in `line_out` for a bone that comes before its parent
static unsigned int skeleton_bones_resolved(Reddo2dSkeleton *skeleton, unsigned int *line_out)
{
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        Reddo2dBone *const bone = &skeleton->bones[at];
        unsigned int cut = 0u;
        const unsigned int place = skeleton_front(skeleton, bone->name, REDDO2D_SKELETON_BONE, &cut);
        bone->parent = (place == REDDO2D_NONE) ? REDDO2D_NONE : REDDO2D_SKELETON_INDEX(place);
        if ((bone->parent != REDDO2D_NONE) && (bone->parent >= at))
        {
            *line_out = bone->line;
            return REDDO2D_NAME_UNKNOWN;
        }
        skeleton_values_filled(bone->value, bone->given,
                               (bone->parent == REDDO2D_NONE) ? s_root : skeleton->bones[bone->parent].value,
                               REDDO2D_BONE_VALUES);
    }
    return REDDO2D_READ;
}

// Each constraint with its bones, its target and the values that it leaves out. The answer is REDDO2D_READ, or a
// refusal at the line in `line_out`
static unsigned int skeleton_constraints_resolved(Reddo2dSkeleton *skeleton, unsigned int *line_out)
{
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        Reddo2dConstraint *const constraint = &skeleton->constraints[at];
        *line_out = constraint->line;
        const unsigned int kind = constraint->kind;
        const int bones_fit = (constraint->links != 0u) &&
                              ((kind != REDDO2D_CONSTRAINT_IK) || (constraint->links <= 2u)) &&
                              ((kind != REDDO2D_CONSTRAINT_PHYSICS) || (constraint->links == 1u));
        const int target_fits = (kind == REDDO2D_CONSTRAINT_PHYSICS) == (constraint->target_name[0] == '\0');
        if (!bones_fit || !target_fits)
        {
            return REDDO2D_WORD_COUNT;
        }
        unsigned int answer =
            skeleton_links_found(skeleton, constraint->first_link, constraint->links, 1u << REDDO2D_SKELETON_BONE);
        const unsigned int target_kind =
            (kind == REDDO2D_CONSTRAINT_PATH) ? REDDO2D_SKELETON_SLOT : REDDO2D_SKELETON_BONE;
        constraint->target =
            (kind == REDDO2D_CONSTRAINT_PHYSICS) ? REDDO2D_NONE : skeleton_place(skeleton, constraint->target_name);
        if ((answer == REDDO2D_READ) && (kind != REDDO2D_CONSTRAINT_PHYSICS) &&
            ((constraint->target == REDDO2D_NONE) || (REDDO2D_SKELETON_KIND(constraint->target) != target_kind)))
        {
            answer = REDDO2D_NAME_UNKNOWN;
        }
        if (answer != REDDO2D_READ)
        {
            return answer;
        }
        skeleton_values_filled(constraint->value, constraint->given, s_constraint[kind], REDDO2D_CONSTRAINT_VALUES);
        // a mix of y left out takes the mix of x
        const unsigned int mix_x =
            (kind == REDDO2D_CONSTRAINT_TRANSFORM) ? REDDO2D_TRANSFORM_MIX_X : REDDO2D_PATH_MIX_X;
        if (((kind == REDDO2D_CONSTRAINT_TRANSFORM) || (kind == REDDO2D_CONSTRAINT_PATH)) &&
            ((constraint->given & (1u << (mix_x + 1u))) == 0u))
        {
            constraint->value[mix_x + 1u] = constraint->value[mix_x];
        }
        if ((kind == REDDO2D_CONSTRAINT_TRANSFORM) &&
            ((constraint->given & (1u << REDDO2D_TRANSFORM_MIX_SCALE_Y)) == 0u))
        {
            constraint->value[REDDO2D_TRANSFORM_MIX_SCALE_Y] = constraint->value[REDDO2D_TRANSFORM_MIX_SCALE_X];
        }
    }
    return REDDO2D_READ;
}

// Each attachment with its `slot`, its name in the `slot`, its image, the end of a clip, and the values that it leaves
// out. The answer is REDDO2D_READ, or a refusal at the line in `line_out`
static unsigned int skeleton_attachments_resolved(Reddo2dSkeleton *skeleton, unsigned int *line_out)
{
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        Reddo2dAttachment *const attachment = &skeleton->attachments[at];
        *line_out = attachment->line;
        unsigned int cut = 0u;
        const unsigned int place = skeleton_front(skeleton, attachment->name, REDDO2D_SKELETON_SLOT, &cut);
        if (place == REDDO2D_NONE)
        {
            return REDDO2D_NAME_UNKNOWN;
        }
        attachment->slot = REDDO2D_SKELETON_INDEX(place);
        // the name in the `slot` is the rest of the chain after the dot, which the bytes after it fill with 0
        EMBED_CALL(memor.move_down, MemoriaCfg, .dst = attachment->name, .src = attachment->name + cut + 1u,
                   .bytes = REDDO2D_CHAIN_BYTES - cut - 1u);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = attachment->name + REDDO2D_CHAIN_BYTES - cut - 1u, .val = 0,
                   .bytes = cut + 1u);
        const int region = attachment->type == REDDO2D_ATTACHMENT_REGION;
        const int clip = attachment->type == REDDO2D_ATTACHMENT_CLIPPING;
        const int polygon = (attachment->type == REDDO2D_ATTACHMENT_BOUNDINGBOX) || clip;
        if (polygon && ((attachment->numbers < 6u) || ((attachment->numbers % 2u) != 0u)))
        {
            return REDDO2D_WORD_COUNT;
        }
        attachment->end_slot = REDDO2D_NONE;
        if (clip && (attachment->path[0] != '\0'))
        {
            const unsigned int end = skeleton_place(skeleton, attachment->path);
            if ((end == REDDO2D_NONE) || (REDDO2D_SKELETON_KIND(end) != REDDO2D_SKELETON_SLOT))
            {
                return REDDO2D_NAME_UNKNOWN;
            }
            attachment->end_slot = REDDO2D_SKELETON_INDEX(end);
        }
        if (region && (attachment->path[0] == '\0'))
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = attachment->path, .src = attachment->name,
                       .bytes = REDDO2D_CHAIN_BYTES);
        }
        skeleton_values_filled(attachment->value, attachment->given, s_attachment, REDDO2D_ATTACHMENT_VALUES);
    }
    return REDDO2D_READ;
}

unsigned int skeleton_resolved(Reddo2dSkeleton *skeleton, unsigned int *line_out)
{
    unsigned int answer = skeleton_bones_resolved(skeleton, line_out);
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < skeleton->count.slots); at += 1u)
    {
        Reddo2dSlot *const slot = &skeleton->slots[at];
        unsigned int cut = 0u;
        const unsigned int place = skeleton_front(skeleton, slot->name, REDDO2D_SKELETON_BONE, &cut);
        *line_out = slot->line;
        answer = (place == REDDO2D_NONE) ? REDDO2D_NAME_UNKNOWN : REDDO2D_READ;
        slot->bone = REDDO2D_SKELETON_INDEX(place);
        skeleton_values_filled(slot->value, slot->given, s_slot, REDDO2D_SLOT_VALUES);
    }
    answer = (answer == REDDO2D_READ) ? skeleton_constraints_resolved(skeleton, line_out) : answer;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < skeleton->count.skins); at += 1u)
    {
        const Reddo2dSkin *const skin = &skeleton->skins[at];
        *line_out = skin->line;
        answer = skeleton_links_found(skeleton, skin->first_link, skin->links,
                                      (1u << REDDO2D_SKELETON_BONE) | (1u << REDDO2D_SKELETON_CONSTRAINT));
    }
    return (answer == REDDO2D_READ) ? skeleton_attachments_resolved(skeleton, line_out) : answer;
}

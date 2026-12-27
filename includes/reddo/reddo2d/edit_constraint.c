// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_constraint.c: a new constraint of Spine, and new bones or a new target for one that is there. A new constraint
// takes the word of its kind as its name, or that word and the first number from 2 that no other thing has. Its
// statement has its bones and its target, and each value takes its default. Where a constraint has an `order` over 0,
// the new one takes the greatest, and thus it applies last.
//
// The statement goes after the last constraint. A skeleton with no constraint takes it before its first event or
// animation, and one with none of them at the end.
//
// An ik has one bone, or a bone and its child. A physics constraint has one bone and no target. The target of a path
// constraint is a `slot`, and that of another kind is a bone. A bone of a constraint is never its target, and the
// target is not under a bone of an ik or of a transform constraint.
//
// The target of a slider is an animation, in its key `animation`. It has no bone, or one bone that gives its time. A
// first bone takes `max` too, the last second of the animation, where the statement has none
#include "edit_internal.h"

#include "memoria_operor/memoria_operor.h"

// the words of the kinds, in the order of REDDO2D_CONSTRAINT_*
static const char *const s_constraint_kinds[REDDO2D_CONSTRAINT_KINDS] = {"ik", "transform", "path", "physics",
                                                                         "slider"};
_Static_assert((REDDO2D_CONSTRAINT_IK == 0u) && (REDDO2D_CONSTRAINT_TRANSFORM == 1u) &&
                   (REDDO2D_CONSTRAINT_PATH == 2u) && (REDDO2D_CONSTRAINT_PHYSICS == 3u) &&
                   (REDDO2D_CONSTRAINT_SLIDER == 4u),
               "edit_constraint.c: the words of the kinds stand in the order of their codes");

// 1 where the bone `bone` is `over` or is under it
static int constraint_under(const Reddo2dSkeleton *skeleton, unsigned int bone, unsigned int over)
{
    // a parent stands before its child bones in the table, and thus the walk ends
    while ((bone != REDDO2D_NONE) && (bone > over))
    {
        bone = skeleton->bones[bone].parent;
    }
    return bone == over;
}

int reddo2d_edit_constraint_allowed(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const unsigned int kind = args->kind;
    const unsigned int count = args->count;
    if (kind == REDDO2D_CONSTRAINT_SLIDER)
    {
        return (count <= 1u) && (args->target < skeleton->count.animations) &&
               ((count == 0u) || (args->bones[0] < skeleton->count.bones));
    }
    if ((kind > REDDO2D_CONSTRAINT_PHYSICS) || (count == 0u))
    {
        return 0;
    }
    const int physics = kind == REDDO2D_CONSTRAINT_PHYSICS;
    const int path = kind == REDDO2D_CONSTRAINT_PATH;
    const unsigned int targets = path ? skeleton->count.slots : skeleton->count.bones;
    if ((!physics && (args->target >= targets)) || (physics && (count != 1u)))
    {
        return 0;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int bone = args->bones[at];
        if ((bone >= skeleton->count.bones) || (!physics && !path && constraint_under(skeleton, args->target, bone)))
        {
            return 0;
        }
    }
    const int child = (count == 2u) && (skeleton->bones[args->bones[1]].parent == args->bones[0]);
    return (kind != REDDO2D_CONSTRAINT_IK) || (count == 1u) || child;
}

// the names of the bones of `args` onto its line, each after a blank
static void constraint_bones_put(const Reddo2dEditCfg *args)
{
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        mmgr_line_ch(args->out, ' ');
        statement_name_put(args->out, args->skeleton_read->bones[args->bones[at]].name);
    }
}

// the name of the target of `args` onto its line, after a blank
static void constraint_target_put(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    mmgr_line_ch(args->out, ' ');
    if (args->kind == REDDO2D_CONSTRAINT_SLIDER)
    {
        statement_name_put(args->out, skeleton->animations[args->target].name);
        return;
    }
    statement_name_put(args->out, (args->kind == REDDO2D_CONSTRAINT_PATH) ? skeleton->slots[args->target].name
                                                                          : skeleton->bones[args->target].name);
}

int reddo2d_edit_constraint_made(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    char name[REDDO2D_CHAIN_BYTES];
    if (!reddo2d_edit_constraint_allowed(args) || !edit_name_free(skeleton, s_constraint_kinds[args->kind], 1u, name))
    {
        return 0;
    }
    const int physics = args->kind == REDDO2D_CONSTRAINT_PHYSICS;
    const int slider = args->kind == REDDO2D_CONSTRAINT_SLIDER;
    mmgr_line_put(args->out, s_constraint_kinds[args->kind]);
    mmgr_line_ch(args->out, ' ');
    statement_name_put(args->out, name);
    if (args->count != 0u)
    {
        mmgr_line_put(args->out, (physics || slider) ? " bone" : " bones");
        constraint_bones_put(args);
    }
    if (!physics)
    {
        mmgr_line_put(args->out, slider ? " animation" : " target");
        constraint_target_put(args);
    }
    double greatest = 0.0;
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        const double order = skeleton->constraints[at].value[REDDO2D_CONSTRAINT_ORDER];
        greatest = (order > greatest) ? order : greatest;
    }
    if (greatest > 0.0)
    {
        mmgr_line_put(args->out, " order");
        // an `order` is a small whole number, and a float holds it
        edit_number_put(args->out, (float)greatest, 1.0);
    }
    mmgr_line_ch(args->out, '\n');
    // the read gives the records of each kind in the order of their lines
    const unsigned int event = (skeleton->count.events != 0u) ? skeleton->events[0].line : 0u;
    const unsigned int animation = (skeleton->count.animations != 0u) ? skeleton->animations[0].line : 0u;
    const int events_first = (event != 0u) && ((animation == 0u) || (event < animation));
    const unsigned int constraints = skeleton->count.constraints;
    *args->lines_out =
        (constraints != 0u) ? (skeleton->constraints[constraints - 1u].line + 1u) : (events_first ? event : animation);
    return mmgr_line_ok(args->out) ? 1 : 0;
}

// the statement `line` of the constraint with the value `place` of its key `order` onto the line of `args`. A statement
// with no such key takes it after its last word. 1, or 0 where the words do not split
static int constraint_order_put(const Reddo2dEditCfg *args, StatementLine line, unsigned int links, unsigned int place)
{
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    if ((statement_words_split(line.text, line.length, words, &count) != REDDO2D_READ) || (count < 2u))
    {
        return 0;
    }
    const char *const end = line.text + line.length;
    unsigned int found = REDDO2D_NONE;
    // each key but the list of the bones has one word after it
    for (unsigned int at = 2u; (at + 1u) < count;)
    {
        const int bones = statement_word_is(words[at], "bones") || statement_word_is(words[at], "bone");
        found = statement_word_is(words[at], "order") ? at : found;
        at += (bones ? links : 1u) + 1u;
    }
    const int keyed = found != REDDO2D_NONE;
    const char *const head = statement_word_end(end, words[keyed ? found : (count - 1u)]);
    const char *const tail = keyed ? statement_word_end(end, words[found + 1u]) : head;
    (void)mmgr_line_put_n(args->out, line.text, (embed_word)(head - line.text));
    if (!keyed)
    {
        mmgr_line_put(args->out, " order");
    }
    // a place is under REDDO2D_CONSTRAINTS, and a float holds it whole
    edit_number_put(args->out, (float)place, 1.0);
    (void)mmgr_line_put_n(args->out, tail, (embed_word)(end - tail));
    mmgr_line_ch(args->out, '\n');
    return 1;
}

int reddo2d_edit_constraint_ordered(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const unsigned int count = skeleton->count.constraints;
    unsigned int place[REDDO2D_CONSTRAINTS];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        place[at] = REDDO2D_NONE;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if ((args->order_read[at] >= count) || (place[args->order_read[at]] != REDDO2D_NONE))
        {
            return 0;
        }
        place[args->order_read[at]] = at;
    }
    unsigned int first = REDDO2D_NONE;
    unsigned int last = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const Reddo2dConstraint *const constraint = &skeleton->constraints[at];
        const int changes = constraint->value[REDDO2D_CONSTRAINT_ORDER] != (double)place[at];
        first = (changes && (constraint->line < first)) ? constraint->line : first;
        last = (changes && (constraint->line > last)) ? constraint->line : last;
    }
    if (first == REDDO2D_NONE)
    {
        return 0;
    }
    // the read gives the constraints in the order of their lines, and thus one pass meets each of them
    unsigned int next = 0u;
    unsigned int at = 0u;
    int split = 1;
    for (unsigned int number = 1u; (at < args->length) && (number <= last) && split; number += 1u)
    {
        const StatementLine line = statement_line(args->text, args->length, at);
        const int own = (next < count) && (skeleton->constraints[next].line == number);
        const int changes = own && (skeleton->constraints[next].value[REDDO2D_CONSTRAINT_ORDER] != (double)place[next]);
        if (changes)
        {
            split = constraint_order_put(args, line, skeleton->constraints[next].links, place[next]);
        }
        else if (number >= first)
        {
            (void)mmgr_line_put_n(args->out, args->text + at, line.next - at);
        }
        next += own ? 1u : 0u;
        at = line.next;
    }
    args->places_out[0] = first;
    args->places_out[1] = last + 1u;
    return split && (mmgr_line_ok(args->out) != EMBED_FALSE);
}

int reddo2d_edit_constraint_named(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    if ((args->constraint >= skeleton->count.constraints) || !reddo2d_edit_constraint_allowed(args))
    {
        return 0;
    }
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    if (statement_words_split(args->text, args->length, words, &count) != REDDO2D_READ)
    {
        return 0;
    }
    const Reddo2dConstraint *const constraint = &skeleton->constraints[args->constraint];
    const unsigned int links = constraint->links;
    const char *from = args->text;
    const char *const end = args->text + args->length;
    // each key but the list of the bones has one word after it
    for (unsigned int at = 2u; at < count;)
    {
        const int bones = statement_word_is(words[at], "bones") || statement_word_is(words[at], "bone");
        const int target = statement_word_is(words[at], "target") || statement_word_is(words[at], "animation");
        const unsigned int values = bones ? links : 1u;
        if ((at + values) >= count)
        {
            return 0;
        }
        if (bones || target)
        {
            // a list with no bone left goes with its key
            const int goes = bones && (args->count == 0u);
            const char *const key_end = statement_word_end(end, words[goes ? (at - 1u) : at]);
            (void)mmgr_line_put_n(args->out, from, (embed_word)(key_end - from));
            from = statement_word_end(end, words[at + values]);
            if (bones)
            {
                constraint_bones_put(args);
            }
            else
            {
                constraint_target_put(args);
            }
        }
        at += values + 1u;
    }
    (void)mmgr_line_put_n(args->out, from, (embed_word)(end - from));
    if ((links == 0u) && (args->count != 0u))
    {
        mmgr_line_put(args->out, " bone");
        constraint_bones_put(args);
        if (constraint->value[REDDO2D_SLIDER_MAX] == 0.0)
        {
            mmgr_line_put(args->out, " max ");
            statement_seconds_put(args->out, skeleton->animations[args->target].duration);
        }
    }
    return mmgr_line_ok(args->out) ? 1 : 0;
}

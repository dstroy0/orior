// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_line.c: the finds of an edit in a skeleton. They find the record of a line or of a name, a line of the text,
// and the skins that name a record.
#include "skeleton_line.h"

#include "memoria_operor/memoria_operor.h"

_Static_assert(REDDO2D_SKINS <= 64u, "skeleton_line.c: a word has a bit for each skin");

// The line of the statement of the record `at` of the kind `kind`, 0 for a kind with no such record
static unsigned int record_line(const Reddo2dSkeleton *skeleton, unsigned int kind, unsigned int at)
{
    switch (kind)
    {
    case REDDO2D_SKELETON_BONE:
        return skeleton->bones[at].line;
    case REDDO2D_SKELETON_SLOT:
        return skeleton->slots[at].line;
    case REDDO2D_SKELETON_CONSTRAINT:
        return skeleton->constraints[at].line;
    case REDDO2D_SKELETON_EVENT:
        return skeleton->events[at].line;
    case REDDO2D_SKELETON_SKIN:
        return skeleton->skins[at].line;
    case REDDO2D_SKELETON_ANIMATION:
        return skeleton->animations[at].line;
    default:
        return skeleton->attachments[at].line;
    }
}

unsigned int reddo2d_skeleton_line_found(const Reddo2dSkeletonLineCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    // the count of the records of each kind, 0 for the place that is no kind
    const unsigned int counts[REDDO2D_LINE_ATTACHMENT + 1u] = {0u,
                                                               skeleton->count.bones,
                                                               skeleton->count.slots,
                                                               skeleton->count.constraints,
                                                               skeleton->count.events,
                                                               skeleton->count.skins,
                                                               skeleton->count.animations,
                                                               skeleton->count.attachments};
    const unsigned int count =
        ((args->line != 0ULL) && (args->kind <= REDDO2D_LINE_ATTACHMENT)) ? counts[args->kind] : 0u;
    unsigned int at = 0u;
    while ((at < count) && ((unsigned long long)record_line(skeleton, args->kind, at) != args->line))
    {
        at += 1u;
    }
    return (at < count) ? at : REDDO2D_NONE;
}

const char *reddo2d_skeleton_line_passed(const Reddo2dSkeletonLineCfg *args)
{
    const char *from = args->text;
    // the walk jumps from each line end to the next
    for (unsigned long long at = 0ULL; (at < args->lines) && (from != EMBED_NULL); at += 1ULL)
    {
        const char *const next =
            EMBED_CALL(memor.chr, MemoriaCfg, .src = from, .val = '\n', .bytes = (embed_word)(args->end - from));
        from = (next != EMBED_NULL) ? (next + 1) : EMBED_NULL;
    }
    return from;
}

const char *reddo2d_skeleton_line_stop(const Reddo2dSkeletonLineCfg *args)
{
    const char *const next = (args->text != EMBED_NULL)
                                 ? EMBED_CALL(memor.chr, MemoriaCfg, .src = args->text, .val = '\n',
                                              .bytes = (embed_word)(args->end - args->text))
                                 : EMBED_NULL;
    return (next != EMBED_NULL) ? next : args->end;
}

unsigned long long reddo2d_skeleton_line_skins(const Reddo2dSkeletonLineCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const unsigned int sought = REDDO2D_SKELETON_PLACE(args->kind, args->place);
    unsigned long long skins = 0ULL;
    for (unsigned int at = 0u; at < skeleton->count.skins; at += 1u)
    {
        const Reddo2dSkin *const record = &skeleton->skins[at];
        int names = 0;
        for (unsigned int link = 0u; !names && (link < record->links); link += 1u)
        {
            names = skeleton->links[record->first_link + link] == sought;
        }
        skins |= names ? (1ULL << (at & 63u)) : 0ULL;
    }
    return skins;
}

unsigned int reddo2d_skeleton_line_named(const Reddo2dSkeletonLineCfg *args)
{
    const unsigned int found =
        (args->name[0] != '\0')
            ? EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = args->skeleton_read,
                         .name = args->name, .scopes = skeleton_kind_scopes(args->kind))
            : REDDO2D_NONE;
    const int same = (found != REDDO2D_NONE) && (REDDO2D_SKELETON_KIND(found) == args->kind);
    return same ? REDDO2D_SKELETON_INDEX(found) : REDDO2D_NONE;
}

unsigned int reddo2d_skeleton_line_record(const Reddo2dSkeletonLineCfg *args)
{
    static const unsigned int s_kinds[4] = {REDDO2D_SKELETON_BONE, REDDO2D_SKELETON_SLOT, REDDO2D_SKELETON_CONSTRAINT,
                                            REDDO2D_SKELETON_EVENT};
    unsigned int found = REDDO2D_NONE;
    for (unsigned int kind = 0u; (found == REDDO2D_NONE) && (kind < 4u); kind += 1u)
    {
        const unsigned int at =
            EMBED_CALL(reddo2d_skeleton_line.found, Reddo2dSkeletonLineCfg, .skeleton_read = args->skeleton_read,
                       .kind = s_kinds[kind], .line = args->line);
        found = (at != REDDO2D_NONE) ? REDDO2D_SKELETON_PLACE(s_kinds[kind], at) : REDDO2D_NONE;
    }
    return found;
}

unsigned int reddo2d_skeleton_line_target(const Reddo2dSkeletonLineCfg *args)
{
    unsigned int found = reddo2d_skeleton_line_record(args);
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dAnimation *const held = &skeleton->animations[args->animation];
    for (unsigned int at = 0u; at < held->keys; at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[held->first_key + at];
        found = ((unsigned long long)key->line == args->line) ? key->target : found;
    }
    return found;
}

unsigned int reddo2d_skeleton_line_last(const Reddo2dSkeletonLineCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dSkeletonCounts *const count = &skeleton->count;
    // the records of a table are in the order of their lines, but the attachments go by their skins
    const unsigned int lines[5] = {(count->bones != 0u) ? skeleton->bones[count->bones - 1u].line : 0u,
                                   (count->slots != 0u) ? skeleton->slots[count->slots - 1u].line : 0u,
                                   (count->constraints != 0u) ? skeleton->constraints[count->constraints - 1u].line
                                                              : 0u,
                                   (count->events != 0u) ? skeleton->events[count->events - 1u].line : 0u,
                                   (count->skins != 0u) ? skeleton->skins[count->skins - 1u].end_line : 0u};
    unsigned int last = 0u;
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        last = (lines[at] > last) ? lines[at] : last;
    }
    for (unsigned int at = 0u; at < count->attachments; at += 1u)
    {
        last = (skeleton->attachments[at].end_line > last) ? skeleton->attachments[at].end_line : last;
    }
    return last;
}

unsigned int reddo2d_skeleton_line_tail(const Reddo2dSkeletonLineCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const unsigned int last = reddo2d_skeleton_line_last(args);
    unsigned int at = 0u;
    while ((at < skeleton->count.animations) && (skeleton->animations[at].line < last))
    {
        at += 1u;
    }
    return (at < skeleton->count.animations) ? skeleton->animations[at].line : 0u;
}

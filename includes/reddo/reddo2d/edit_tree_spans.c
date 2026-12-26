// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_tree_spans.c: the lines of a text that an edit of the tree needs, read through the caller. The records of the
// skeleton name the lines, and no other line comes in
#include "edit_tree_internal.h"

void tree_spans_joined(TreeSpans *spans)
{
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < spans->count; at += 1u)
    {
        const TreeSpan span = spans->span[at];
        const int joins = (kept != 0u) && (span.line <= (spans->span[kept - 1u].last + 1u));
        if (joins)
        {
            TreeSpan *const before = &spans->span[kept - 1u];
            before->last = (span.last > before->last) ? span.last : before->last;
        }
        else
        {
            spans->span[kept] = span;
            kept += 1u;
        }
    }
    spans->count = kept;
}

int tree_spans_read(const Reddo2dEditTreeCfg *args, TreeSpans *spans)
{
    // the lines grow through the reads, and thus they go onto the movable tier. One cell then takes them at their size
    PlatformText lines;
    platform_text_begun(&lines, REDDO2D_FILE_BYTES, platform_owner_place(args->owner), PLATFORM_TIER_MOVABLE);
    int whole = 1;
    for (unsigned int at = 0u; whole && (at < spans->count); at += 1u)
    {
        TreeSpan *const span = &spans->span[at];
        // the text is below REDDO2D_FILE_BYTES, which an unsigned int holds
        span->at = (unsigned int)platform_text_size(&lines);
        whole = EMBED_CALL(args->lines, Reddo2dSkeletonLinesCfg, .context = args->context, .first = span->line,
                           .last = span->last, .out = &lines.line);
        mmgr_line_ch(&lines.line, '\n');
        whole = whole && (mmgr_line_ok(&lines.line) != EMBED_FALSE);
        span->end = (unsigned int)platform_text_size(&lines);
    }
    const size_t bytes = whole ? (size_t)platform_text_size(&lines) : 0u;
    spans->text = whole ? g_platform_guard->temporary_buf_alloc(bytes + 1u, args->owner) : NULL;
    if (spans->text != NULL)
    {
        spans->text[bytes] = '\0';
        if ((bytes != 0u) && !platform_text_read(&lines, 0ULL, spans->text, bytes))
        {
            g_platform_guard->buf_release(spans->text, args->owner);
            spans->text = NULL;
        }
    }
    platform_text_ended(&lines);
    return spans->text != NULL;
}

// the last line of the text that a record outside of the animations has
static unsigned int spans_last_line(const Reddo2dSkeleton *skeleton)
{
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

// 1 where the walk takes the whole block of the animation `at`
static int spans_block_taken(const TreeNamesWalk *walk, unsigned int at)
{
    return walk->copies && (walk->names->animation[at] != NULL);
}

// The lines of the walk `walk` put into `spans`, or counted alone where its table is NULL. Those are the lines outside
// of the animations with the statement of each animation, the blocks that take a copy, and the keys that `keyed` takes.
// With `copies`, a key of `deform` has the rest of its block. The answer is 1 where such a key is there
static int spans_found(const TreeNamesWalk *walk, TreeSpans *spans)
{
    const Reddo2dSkeleton *const skeleton = walk->names->args->skeleton_read;
    const unsigned int last = spans_last_line(skeleton);
    unsigned int first = 1u;
    unsigned int count = 0u;
    int bodied = 0;
    for (unsigned int at = 0u; at <= skeleton->count.animations; at += 1u)
    {
        const int tail = at == skeleton->count.animations;
        const Reddo2dAnimation *const animation = tail ? NULL : &skeleton->animations[at];
        const int block = !tail && spans_block_taken(walk, at);
        const TreeSpan span = {.line = first, .last = tail ? last : (block ? animation->end_line : animation->line)};
        const int some = span.last >= span.line;
        if ((spans->span != NULL) && some)
        {
            spans->span[count] = span;
        }
        count += some ? 1u : 0u;
        first = tail ? first : (animation->end_line + 1u);
        const unsigned int keys = (tail || block) ? 0u : animation->keys;
        for (unsigned int each = 0u; each < keys; each += 1u)
        {
            const Reddo2dKey *const key = &skeleton->keys[animation->first_key + each];
            const int taken = walk->keyed(walk->context, key);
            const int body = taken && walk->copies && (key->timeline == REDDO2D_TIMELINE_DEFORM);
            if ((spans->span != NULL) && taken)
            {
                spans->span[count] =
                    (TreeSpan){.line = key->line, .last = body ? (animation->end_line - 1u) : key->line};
            }
            bodied = bodied || body;
            count += taken ? 1u : 0u;
        }
    }
    spans->count = count;
    return bodied;
}

static int spans_order(const void *left, const void *right)
{
    const TreeSpan *const one = (const TreeSpan *)left;
    const TreeSpan *const other = (const TreeSpan *)right;
    return (int)(one->line > other->line) - (int)(one->line < other->line);
}

// Each span of a key of `deform` cut before the next key of the text. The spans are in the order of the text
static void spans_bodies_cut(const TreeNamesWalk *walk, TreeSpans *spans)
{
    const Reddo2dSkeleton *const skeleton = walk->names->args->skeleton_read;
    for (unsigned int at = 0u; at < skeleton->count.animations; at += 1u)
    {
        const Reddo2dAnimation *const animation = &skeleton->animations[at];
        const unsigned int keys = spans_block_taken(walk, at) ? 0u : animation->keys;
        for (unsigned int each = 0u; each < keys; each += 1u)
        {
            const unsigned int line = skeleton->keys[animation->first_key + each].line;
            unsigned int low = 0u;
            unsigned int high = spans->count;
            while (low < high)
            {
                const unsigned int middle = low + ((high - low) >> 1u);
                const int below = spans->span[middle].line < line;
                low = below ? (middle + 1u) : low;
                high = below ? high : middle;
            }
            if (low != 0u)
            {
                TreeSpan *const before = &spans->span[low - 1u];
                before->last = ((line - 1u) < before->last) ? (line - 1u) : before->last;
            }
        }
    }
}

int tree_names_walked(const TreeNamesWalk *walk)
{
    TreeNames *const names = walk->names;
    const Reddo2dSkeleton *const skeleton = names->args->skeleton_read;
    const CellOwner *const owner = names->args->owner;
    if (names->args->lines == NULL)
    {
        walk->walked(walk->context, (TreeSpan){.line = 1u, .end = names->args->length}, 0);
        return 1;
    }
    TreeSpans spans = {.span = NULL};
    const int bodied = spans_found(walk, &spans);
    spans.span = g_platform_guard->temporary_buf_alloc(((size_t)spans.count + 1u) * sizeof(TreeSpan), owner);
    if (spans.span == NULL)
    {
        return 0;
    }
    (void)spans_found(walk, &spans);
    const int sorted = statement_sorted(spans.span, spans.count, sizeof(TreeSpan), spans_order, owner) != REDDO2D_NONE;
    if (sorted && bodied)
    {
        spans_bodies_cut(walk, &spans);
    }
    tree_spans_joined(&spans);
    const int read = sorted && tree_spans_read(names->args, &spans);
    unsigned int animation = 0u;
    for (unsigned int at = 0u; read && (at < spans.count); at += 1u)
    {
        const TreeSpan span = spans.span[at];
        while ((animation < skeleton->count.animations) && (skeleton->animations[animation].end_line < span.line))
        {
            animation += 1u;
        }
        const int inside =
            (animation < skeleton->count.animations) && (skeleton->animations[animation].line < span.line);
        names->own.text = spans.text;
        names->own.length = span.end;
        names->edit.text = spans.text;
        names->edit.length = span.end;
        walk->walked(walk->context, span, inside);
    }
    if (read)
    {
        g_platform_guard->buf_release(spans.text, owner);
    }
    g_platform_guard->buf_release(spans.span, owner);
    return read;
}

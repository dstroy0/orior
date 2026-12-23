// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_bone_parent.c: Set Parent of Spine for a bone. The bone goes under another bone and keeps its place in the
// world. What stands under its chain goes with it: its child bones, its slots and its constraints.
//
// The chain is the hierarchy, and thus each statement that names one of them takes the new chain. These are its own
// statement, the keys, the attachments, the placeholders, and the lists of the skins and the constraints. The weights
// of the vertices and the `end` of a clip name them too.
//
// A bone stands after its parent in the text. Where the new parent stands after the bone, the bone goes after it, and
// so does each child bone that stands before it.
//
// The change is one run of the text, from the first line that changes to the last
#include "edit_internal.h"

#include "cellularum_laboro/cellularum_laboro.h"

// the bytes that the new values of a bone add to its statement at most
#define PARENT_ADDS 256u

// The move. First come its arguments, the old chain of the bone with its length, and its new chain. Then come the new
// values of the bone with the bits of those that change. Its line and the line of the new parent follow.
//
// Then come the statements that go after the new parent, with their count. Then come the line on show, the byte after
// it and its number. Last come the bytes of the text that `out` has, whether a change began, and whether each chain
// fits
typedef struct
{
    const Reddo2dEditCfg *args;
    const char *from;
    size_t from_length;
    char to[REDDO2D_CHAIN_BYTES];
    Reddo2dPoseValues values;
    unsigned int changed;
    unsigned int line;
    unsigned int parent_line;
    VerbaLinea moved;
    unsigned int moved_lines;
    StatementLine statement;
    unsigned int next;
    unsigned int number;
    unsigned int put;
    int begun;
    int fits;
} BoneParentWalk;

// 1 where `name` is the chain `front` of `length` bytes, or a chain under it
static int parent_under(const char *name, const char *front, size_t length)
{
    return (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = name, .other = front, .cap = REDDO2D_CHAIN_BYTES) !=
            EMBED_FALSE) &&
           ((name[length] == '\0') || (name[length] == '.'));
}

// 1 where no thing that stays has the name `name` or a chain under it. A chain under the new name would go to the bone
static int parent_name_free(const BoneParentWalk *walk, const char *name)
{
    const Reddo2dSkeleton *const skeleton = walk->args->skeleton_read;
    const size_t length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = REDDO2D_CHAIN_BYTES});
    int vacant = 1;
    for (unsigned int at = 0u; vacant && (at < skeleton->count.bones); at += 1u)
    {
        const char *const own = skeleton->bones[at].name;
        vacant = parent_under(own, walk->from, walk->from_length) || !parent_under(own, name, length);
    }
    for (unsigned int at = 0u; vacant && (at < skeleton->count.slots); at += 1u)
    {
        const char *const own = skeleton->slots[at].name;
        vacant = parent_under(own, walk->from, walk->from_length) || !parent_under(own, name, length);
    }
    for (unsigned int at = 0u; vacant && (at < skeleton->count.constraints); at += 1u)
    {
        const char *const own = skeleton->constraints[at].name;
        vacant = parent_under(own, walk->from, walk->from_length) || !parent_under(own, name, length);
    }
    for (unsigned int at = 0u; vacant && (at < skeleton->count.skins); at += 1u)
    {
        vacant = !parent_under(skeleton->skins[at].name, name, length);
    }
    for (unsigned int at = 0u; vacant && (at < skeleton->count.events); at += 1u)
    {
        vacant = !parent_under(skeleton->events[at].name, name, length);
    }
    for (unsigned int at = 0u; vacant && (at < skeleton->count.animations); at += 1u)
    {
        vacant = !parent_under(skeleton->animations[at].name, name, length);
    }
    return vacant;
}

// The new chain of the bone. It is the last link of its old chain under the new parent, and takes a number where
// another thing has the name. 1, or 0 where it is too long
static int parent_named(BoneParentWalk *walk)
{
    const Reddo2dSkeleton *const skeleton = walk->args->skeleton_read;
    const char *const dot =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = walk->from, .cap = REDDO2D_CHAIN_BYTES, .byte = '.');
    const char *const link = (dot != NULL) ? (dot + 1) : walk->from;
    // each name of the file takes at most one of the names that the walk tries, and thus one past their count is free
    const unsigned int names = skeleton->count.bones + skeleton->count.constraints + skeleton->count.slots +
                               skeleton->count.skins + skeleton->count.events + skeleton->count.animations + 1u;
    int vacant = 0;
    int fits = 1;
    for (unsigned int number = 1u; fits && !vacant && (number <= names); number += 1u)
    {
        VerbaLinea line = mmgr_line_over(walk->to, sizeof(walk->to));
        mmgr_line_put(&line, skeleton->bones[walk->args->parent].name);
        mmgr_line_put(&line, ".");
        mmgr_line_put(&line, link);
        if (number > 1u)
        {
            mmgr_line_decimal(&line, number, 1u);
        }
        fits = mmgr_line_ok(&line) != EMBED_FALSE;
        vacant = fits && parent_name_free(walk, walk->to);
    }
    return vacant && fits;
}

// 1 where the word `word` names the bone, or a thing under it. The longest front of the name that names a thing gives
// the thing, and an event, a skin or an animation stays
static int parent_word_moves(const BoneParentWalk *walk, StatementWord word)
{
    char front[REDDO2D_CHAIN_BYTES];
    if ((statement_name_set(front, word) != REDDO2D_READ) || !parent_under(front, walk->from, walk->from_length))
    {
        return 0;
    }
    size_t length = cellul.len(&(CatenaFinitaCfg){.src = front, .cap = REDDO2D_CHAIN_BYTES - 1u});
    unsigned int code = REDDO2D_NONE;
    while ((code == REDDO2D_NONE) && (length != 0u))
    {
        front[length] = '\0';
        code = EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = walk->args->skeleton_read,
                          .name = front);
        const char *const dot = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = front, .cap = length, .byte = '.');
        length = (dot != NULL) ? (size_t)(dot - front) : 0u;
    }
    const unsigned int kind = (code != REDDO2D_NONE) ? REDDO2D_SKELETON_KIND(code) : 0u;
    return (kind == REDDO2D_SKELETON_BONE) || (kind == REDDO2D_SKELETON_SLOT) || (kind == REDDO2D_SKELETON_CONSTRAINT);
}

// The words of the line `line` that take the new chain, into `words`, and their count. `keyed` takes 1 for the chain
// of a key, which has no quotes
static unsigned int parent_words(const BoneParentWalk *walk, StatementLine line, StatementWord *words, int *keyed)
{
    static const char *const s_begins[] = {"bone",      "slot", "placeholder", "attachment", "ik",
                                           "transform", "path", "physics",     "skin",       "vertices"};
    const unsigned int kinds = (unsigned int)(sizeof(s_begins) / sizeof(s_begins[0]));
    int names = 0;
    for (unsigned int at = 0u; !names && (at < kinds); at += 1u)
    {
        names = statement_begins(line, s_begins[at]);
    }
    unsigned int taken = 0u;
    *keyed = 0;
    if (names)
    {
        const int attaches = statement_begins(line, "attachment");
        StatementWord split[REDDO2D_WORDS];
        unsigned int count = 0u;
        const int read = statement_words_split(line.text, line.length, split, &count) == REDDO2D_READ;
        // the second word of a skin is its own name. An attachment has a name of a `slot` after its key `end` alone
        for (unsigned int at = statement_begins(line, "skin") ? 2u : 1u; read && (at < count); at += 1u)
        {
            if ((!attaches || (at == 1u) || statement_word_is(split[at - 1u], "end")) &&
                parent_word_moves(walk, split[at]))
            {
                words[taken] = split[at];
                taken += 1u;
            }
        }
        return taken;
    }
    const char *const open = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line.text, .cap = line.length, .byte = '(');
    if (open != NULL)
    {
        // a key is a chain, and its values stand in brackets. The bracket lies inside the line
        const StatementWord chain = {.text = line.text, .length = (unsigned int)(open - line.text)};
        *keyed = parent_word_moves(walk, chain);
        words[0] = chain;
        taken = *keyed ? 1u : 0u;
    }
    return taken;
}

// The bytes from `from` to `end` onto `out` with the new chain in each of the `count` words at `words`
static void parent_words_put(BoneParentWalk *walk, const char *from, const char *end, const StatementWord *words,
                             unsigned int count, int keyed, VerbaLinea *out)
{
    const char *at = from;
    for (unsigned int word = 0u; word < count; word += 1u)
    {
        char name[REDDO2D_CHAIN_BYTES];
        char chain[REDDO2D_CHAIN_BYTES];
        (void)statement_name_set(name, words[word]);
        VerbaLinea made = mmgr_line_over(chain, sizeof(chain));
        mmgr_line_put(&made, walk->to);
        mmgr_line_put(&made, name + walk->from_length);
        walk->fits = walk->fits && (mmgr_line_ok(&made) != EMBED_FALSE);
        (void)mmgr_line_put_n(out, at, (size_t)(statement_word_from(from, words[word]) - at));
        if (keyed)
        {
            mmgr_line_put(out, chain);
        }
        else
        {
            statement_name_put(out, chain);
        }
        at = statement_word_end(end, words[word]);
    }
    (void)mmgr_line_put_n(out, at, (size_t)(end - at));
    mmgr_line_ch(out, '\n');
}

// The run opened at the byte `at` of the line `line`: the text since the last change goes onto `out`. The change takes
// the text up to the byte `to`, and `next` is the line there
static void parent_opened(BoneParentWalk *walk, unsigned int at, unsigned int line, unsigned int to, unsigned int next)
{
    const Reddo2dEditCfg *const args = walk->args;
    if (walk->begun)
    {
        edit_text_put(args, walk->put, at);
    }
    else
    {
        args->places_out[0] = line;
    }
    args->places_out[1] = (to < args->length) ? next : 0u;
    walk->begun = 1;
    walk->put = to;
}

// The statement of the bone onto `out`, with its new values and its new chain
static void parent_bone_put(BoneParentWalk *walk, VerbaLinea *out)
{
    const StatementLine line = walk->statement;
    const size_t room = (size_t)line.length + PARENT_ADDS;
    char *const cell = g_platform_guard->temporary_buf_alloc(room, walk->args->owner);
    if (cell == NULL)
    {
        walk->fits = 0;
        return;
    }
    VerbaLinea made = mmgr_line_over(cell, room);
    walk->fits = walk->fits &&
                 EMBED_CALL(reddo2d_edit_written, Reddo2dEditCfg, .text = line.text, .length = line.length,
                            .values_read = &walk->values, .changed = walk->changed, .out = &made) &&
                 (mmgr_line_ok(&made) != EMBED_FALSE);
    if (walk->fits)
    {
        StatementWord words[REDDO2D_WORDS];
        int keyed = 0;
        // a statement is under the bound of a line, far inside an unsigned int
        const StatementLine valued = {.text = cell, .length = (unsigned int)made.at};
        const unsigned int count = parent_words(walk, valued, words, &keyed);
        parent_words_put(walk, cell, cell + made.at, words, count, keyed, out);
    }
    g_platform_guard->buf_release(cell, walk->args->owner);
}

// The line on show with the new chain. A bone before the new parent goes to the statements that wait for the parent. A
// line that names nothing of the move stays in the text
static void parent_statement_put(BoneParentWalk *walk)
{
    const Reddo2dEditCfg *const args = walk->args;
    const StatementLine line = walk->statement;
    StatementWord words[REDDO2D_WORDS];
    int keyed = 0;
    const unsigned int count = parent_words(walk, line, words, &keyed);
    if (count == 0u)
    {
        return;
    }
    const int waits = (walk->number < walk->parent_line) && statement_begins(line, "bone");
    parent_opened(walk, line.at, walk->number, walk->next, walk->number + 1u);
    VerbaLinea *const out = waits ? &walk->moved : args->out;
    // the blanks before a statement stay with it
    const char *const front = args->text + line.at;
    (void)mmgr_line_put_n(out, front, (size_t)(line.text - front));
    walk->moved_lines += waits ? 1u : 0u;
    if (walk->number == walk->line)
    {
        parent_bone_put(walk, out);
        return;
    }
    parent_words_put(walk, line.text, line.text + line.length, words, count, keyed, out);
}

// The walk of the text, which puts each changed statement onto `out`
static void parent_walked(BoneParentWalk *walk)
{
    const Reddo2dEditCfg *const args = walk->args;
    unsigned int at = 0u;
    walk->number = 1u;
    while (at < args->length)
    {
        walk->statement = statement_line(args->text, args->length, at);
        walk->next = edit_text_next(args, &walk->statement);
        parent_statement_put(walk);
        if ((walk->number == walk->parent_line) && (walk->moved_lines != 0u))
        {
            parent_opened(walk, walk->next, walk->number + 1u, walk->next, walk->number + 1u);
            (void)mmgr_line_put_n(args->out, walk->moved.out, walk->moved.at);
        }
        at = walk->next;
        walk->number += 1u;
    }
}

int reddo2d_edit_bone_parented(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    if ((args->bone >= skeleton->count.bones) || (args->parent >= skeleton->count.bones))
    {
        return 0;
    }
    const Reddo2dBone *const bone = &skeleton->bones[args->bone];
    const Reddo2dBone *const parent = &skeleton->bones[args->parent];
    BoneParentWalk walk = {
        .args = args, .from = bone->name, .line = bone->line, .parent_line = parent->line, .fits = 1};
    walk.from_length = cellul.len(&(CatenaFinitaCfg){.src = bone->name, .cap = REDDO2D_CHAIN_BYTES});
    // a root has no parent to change, and a bone does not go under itself or a child bone of its own
    if ((bone->parent == REDDO2D_NONE) || (bone->parent == args->parent) ||
        parent_under(parent->name, walk.from, walk.from_length) || !parent_named(&walk))
    {
        return 0;
    }
    if (args->name_out != NULL)
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->name_out, .src = walk.to, .cap = REDDO2D_CHAIN_BYTES);
    }
    walk.changed = edit_bone_carried(args->poses, args->bone, args->parent, &walk.values);
    // the statements that wait are text of the file, each with a longer chain
    const size_t room = (size_t)args->length + ((size_t)skeleton->count.bones * REDDO2D_CHAIN_BYTES) + PARENT_ADDS;
    char *const cell = g_platform_guard->temporary_buf_alloc(room, args->owner);
    if (cell == NULL)
    {
        return 0;
    }
    walk.moved = mmgr_line_over(cell, room);
    parent_walked(&walk);
    const int made = walk.begun && walk.fits && (mmgr_line_ok(&walk.moved) != EMBED_FALSE);
    g_platform_guard->buf_release(cell, args->owner);
    // the bone is the first of the statements that waited, as a parent stands before its child bones
    *args->lines_out = (walk.line < walk.parent_line) ? (walk.parent_line - walk.moved_lines + 1u) : walk.line;
    return made && (mmgr_line_ok(args->out) != EMBED_FALSE);
}

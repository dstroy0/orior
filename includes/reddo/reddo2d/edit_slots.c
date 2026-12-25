// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_slots.c: the workflow of Create in Spine with selected attachments. A new bone goes under its parent, and the
// slots of the attachments go to the new bone. The bone takes the last link of the chain of the first `slot` for its
// name.
//
// The bone of a `slot` is the front of its chain, and thus each `slot` takes a new chain. Each statement that names the
// `slot` takes it too. These are its own statement, its attachments, its placeholders and its keys. The `target` of a
// path constraint and the `end` of a clip name a `slot` as well.
//
// The new bone has no transform of its own yet, and the move after this one gives it its place.
//
// Set Parent of Spine for slots is the same change with no new bone: the slots go to a bone of the skeleton.
//
//
// The change is one run of the text, from the first line that changes to the last
#include "edit_internal.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// The move: its arguments, the name of the new bone, and the new chain of each `slot`, empty for one that stays. Then
// come the line that the bone goes before, the line on show, and the byte and the line after it. Last come the bytes of
// the text that `out` has, and whether a change began
typedef struct
{
    const Reddo2dEditCfg *args;
    char bone[REDDO2D_CHAIN_BYTES];
    char (*chains)[REDDO2D_CHAIN_BYTES];
    unsigned int line;
    StatementLine statement;
    unsigned int number;
    unsigned int next;
    unsigned int put;
    int begun;
} SlotsWalk;

// 1 where the move takes the `slot` `slot`
static int slots_moved(const Reddo2dEditCfg *args, unsigned int slot)
{
    return (slot < args->skeleton_read->count.slots) &&
           (((args->vertex_picks[slot / 64u] >> (slot % 64u)) & 1ULL) != 0ULL);
}

// the last link of the chain `name`
static const char *slots_link(const char *name)
{
    const char *const dot =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES, .byte = '.');
    return (dot != NULL) ? (dot + 1) : name;
}

// the chain of the link `link` with the number `number` under `front` into `chain`. 1, or 0 where it is too long
static int slots_chain_put(const char *front, const char *link, unsigned int number, char *chain)
{
    VerbaLinea line = mmgr_line_over(chain, REDDO2D_CHAIN_BYTES);
    mmgr_line_put(&line, front);
    mmgr_line_put(&line, ".");
    mmgr_line_put(&line, link);
    if (number > 1u)
    {
        mmgr_line_decimal(&line, number, 1u);
    }
    return mmgr_line_ok(&line) != EMBED_FALSE;
}

// 1 where `name` is `front`, or a chain under it
static int slots_under(const char *name, const char *front)
{
    const size_t length = cellul.len(&(CatenaFinitaCfg){.src = front, .cap = REDDO2D_CHAIN_BYTES});
    return (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = name, .other = front, .cap = REDDO2D_CHAIN_BYTES) !=
            EMBED_FALSE) &&
           ((name[length] == '\0') || (name[length] == '.'));
}

// 1 where no bone, constraint or `slot` that stays has the name `name` or a chain under it. A chain under the name of a
// new bone would go to that bone
static int slots_name_free(const Reddo2dEditCfg *args, const char *name)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    int vacant = 1;
    for (unsigned int at = 0u; vacant && (at < skeleton->count.bones); at += 1u)
    {
        vacant = !slots_under(skeleton->bones[at].name, name);
    }
    for (unsigned int at = 0u; vacant && (at < skeleton->count.constraints); at += 1u)
    {
        vacant = !slots_under(skeleton->constraints[at].name, name);
    }
    for (unsigned int at = 0u; vacant && (at < skeleton->count.slots); at += 1u)
    {
        vacant = slots_moved(args, at) || !slots_under(skeleton->slots[at].name, name);
    }
    return vacant;
}

// 1 where no `slot` before the `slot` `slot` has its new chain in the walk
static int slots_chain_own(const SlotsWalk *walk, unsigned int slot)
{
    int own = 1;
    for (unsigned int before = 0u; own && (before < slot); before += 1u)
    {
        own = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = walk->chains[before], .other = walk->chains[slot],
                         .cap = REDDO2D_CHAIN_BYTES) == EMBED_FALSE;
    }
    return own;
}

// The name of the new bone and the new chain of each `slot` that moves. 1, or 0 where a chain is too long
static int slots_named(SlotsWalk *walk)
{
    const Reddo2dEditCfg *const args = walk->args;
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const char *const parent = skeleton->bones[args->bone].name;
    const char *const link = slots_link(skeleton->slots[args->slot].name);
    // each name of the file takes at most one of the names that the walk tries, and thus one past their count is free
    const unsigned int names = skeleton->count.bones + skeleton->count.constraints + skeleton->count.slots + 1u;
    int fits = 1;
    int vacant = 0;
    for (unsigned int number = 1u; fits && !vacant && (number <= names); number += 1u)
    {
        fits = slots_chain_put(parent, link, number, walk->bone);
        vacant = fits && slots_name_free(args, walk->bone);
    }
    for (unsigned int slot = 0u; vacant && fits && (slot < skeleton->count.slots); slot += 1u)
    {
        walk->chains[slot][0] = '\0';
        int own = !slots_moved(args, slot);
        for (unsigned int number = 1u; fits && !own && (number <= names); number += 1u)
        {
            fits = slots_chain_put(walk->bone, slots_link(skeleton->slots[slot].name), number, walk->chains[slot]);
            own = slots_chain_own(walk, slot);
        }
    }
    return vacant && fits;
}

// The new chain of each `slot` that moves to the bone of the arguments, with a number after a link that something else
// has. 1, or 0 where a chain is too long
static int slots_parent_named(SlotsWalk *walk)
{
    const Reddo2dEditCfg *const args = walk->args;
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    // each name of the file takes at most one of the names that the walk tries, and thus one past their count is free
    const unsigned int names = skeleton->count.bones + skeleton->count.constraints + skeleton->count.slots + 1u;
    int fits = 1;
    for (unsigned int slot = 0u; fits && (slot < skeleton->count.slots); slot += 1u)
    {
        walk->chains[slot][0] = '\0';
        int own = !slots_moved(args, slot);
        for (unsigned int number = 1u; fits && !own && (number <= names); number += 1u)
        {
            fits = slots_chain_put(skeleton->bones[args->bone].name, slots_link(skeleton->slots[slot].name), number,
                                   walk->chains[slot]);
            own = fits && slots_name_free(args, walk->chains[slot]) && slots_chain_own(walk, slot);
        }
        fits = fits && own;
    }
    return fits;
}

// The `slot` that moves whose chain is the longest front of `name` that names a thing. The bytes of the front go into
// `front_out`. REDDO2D_NONE where the front names another thing or none
static unsigned int slots_front(const SlotsWalk *walk, const char *name, size_t *front_out)
{
    const Reddo2dSkeleton *const skeleton = walk->args->skeleton_read;
    char front[REDDO2D_CHAIN_BYTES];
    size_t length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = REDDO2D_CHAIN_BYTES - 1u});
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = front, .src = name, .bytes = length);
    unsigned int code = REDDO2D_NONE;
    while ((code == REDDO2D_NONE) && (length != 0u))
    {
        front[length] = '\0';
        *front_out = length;
        code = EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = front);
        const char *const dot = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = front, .cap = length, .byte = '.');
        length = (dot != NULL) ? (size_t)(dot - front) : 0u;
    }
    const int slot = (code != REDDO2D_NONE) && (REDDO2D_SKELETON_KIND(code) == REDDO2D_SKELETON_SLOT);
    const unsigned int at = slot ? REDDO2D_SKELETON_INDEX(code) : REDDO2D_NONE;
    return ((at != REDDO2D_NONE) && slots_moved(walk->args, at)) ? at : REDDO2D_NONE;
}

// The run opened at the byte `at` of the line `line`: the text since the last change goes onto `out`. The change takes
// the text up to the byte `to`, and `next` is the line there
static void slots_opened(SlotsWalk *walk, unsigned int at, unsigned int line, unsigned int to, unsigned int next)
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

// The word `word` of the line on show with the new chain of its `slot`, from the text at `from` on. A word of a key
// takes no quotes. The answer is the text after the word, or `from` where the word names no `slot` that moves
static const char *slots_word_put(SlotsWalk *walk, StatementWord word, const char *from, int quotes)
{
    const StatementLine *const line = &walk->statement;
    VerbaLinea *const out = walk->args->out;
    char name[REDDO2D_CHAIN_BYTES];
    size_t front = 0u;
    const unsigned int slot =
        (statement_name_set(name, word) == REDDO2D_READ) ? slots_front(walk, name, &front) : REDDO2D_NONE;
    if (slot == REDDO2D_NONE)
    {
        return from;
    }
    if (from == (walk->args->text + line->at))
    {
        // the first word that changes opens the change of its line
        slots_opened(walk, line->at, walk->number, walk->next, walk->number + 1u);
    }
    char chain[2u * REDDO2D_CHAIN_BYTES];
    VerbaLinea made = mmgr_line_over(chain, sizeof(chain));
    mmgr_line_put(&made, walk->chains[slot]);
    mmgr_line_put(&made, name + front);
    (void)mmgr_line_put_n(out, from, (size_t)(statement_word_from(line->text, word) - from));
    if (quotes)
    {
        statement_name_put(out, chain);
    }
    else
    {
        mmgr_line_put(out, chain);
    }
    return statement_word_end(line->text + line->length, word);
}

// The line on show with the new chain of each `slot` in it. A line that names no `slot` that moves stays in the text
static void slots_statement_put(SlotsWalk *walk)
{
    const Reddo2dEditCfg *const args = walk->args;
    const StatementLine line = walk->statement;
    const char *const front = args->text + line.at;
    const char *from = front;
    const char *const open = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line.text, .cap = line.length, .byte = '(');
    const int attaches = statement_begins(line, "attachment");
    const int constrains = statement_begins(line, "path");
    if (attaches || constrains || statement_begins(line, "slot") || statement_begins(line, "placeholder"))
    {
        StatementWord words[REDDO2D_WORDS];
        unsigned int count = 0u;
        const int split = statement_words_split(line.text, line.length, words, &count) == REDDO2D_READ;
        from = (split && !constrains && (count > 1u)) ? slots_word_put(walk, words[1], from, 1) : from;
        // the keys of an attachment stand after its type in pairs. A constraint has its bones among its keys, and a
        // bone is no `slot`
        const char *const key = attaches ? "end" : "target";
        const unsigned int step = attaches ? 2u : 1u;
        const int keyed = split && (attaches || constrains);
        for (unsigned int at = attaches ? 3u : 2u; keyed && ((at + 1u) < count); at += step)
        {
            from = statement_word_is(words[at], key) ? slots_word_put(walk, words[at + 1u], from, 1) : from;
        }
    }
    else if (open != NULL)
    {
        // a key is a chain, and its values stand in brackets. The bracket lies inside the line
        const StatementWord chain = {.text = line.text, .length = (unsigned int)(open - line.text)};
        from = slots_word_put(walk, chain, from, 0);
    }
    if (from != front)
    {
        (void)mmgr_line_put_n(args->out, from, (size_t)((line.text + line.length) - from));
        mmgr_line_ch(args->out, '\n');
    }
}

// The new bone onto `out`, before the text at the byte `at`
static void slots_bone_put(SlotsWalk *walk, unsigned int at)
{
    const Reddo2dEditCfg *const args = walk->args;
    slots_opened(walk, at, walk->line, at, walk->line);
    *args->lines_out = walk->line;
    mmgr_line_put(args->out, "bone ");
    statement_name_put(args->out, walk->bone);
    mmgr_line_put(args->out, " x 0 y 0\n");
}

// The walk of the text, which puts the new bone and each changed statement onto `out`
static void slots_walked(SlotsWalk *walk)
{
    const Reddo2dEditCfg *const args = walk->args;
    unsigned int at = 0u;
    walk->number = 1u;
    while (at < args->length)
    {
        if (walk->number == walk->line)
        {
            slots_bone_put(walk, at);
        }
        walk->statement = statement_line(args->text, args->length, at);
        walk->next = edit_text_next(args, &walk->statement);
        slots_statement_put(walk);
        at = walk->next;
        walk->number += 1u;
    }
    if (walk->number == walk->line)
    {
        // the last bone ends the text
        slots_bone_put(walk, at);
    }
}

int reddo2d_edit_bone_slots_parented(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    if (args->bone >= skeleton->count.bones)
    {
        return 0;
    }
    // a `slot` that the bone has already keeps its chain
    unsigned long long picks[REDDO2D_SLOTS / 64u] = {0ULL};
    unsigned int count = 0u;
    for (unsigned int slot = 0u; slot < skeleton->count.slots; slot += 1u)
    {
        const int moves = slots_moved(args, slot) && (skeleton->slots[slot].bone != args->bone);
        picks[slot / 64u] |= (moves ? 1ULL : 0ULL) << (slot % 64u);
        count += moves ? 1u : 0u;
    }
    Reddo2dEditCfg own = *args;
    own.vertex_picks = picks;
    // the lines of a text count from 1, and thus the walk puts no bone
    SlotsWalk walk = {.args = &own, .line = 0u};
    walk.chains = (count != 0u) ? g_platform_guard->temporary_buf_alloc(
                                      (unsigned long long)REDDO2D_SLOTS * REDDO2D_CHAIN_BYTES, args->owner)
                                : NULL;
    if (walk.chains == NULL)
    {
        return 0;
    }
    const int named = slots_parent_named(&walk);
    if (named)
    {
        slots_walked(&walk);
    }
    g_platform_guard->buf_release(walk.chains, args->owner);
    return named && walk.begun && (mmgr_line_ok(args->out) != EMBED_FALSE);
}

int reddo2d_edit_bone_slotted(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    if ((skeleton->count.bones >= REDDO2D_BONES) || (args->bone >= skeleton->count.bones) ||
        !slots_moved(args, args->slot))
    {
        return 0;
    }
    SlotsWalk walk = {.args = args, .line = edit_bone_line(skeleton, args->bone)};
    walk.chains =
        g_platform_guard->temporary_buf_alloc((unsigned long long)REDDO2D_SLOTS * REDDO2D_CHAIN_BYTES, args->owner);
    if (walk.chains == NULL)
    {
        return 0;
    }
    const int named = slots_named(&walk);
    if (named)
    {
        slots_walked(&walk);
    }
    g_platform_guard->buf_release(walk.chains, args->owner);
    return named && walk.begun && (mmgr_line_ok(args->out) != EMBED_FALSE);
}

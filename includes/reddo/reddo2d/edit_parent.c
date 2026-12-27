// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_parent.c: Set Parent of Spine for an attachment and a skin placeholder. The attachment moves to the end of the
// block of the skin, under the name of the placeholder. An image keeps its own name in `path`. The attachment that the
// skin had for the placeholder goes, with its deform keys.
//
// What names the attachment moves with it: its deform keys, and each linked mesh of it. A mesh and its linked meshes
// share one `slot`. Thus the move of one of them to another `slot` moves each of them, with its name and its skin kept.
//
// In the same `slot`, the
// attachment of the setup pose and the attachment keys take the name of the placeholder too. They keep the old name
// where another skin or a `placeholder` statement still has it.
//
// The change is one run of the text, as that of Duplicate is (edit_duplicate.c)
#include "edit_internal.h"

#include "cellularum_laboro/cellularum_laboro.h"

// The kinds of a change. An attachment goes from its place. The `slot` statement, a linked mesh, a deform key and an
// attachment key take the new name. A deform key of the attachment that goes is the next kind. Last comes a mesh that
// follows a linked mesh of it to the new `slot`
#define PARENT_CUT 0u
#define PARENT_SLOT 1u
#define PARENT_LINKED 2u
#define PARENT_DEFORM 3u
#define PARENT_SHOWN 4u
#define PARENT_GONE 5u
#define PARENT_FOLLOWS 6u

// A change: its line in the text, its kind, and the place of its key. The place of the attachment that a statement
// belongs to follows
typedef struct
{
    unsigned int line;
    unsigned int kind;
    unsigned int place;
    unsigned int attachment;
} ParentChange;

// The move as the walk of the text makes it. First come its arguments, and the place of the attachment that goes,
// REDDO2D_NONE for none. Then come whether the names in the `slot` change, and the changes by their lines.
//
// The first walk of the text finds the bytes of the attachment, and the byte of the one that goes. It ends at the `end`
// of the skin, which comes after the one that goes. Then come the byte past the text that `out` has, whether a first
// change came, and the lines that went before the line on show. Last are the piece of the change on show, and whether
// each piece before it had room
typedef struct
{
    const Reddo2dEditCfg *args;
    unsigned int old;
    int renames;
    const ParentChange *changes;
    unsigned int count;
    unsigned int source_at;
    unsigned int source_end;
    unsigned int old_at;
    unsigned int skin_end;
    unsigned int put;
    int begun;
    unsigned int gone;
    Reddo2dSkeletonPiece piece;
    int fits;
} ParentWalk;

static int parent_change_order(const void *left, const void *right)
{
    const unsigned int one = ((const ParentChange *)left)->line;
    const unsigned int other = ((const ParentChange *)right)->line;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// 1 where the names `one` and `other` are the same, each of REDDO2D_CHAIN_BYTES
static int parent_same(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .other = other, .cap = REDDO2D_CHAIN_BYTES) !=
           EMBED_FALSE;
}

// The change `change` put at the place `count` of `changes`, where `changes` is not NULL and `held` is 1. The answer is
// the count after it
static unsigned int parent_change_put(ParentChange *changes, unsigned int count, int held, ParentChange change)
{
    if (held && (changes != NULL))
    {
        changes[count] = change;
    }
    return count + (unsigned int)(held != 0);
}

// the mesh that the attachment `at` takes its vertices from: its parent for a linked mesh, else itself
static unsigned int parent_mesh(const Reddo2dSkeleton *skeleton, unsigned int at)
{
    const Reddo2dAttachment *const one = &skeleton->attachments[at];
    return (one->type == REDDO2D_ATTACHMENT_LINKEDMESH) ? one->parent : at;
}

// 1 where the attachment `at` is not the attachment of the move, and goes to the new `slot` with it
static int parent_follows(const Reddo2dEditCfg *args, unsigned int at)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    return (at != args->attachment) && (skeleton->attachments[args->attachment].slot != args->slot) &&
           (parent_mesh(skeleton, at) == parent_mesh(skeleton, args->attachment));
}

// The changes of the walk put at `changes` where it is not NULL. The answer is their count
static unsigned int parent_changes_put(const ParentWalk *walk, ParentChange *changes)
{
    const Reddo2dEditCfg *const args = walk->args;
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dAttachment *const source = &skeleton->attachments[args->attachment];
    const Reddo2dAttachment *const old = (walk->old != REDDO2D_NONE) ? &skeleton->attachments[walk->old] : NULL;
    const Reddo2dSlot *const slot = &skeleton->slots[source->slot];
    unsigned int count = parent_change_put(changes, 0u, 1, (ParentChange){source->line, PARENT_CUT, 0u, 0u});
    count = parent_change_put(changes, count, old != NULL,
                              (ParentChange){(old != NULL) ? old->line : 0u, PARENT_CUT, 0u, 0u});
    count = parent_change_put(changes, count, walk->renames && parent_same(slot->attachment, source->name),
                              (ParentChange){slot->line, PARENT_SLOT, 0u, 0u});
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        const Reddo2dAttachment *const one = &skeleton->attachments[at];
        // a linked mesh in the place that the attachment takes goes, and takes no new name
        const int linked = (one->type == REDDO2D_ATTACHMENT_LINKEDMESH) && (one->parent == args->attachment);
        count = parent_change_put(changes, count, (at != walk->old) && (linked || parent_follows(args, at)),
                                  (ParentChange){one->line, linked ? PARENT_LINKED : PARENT_FOLLOWS, 0u, at});
    }
    for (unsigned int at = 0u; at < skeleton->count.keys; at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[at];
        const int shown = walk->renames && (key->timeline == REDDO2D_TIMELINE_ATTACHMENT) &&
                          (REDDO2D_SKELETON_INDEX(key->target) == source->slot) && parent_same(key->name, source->name);
        unsigned int moved = args->attachment;
        for (unsigned int each = 0u; each < skeleton->count.attachments; each += 1u)
        {
            const int follows = parent_follows(args, each) && edit_key_attached(key, &skeleton->attachments[each]);
            moved = follows ? each : moved;
        }
        const int moves = edit_key_attached(key, &skeleton->attachments[moved]);
        const int goes = (old != NULL) && edit_key_attached(key, old);
        const unsigned int kind = moves ? PARENT_DEFORM : (goes ? PARENT_GONE : PARENT_SHOWN);
        count = parent_change_put(changes, count, shown || moves || goes, (ParentChange){key->line, kind, at, moved});
    }
    return count;
}

// the change at the line `line`, from a binary search, or NULL where the line has none
static const ParentChange *parent_change_found(const ParentWalk *walk, unsigned int line)
{
    unsigned int low = 0u;
    unsigned int high = walk->count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) >> 1u);
        const int below = walk->changes[middle].line < line;
        low = below ? (middle + 1u) : low;
        high = below ? high : middle;
    }
    return ((low < walk->count) && (walk->changes[low].line == line)) ? &walk->changes[low] : NULL;
}

// The first walk of the text. It finds the bytes of the attachment, and the line of the `end` of the skin. 1, or 0
// where the text has not both
static int parent_places_found(ParentWalk *walk)
{
    const Reddo2dEditCfg *const args = walk->args;
    const unsigned int source = args->skeleton_read->attachments[args->attachment].line;
    const unsigned int skin = args->skeleton_read->skins[args->skin].line;
    const unsigned int old =
        (walk->old != REDDO2D_NONE) ? args->skeleton_read->attachments[walk->old].line : REDDO2D_NONE;
    unsigned int at = 0u;
    unsigned int number = 1u;
    while ((at < args->length) && ((walk->skin_end == 0u) || (walk->source_end == 0u)))
    {
        const StatementLine line = statement_line(args->text, args->length, at);
        unsigned int lines = 1u;
        unsigned int next = edit_text_next(args, &line);
        walk->old_at = (number == old) ? at : walk->old_at;
        if (number == source)
        {
            next = edit_attachment_end(args, at, &lines);
            walk->source_at = at;
            walk->source_end = next;
        }
        else if ((number > skin) && (walk->skin_end == 0u))
        {
            // the walk jumps over each attachment of the skin, and so the first `end` past them ends the skin
            next = statement_begins(line, "attachment") ? edit_attachment_end(args, at, &lines) : next;
            walk->skin_end = statement_begins(line, "end") ? number : 0u;
        }
        at = next;
        number += lines;
    }
    return (walk->skin_end != 0u) && (walk->source_end != 0u);
}

// The piece on show ended at the end of `out` and put after those of the arguments
static void parent_piece_ended(ParentWalk *walk)
{
    const Reddo2dEditCfg *const args = walk->args;
    walk->piece.bytes = statement_put_bytes(args->out) - walk->piece.from;
    walk->fits = walk->fits && ((args->pieces_out == NULL) || platform_array_appended(args->pieces_out, &walk->piece));
}

// The change of the text from the byte `at` to the byte `to`. The lines there are `line` and `next`. The first change
// begins the run, and each other change takes the text since the change before it. The lines that the caller gives
// alone have no text between them
static void parent_opened(ParentWalk *walk, unsigned int at, unsigned int line, unsigned int to, unsigned int next)
{
    const Reddo2dEditCfg *const args = walk->args;
    if (walk->begun)
    {
        parent_piece_ended(walk);
        edit_text_put(args, (args->lines != NULL) ? at : walk->put, at);
    }
    else
    {
        args->places_out[0] = line;
    }
    args->places_out[1] = ((args->lines != NULL) || (to < args->length)) ? next : 0u;
    walk->begun = 1;
    walk->put = to;
    walk->piece = (Reddo2dSkeletonPiece){.line = line, .out = next - line, .from = statement_put_bytes(args->out)};
}

// The keys of the statement of `count` words at `words` in the line `line` put onto `out`, each with a blank before it.
// With `transform` at 1 they are the keys of a transform alone, else each other key
static void parent_transform_put(const Reddo2dEditCfg *args, const StatementLine *line, const StatementWord *words,
                                 unsigned int count, int transform)
{
    static const char *const s_transform[5] = {"x", "y", "rotation", "scaleX", "scaleY"};
    const char *const end = line->text + line->length;
    for (unsigned int at = 3u; (at + 1u) < count; at += 2u)
    {
        int held = 0;
        for (unsigned int key = 0u; !held && (key < 5u); key += 1u)
        {
            held = statement_word_is(words[at], s_transform[key]);
        }
        if (held == transform)
        {
            mmgr_line_ch(args->out, ' ');
            (void)mmgr_line_put_n(args->out, words[at].text,
                                  (size_t)(statement_word_end(end, words[at + 1u]) - words[at].text));
        }
    }
}

// The type and the keys of the region in the line `line`, with the transform of the region that goes in place of its
// own
static void parent_region_put(const ParentWalk *walk, const StatementLine *line, const StatementWord *words,
                              unsigned int count)
{
    const Reddo2dEditCfg *const args = walk->args;
    const StatementLine old = statement_line(args->text, args->length, walk->old_at);
    StatementWord old_words[REDDO2D_WORDS];
    unsigned int old_count = 0u;
    // the read took each statement of the text, and so its words split
    (void)statement_words_split(old.text, old.length, old_words, &old_count);
    (void)mmgr_line_put_n(args->out, words[2].text, words[2].length);
    parent_transform_put(args, line, words, count, 0);
    parent_transform_put(args, &old, old_words, old_count, 1);
}

// The chain of the attachment `name` of the new `slot` into `chain`, REDDO2D_CHAIN_BYTES. 1, or 0 where it is too long
static int parent_chain_put(const Reddo2dEditCfg *args, const char *name, char *chain)
{
    VerbaLinea named = mmgr_line_over(chain, REDDO2D_CHAIN_BYTES);
    mmgr_line_put(&named, args->skeleton_read->slots[args->slot].name);
    mmgr_line_put(&named, ".");
    mmgr_line_put(&named, name);
    return mmgr_line_ok(&named) != EMBED_FALSE;
}

// The attachment at its new place: its statement with the chain of the placeholder, and its body. An image that gives
// no `path` takes its old name there. 1, or 0 where the new chain is too long
static int parent_block_put(const ParentWalk *walk)
{
    const Reddo2dEditCfg *const args = walk->args;
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dAttachment *const source = &skeleton->attachments[args->attachment];
    char chain[REDDO2D_CHAIN_BYTES];
    const int named = parent_chain_put(args, args->value_word, chain);
    const StatementLine line = statement_line(args->text, args->length, walk->source_at);
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    if (!named || (statement_words_split(line.text, line.length, words, &count) != REDDO2D_READ) || (count < 3u))
    {
        return 0;
    }
    int pathed = 0;
    for (unsigned int at = 3u; (at + 1u) < count; at += 2u)
    {
        pathed = pathed || statement_word_is(words[at], "path");
    }
    // a region of shapes has no image
    const int imaged = ((source->type == REDDO2D_ATTACHMENT_REGION) && (source->shapes == 0u)) ||
                       (source->type == REDDO2D_ATTACHMENT_MESH) || (source->type == REDDO2D_ATTACHMENT_LINKEDMESH);
    const char *const front = args->text + line.at;
    (void)mmgr_line_put_n(args->out, front, (size_t)(line.text - front));
    mmgr_line_put(args->out, "attachment ");
    statement_name_put(args->out, chain);
    mmgr_line_ch(args->out, ' ');
    const int transforms = ((args->options & REDDO2D_PARENT_TRANSFORM) != 0u) && (walk->old != REDDO2D_NONE) &&
                           (source->type == REDDO2D_ATTACHMENT_REGION) &&
                           (skeleton->attachments[walk->old].type == REDDO2D_ATTACHMENT_REGION);
    if (transforms)
    {
        parent_region_put(walk, &line, words, count);
    }
    else
    {
        (void)mmgr_line_put_n(args->out, words[2].text, (size_t)((line.text + line.length) - words[2].text));
    }
    if (imaged && !pathed && !parent_same(source->path, args->value_word))
    {
        mmgr_line_put(args->out, " path ");
        statement_name_put(args->out, source->path);
    }
    mmgr_line_ch(args->out, '\n');
    edit_text_put(args, edit_text_next(args, &line), walk->source_end);
    return 1;
}

// The statement `line` from the byte `from` of it, with the value of its key `key` changed to `name`. A statement
// without the key takes both at its end. The keys start at the word `first`. A `second` key that is not NULL takes
// `other` in the same way
static void parent_keys_put(const ParentWalk *walk, const StatementLine *line, const char *from, unsigned int first,
                            const char *key, const char *name, const char *second, const char *other)
{
    const Reddo2dEditCfg *const args = walk->args;
    VerbaLinea *const out = args->out;
    const char *const end = line->text + line->length;
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    // the read took each statement of the text, and so its words split
    (void)statement_words_split(line->text, line->length, words, &count);
    int put = 0;
    int put_second = second == NULL;
    for (unsigned int at = first; (at + 1u) < count; at += 2u)
    {
        const int one = statement_word_is(words[at], key);
        const int two = (second != NULL) && statement_word_is(words[at], second);
        if (one || two)
        {
            (void)mmgr_line_put_n(out, from, (size_t)(statement_word_from(line->text, words[at + 1u]) - from));
            statement_name_put(out, one ? name : other);
            from = statement_word_end(end, words[at + 1u]);
        }
        put = put || one;
        put_second = put_second || two;
    }
    (void)mmgr_line_put_n(out, from, (size_t)(end - from));
    const int left[2] = {!put, !put_second};
    const char *const keys[2] = {key, second};
    const char *const names[2] = {name, other};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        if (left[at])
        {
            mmgr_line_ch(out, ' ');
            mmgr_line_put(out, keys[at]);
            mmgr_line_ch(out, ' ');
            statement_name_put(out, names[at]);
        }
    }
    mmgr_line_ch(out, '\n');
}

// The statement `line` of the attachment of `change`, a linked mesh of the attachment of the move or a mesh that
// follows it. It takes its chain in the new `slot`, and a linked mesh takes the new name and skin of its parent. 1, or
// 0 where the new chain is too long
static int parent_follower_put(const ParentWalk *walk, const StatementLine *line, const ParentChange *change)
{
    const Reddo2dEditCfg *const args = walk->args;
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const char *from = args->text + line->at;
    if (parent_follows(args, change->attachment))
    {
        char chain[REDDO2D_CHAIN_BYTES];
        StatementWord words[REDDO2D_WORDS];
        unsigned int count = 0u;
        if (!parent_chain_put(args, skeleton->attachments[change->attachment].name, chain) ||
            (statement_words_split(line->text, line->length, words, &count) != REDDO2D_READ) || (count < 3u))
        {
            return 0;
        }
        (void)mmgr_line_put_n(args->out, from, (size_t)(statement_word_from(line->text, words[1]) - from));
        statement_name_put(args->out, chain);
        from = statement_word_end(line->text + line->length, words[1]);
    }
    if (change->kind == PARENT_LINKED)
    {
        parent_keys_put(walk, line, from, 3u, "parent", args->value_word, "skin", skeleton->skins[args->skin].name);
        return 1;
    }
    (void)mmgr_line_put_n(args->out, from, (size_t)((line->text + line->length) - from));
    mmgr_line_ch(args->out, '\n');
    return 1;
}

// The statement `line` of the key of `change` with the new name of its attachment in its brackets. A deform key and
// a sequence key name their new `slot` and their skin too. 1, or 0 where the statement has no brackets
static int parent_key_put(const ParentWalk *walk, const StatementLine *line, const ParentChange *change)
{
    const Reddo2dEditCfg *const args = walk->args;
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    VerbaLinea *const out = args->out;
    const char *const close =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = line->text, .cap = line->length, .byte = ')');
    const char *const open =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line->text, .cap = line->length, .byte = '(');
    if ((open == NULL) || (close == NULL))
    {
        return 0;
    }
    const Reddo2dKey *const key = &skeleton->keys[change->place];
    const Reddo2dAttachment *const own = &skeleton->attachments[change->attachment];
    const int follows = change->attachment != args->attachment;
    const int attached = REDDO2D_TIMELINE_ATTACHED(key->timeline);
    const int stays = REDDO2D_SKELETON_INDEX(key->target) == args->slot;
    const char *const front = args->text + line->at;
    (void)mmgr_line_put_n(out, front, (size_t)((stays ? open : line->text) - front));
    if (!stays)
    {
        mmgr_line_put(out, skeleton->slots[args->slot].name);
        mmgr_line_ch(out, '.');
        mmgr_line_put(out, EMBED_CALL(reddo2d_skeleton.timeline, Reddo2dSkeletonCfg, .timeline = key->timeline));
    }
    mmgr_line_ch(out, '(');
    statement_name_put(out, follows ? own->name : args->value_word);
    if (attached)
    {
        mmgr_line_put(out, " skin ");
        statement_name_put(out, skeleton->skins[follows ? own->skin : args->skin].name);
    }
    if (attached)
    {
        edit_key_words_put(out, key);
    }
    (void)mmgr_line_put_n(out, close, (size_t)((line->text + line->length) - close));
    mmgr_line_ch(out, '\n');
    return 1;
}

// The attachment at its new place, before the line `number` at the byte `at`. 1, or 0 where its statement does not go
static int parent_placed(ParentWalk *walk, unsigned int at, unsigned int number)
{
    parent_opened(walk, at, number, at, number);
    *walk->args->lines_out = number - walk->gone;
    return parent_block_put(walk);
}

// The change `change` at the byte `at` of its line. The byte after its lines goes into `next_out`, and their count is
// `lines`. 1, or 0 where its statement does not go
static int parent_change_written(ParentWalk *walk, const ParentChange *change, unsigned int at, unsigned int *next_out,
                                 unsigned int *lines)
{
    const Reddo2dEditCfg *const args = walk->args;
    const StatementLine line = statement_line(args->text, args->length, at);
    const int cut = change->kind == PARENT_CUT;
    const int goes = change->kind == PARENT_GONE;
    *lines = 1u;
    *next_out = cut ? edit_attachment_end(args, at, lines)
                    : (goes ? edit_key_end(args, at, lines) : edit_text_next(args, &line));
    walk->gone += (cut || goes) ? *lines : 0u;
    parent_opened(walk, at, change->line, *next_out, change->line + *lines);
    switch (change->kind)
    {
    case PARENT_SLOT:
        parent_keys_put(walk, &line, args->text + line.at, 2u, "attachment", args->value_word, NULL, NULL);
        return 1;
    case PARENT_LINKED:
    case PARENT_FOLLOWS:
        return parent_follower_put(walk, &line, change);
    case PARENT_DEFORM:
    case PARENT_SHOWN:
        return parent_key_put(walk, &line, change);
    default:
        return 1;
    }
}

// The second walk of the text, which puts each change onto `out`. 1, or 0 where a statement does not go
static int parent_walked(ParentWalk *walk)
{
    const Reddo2dEditCfg *const args = walk->args;
    unsigned int at = 0u;
    unsigned int number = 1u;
    int fits = 1;
    while (fits && (at < args->length))
    {
        fits = (number != walk->skin_end) || parent_placed(walk, at, number);
        const ParentChange *const change = parent_change_found(walk, number);
        const StatementLine line = statement_line(args->text, args->length, at);
        unsigned int lines = 1u;
        unsigned int next = edit_text_next(args, &line);
        fits = fits && ((change == NULL) || parent_change_written(walk, change, at, &next, &lines));
        at = next;
        number += lines;
    }
    return fits;
}

// The same from the lines that the caller gives. The records name the lines of each change, and the `end` of the skin.
// 0 too where a line does not read or the pool has no cell
static int parent_spans_walked(ParentWalk *walk)
{
    const Reddo2dEditCfg *const args = walk->args;
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dAttachment *const source = &skeleton->attachments[args->attachment];
    TreeSpans spans = {.span =
                           g_platform_guard->temporary_buf_alloc((size_t)walk->count * sizeof(TreeSpan), args->owner),
                       .count = walk->count};
    if (spans.span == NULL)
    {
        return 0;
    }
    unsigned int animation = 0u;
    for (unsigned int each = 0u; each < walk->count; each += 1u)
    {
        const ParentChange *const change = &walk->changes[each];
        while ((animation < skeleton->count.animations) && (skeleton->animations[animation].end_line < change->line))
        {
            animation += 1u;
        }
        unsigned int last = change->line;
        last = (change->kind == PARENT_GONE) ? (skeleton->animations[animation].end_line - 1u) : last;
        last = (change->kind == PARENT_CUT)
                   ? ((change->line == source->line) ? source->end_line : skeleton->attachments[walk->old].end_line)
                   : last;
        spans.span[each] = (TreeSpan){.line = change->line, .last = last};
    }
    tree_spans_cut(skeleton, &spans, NULL);
    const int read = tree_spans_read(args, &spans);
    Reddo2dEditCfg own = *args;
    own.text = spans.text;
    walk->args = &own;
    walk->skin_end = skeleton->skins[args->skin].end_line;
    for (unsigned int each = 0u; read && (each < walk->count); each += 1u)
    {
        const unsigned int line = spans.span[each].line;
        walk->source_at = (line == source->line) ? spans.span[each].at : walk->source_at;
        walk->source_end = (line == source->line) ? spans.span[each].end : walk->source_end;
        const int old = (walk->old != REDDO2D_NONE) && (line == skeleton->attachments[walk->old].line);
        walk->old_at = old ? spans.span[each].at : walk->old_at;
    }
    int fits = read;
    int placed = 0;
    const unsigned int whole = read ? spans.span[walk->count - 1u].end : 0u;
    for (unsigned int each = 0u; fits && (each <= walk->count); each += 1u)
    {
        const int ends = each == walk->count;
        // the attachment comes from another span than that of the change
        own.length = whole;
        if (!placed && (ends || (walk->changes[each].line >= walk->skin_end)))
        {
            fits = parent_placed(walk, 0u, walk->skin_end);
            placed = 1;
        }
        unsigned int lines = 1u;
        unsigned int next = 0u;
        own.length = ends ? whole : spans.span[each].end;
        fits = fits && (ends || parent_change_written(walk, &walk->changes[each], spans.span[each].at, &next, &lines));
    }
    walk->args = args;
    if (read)
    {
        g_platform_guard->buf_release(spans.text, args->owner);
    }
    g_platform_guard->buf_release(spans.span, args->owner);
    return fits;
}

// 1 where the move can go. The attachment is not at its new place. No linked mesh has the attachment that goes as its
// parent. A mesh that goes to another `slot` with the attachment finds its name free there, in its own skin
static int parent_allowed(const ParentWalk *walk)
{
    const Reddo2dEditCfg *const args = walk->args;
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dAttachment *const source = &skeleton->attachments[args->attachment];
    int allowed = (walk->old != args->attachment) && (source->skin != REDDO2D_NONE);
    for (unsigned int at = 0u; allowed && (at < skeleton->count.attachments); at += 1u)
    {
        const Reddo2dAttachment *const one = &skeleton->attachments[at];
        const int orphan =
            (one->type == REDDO2D_ATTACHMENT_LINKEDMESH) && (walk->old != REDDO2D_NONE) && (one->parent == walk->old);
        allowed = !orphan;
        if (allowed && parent_follows(args, at))
        {
            const int taken = EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                         .name = one->name, .skin = one->skin, .slot = args->slot) != REDDO2D_NONE;
            const int same = (one->skin == args->skin) && parent_same(one->name, args->value_word);
            allowed = !taken && !same;
        }
    }
    return allowed;
}

int reddo2d_edit_attachment_parented(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    if ((args->attachment >= skeleton->count.attachments) || (args->skin >= skeleton->count.skins) ||
        (args->slot >= skeleton->count.slots) || (args->value_word[0] == '\0'))
    {
        return 0;
    }
    const Reddo2dAttachment *const source = &skeleton->attachments[args->attachment];
    ParentWalk walk = {.args = args, .fits = 1};
    walk.old = EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                          .name = args->value_word, .skin = args->skin, .slot = args->slot);
    walk.renames = (source->slot == args->slot) && !parent_same(source->name, args->value_word);
    for (unsigned int at = 0u; walk.renames && (at < skeleton->count.attachments); at += 1u)
    {
        const Reddo2dAttachment *const one = &skeleton->attachments[at];
        walk.renames = (at == args->attachment) || (one->slot != source->slot) || !parent_same(one->name, source->name);
    }
    if (!parent_allowed(&walk) || ((args->lines == NULL) && !parent_places_found(&walk)))
    {
        return 0;
    }
    walk.count = parent_changes_put(&walk, NULL);
    // the attachment itself is one change, and so the count is 1 at least
    ParentChange *const changes = (ParentChange *)g_platform_guard->temporary_buf_alloc(
        (unsigned long long)walk.count * sizeof(ParentChange), args->owner);
    if (changes == NULL)
    {
        return 0;
    }
    (void)parent_changes_put(&walk, changes);
    walk.changes = changes;
    const int sorted =
        statement_sorted(changes, walk.count, sizeof(ParentChange), parent_change_order, args->owner) != REDDO2D_NONE;
    int made = sorted && ((args->lines != NULL) ? parent_spans_walked(&walk) : parent_walked(&walk));
    if (made)
    {
        parent_piece_ended(&walk);
        made = walk.fits && (mmgr_line_ok(args->out) != EMBED_FALSE);
    }
    g_platform_guard->buf_release(changes, args->owner);
    return made;
}

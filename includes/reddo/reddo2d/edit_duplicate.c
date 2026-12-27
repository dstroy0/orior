// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_duplicate.c: Duplicate of Spine for a skin. The new skin has each attachment, bone and constraint of the source.
// It takes the name of the source and the first number from 2 that no other thing has. A number at the end of the name
// of the source gives way to the new one. The block goes where New Skin puts one (edit_skin.c).
//
// The options are those of Spine. With Linked meshes, each mesh of the source gives a linked mesh of that mesh. Inherit
// deform makes the linked meshes move with the deform keys of their parents. Duplicate keys gives each deform key of
// the source a copy that names the new skin, after the key. A linked mesh that inherits takes no copies. Rename
// attachments puts the name of the new skin and a slash before the image of each attachment.
//
// A drop of a skin on another one is the same copy. Its attachments go before the `end` of that skin, and one that the
// skin has already stays out, with its keys.
//
// The change is one run of the text. It goes from the first place where the text changes to the last one, and so one
// write of the caller puts all of it
#include "edit_internal.h"
#include "skeleton_internal.h"
#include "skeleton_line.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the digits at the end of the name of a source
#define DUPLICATE_DIGITS "0123456789"

// An attachment of the source, or a deform key that takes a copy. First comes its line in the text, then whether it is
// a key, then the place of its record
typedef struct
{
    unsigned int line;
    unsigned int keyed;
    unsigned int place;
} DuplicateLine;

// A duplicate as the walk of the text makes it. It holds its arguments and the skin that takes a
// drop, REDDO2D_NONE for a new skin. The name of that skin and the records by their lines follow. Then comes the byte
// past the text that `out` has, and whether a first change came. Last come the lines that the changes put before the
// line on show, and the byte of the statement of the source. The piece of the change on show follows, and whether each
// piece before it had room
typedef struct
{
    const Reddo2dEditCfg *args;
    unsigned int into;
    char name[REDDO2D_CHAIN_BYTES];
    const DuplicateLine *lines;
    unsigned int count;
    unsigned int put;
    int begun;
    unsigned int added;
    unsigned int source_at;
    Reddo2dSkeletonPiece piece;
    int fits;
} DuplicateWalk;

static int duplicate_line_order(const void *left, const void *right)
{
    const unsigned int one = ((const DuplicateLine *)left)->line;
    const unsigned int other = ((const DuplicateLine *)right)->line;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// 1 where the copy of the attachment `attachment` is a linked mesh of it, else 0
static int duplicate_links(const Reddo2dEditCfg *args, const Reddo2dAttachment *attachment)
{
    return ((args->options & REDDO2D_DUPLICATE_LINKED) != 0u) && (attachment->type == REDDO2D_ATTACHMENT_MESH);
}

// 1 where `word` is a key of a mesh that a linked mesh does not take, else 0
static int duplicate_mesh_key(StatementWord word)
{
    static const char *const s_keys[] = {"hull", "rotation", "scaleX", "scaleY", "wireframe"};
    int own = 0;
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_keys) / EMBED_SIZEOF(s_keys[0])); at += 1u)
    {
        own = own || statement_word_is(word, s_keys[at]);
    }
    return own;
}

// 1 where the attachment `at` of the source goes into the skin `into`. A new skin, REDDO2D_NONE, takes each of them
static int duplicate_goes(const Reddo2dEditCfg *args, unsigned int into, unsigned int at)
{
    const Reddo2dAttachment *const one = &args->skeleton_read->attachments[at];
    return (into == REDDO2D_NONE) ||
           (((args->attachment == REDDO2D_NONE) || (args->attachment == at)) &&
            (EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = args->skeleton_read,
                        .name = one->name, .skin = into, .slot = one->slot) == REDDO2D_NONE));
}

// 1 where the deform key or the sequence key `key` takes a copy. That is a key of an attachment that goes, but for a
// mesh whose copy inherits its keys
static int duplicate_key_copied(const Reddo2dEditCfg *args, unsigned int into, const Reddo2dKey *key)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    if (!REDDO2D_TIMELINE_ATTACHED(key->timeline) || (key->skin != args->skin))
    {
        return 0;
    }
    const unsigned int found =
        EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = key->name,
                   .skin = key->skin, .slot = REDDO2D_SKELETON_INDEX(key->target));
    const int inherits = (args->options & REDDO2D_DUPLICATE_INHERIT) != 0u;
    return (found != REDDO2D_NONE) && duplicate_goes(args, into, found) &&
           !(inherits && duplicate_links(args, &skeleton->attachments[found]));
}

// The attachments of the source and the keys that take a copy, put at `lines` where it is not EMBED_NULL. The answer is
// their count
static unsigned int duplicate_lines_put(const Reddo2dEditCfg *args, unsigned int into, DuplicateLine *lines)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        const int held = skeleton->attachments[at].skin == args->skin;
        if (held && (lines != EMBED_NULL))
        {
            lines[count] = (DuplicateLine){skeleton->attachments[at].line, 0u, at};
        }
        count += (unsigned int)held;
    }
    const unsigned int keys = ((args->options & REDDO2D_DUPLICATE_KEYS) != 0u) ? skeleton->count.keys : 0u;
    for (unsigned int at = 0u; at < keys; at += 1u)
    {
        const int held = duplicate_key_copied(args, into, &skeleton->keys[at]);
        if (held && (lines != EMBED_NULL))
        {
            lines[count] = (DuplicateLine){skeleton->keys[at].line, 1u, at};
        }
        count += (unsigned int)held;
    }
    return count;
}

// the record at the line `line`, from a binary search, or EMBED_NULL where the line has none
static const DuplicateLine *duplicate_line_found(const DuplicateWalk *walk, unsigned int line)
{
    unsigned int low = 0u;
    unsigned int high = walk->count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) >> 1u);
        const int below = walk->lines[middle].line < line;
        low = below ? (middle + 1u) : low;
        high = below ? high : middle;
    }
    return ((low < walk->count) && (walk->lines[low].line == line)) ? &walk->lines[low] : EMBED_NULL;
}

// The name of the new skin into the walk: the name of the source with no digits at its end, and a number. 1, or 0 where
// no name is free
static int duplicate_named(DuplicateWalk *walk)
{
    const Reddo2dSkeleton *const skeleton = walk->args->skeleton_read;
    char stem[REDDO2D_CHAIN_BYTES];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = stem, .src = skeleton->skins[walk->args->skin].name,
               .bytes = EMBED_SIZEOF(stem));
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = stem, .cap = EMBED_SIZEOF(stem));
    embed_word at = 0u;
    // the walk jumps over each run of other bytes, then over each run of digits. The run that ends the name goes
    while (at < length)
    {
        at += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = stem + at, .cap = length - at,
                         .other = DUPLICATE_DIGITS);
        const embed_word digits =
            EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = stem + at, .cap = length - at, .other = DUPLICATE_DIGITS);
        if (((at + digits) == length) && (at != 0u))
        {
            stem[at] = '\0';
        }
        at += digits;
    }
    return edit_name_free(skeleton, stem, 2u, walk->name);
}

// the piece on show ended at the end of `out` and put after those of the arguments
static void duplicate_piece_ended(DuplicateWalk *walk)
{
    const Reddo2dEditCfg *const args = walk->args;
    walk->piece.bytes = statement_put_bytes(args->out) - walk->piece.from;
    walk->fits =
        walk->fits && ((args->pieces_out == EMBED_NULL) || platform_array_appended(args->pieces_out, &walk->piece));
}

// The change of the text from the byte `at` of the line `line` to the byte `to` of the line `next`. The first change
// begins the run, and each other change takes the text since the change before it. The lines that the caller gives
// alone have no text between them
static void duplicate_opened(DuplicateWalk *walk, unsigned int at, unsigned int line, unsigned int to,
                             unsigned int next)
{
    const Reddo2dEditCfg *const args = walk->args;
    if (walk->begun)
    {
        duplicate_piece_ended(walk);
        edit_text_put(args, (args->lines != EMBED_NULL) ? at : walk->put, at);
    }
    else
    {
        args->places_out[0] = line;
    }
    args->places_out[1] = ((args->lines != EMBED_NULL) || (to < args->length)) ? next : 0u;
    walk->begun = 1;
    walk->put = to;
    walk->piece = (Reddo2dSkeletonPiece){.line = line, .out = next - line, .from = statement_put_bytes(args->out)};
}

// The statement `line` of the attachment `attachment` for the new skin, from its `count` words at `words`. 1, or 0
// where its new image is too long
static int duplicate_attachment_put(const DuplicateWalk *walk, const StatementLine *line, const StatementWord *words,
                                    unsigned int count, const Reddo2dAttachment *attachment)
{
    const Reddo2dEditCfg *const args = walk->args;
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    VerbaLinea *const out = args->out;
    const char *const end = line->text + line->length;
    const int links = duplicate_links(args, attachment);
    const int imaged = (attachment->type == REDDO2D_ATTACHMENT_REGION) ||
                       (attachment->type == REDDO2D_ATTACHMENT_MESH) ||
                       (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH);
    // a region of shapes has no image
    const int renames = ((args->options & REDDO2D_DUPLICATE_RENAME) != 0u) && imaged && (attachment->shapes == 0u);
    char path[REDDO2D_CHAIN_BYTES];
    VerbaLinea named = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&named, walk->name);
    mmgr_line_put(&named, "/");
    mmgr_line_put(&named, attachment->path);
    // the statement goes with the blanks before it, up to its type
    (void)mmgr_line_put_n(out, args->text + line->at, (embed_word)(line->text - (args->text + line->at)));
    (void)mmgr_line_put_n(out, line->text, (embed_word)(statement_word_end(end, words[1]) - line->text));
    mmgr_line_ch(out, ' ');
    if (links)
    {
        mmgr_line_put(out, "linkedmesh parent ");
        statement_name_put(out, attachment->name);
        mmgr_line_put(out, " skin ");
        statement_name_put(out, skeleton->skins[args->skin].name);
        mmgr_line_put(out, ((args->options & REDDO2D_DUPLICATE_INHERIT) != 0u) ? "" : " timelines false");
    }
    else
    {
        (void)mmgr_line_put_n(out, words[2].text, words[2].length);
    }
    // a linked mesh does not take each key of a mesh, and a new image takes the place of the image of the source
    for (unsigned int at = 3u; (at + 1u) < count; at += 2u)
    {
        if ((links && duplicate_mesh_key(words[at])) || (renames && statement_word_is(words[at], "path")))
        {
            continue;
        }
        const char *const from = statement_word_from(line->text, words[at]);
        mmgr_line_ch(out, ' ');
        (void)mmgr_line_put_n(out, from, (embed_word)(statement_word_end(end, words[at + 1u]) - from));
    }
    if (renames)
    {
        mmgr_line_put(out, " path ");
        statement_name_put(out, path);
    }
    mmgr_line_ch(out, '\n');
    return !renames || (mmgr_line_ok(&named) != EMBED_FALSE);
}

// The block of the new skin onto `out`, from the block of the source at the byte `at` and the line `number`. A skin
// that is there takes the attachments that go, and no other line. The lines of the block go into `added`. 1, or 0 where
// a statement does not go
static int duplicate_block_put(DuplicateWalk *walk, unsigned int at, unsigned int number)
{
    const Reddo2dEditCfg *const args = walk->args;
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    int fits = 1;
    // whether the walk is in the skin, whether it is in a body, and whether that body goes out with its mesh
    int open = 1;
    int body = 0;
    int skips = walk->into != REDDO2D_NONE;
    for (unsigned int line_at = number; fits && open && (at < args->length); line_at += 1u)
    {
        const StatementLine line = statement_line(args->text, args->length, at);
        StatementWord words[REDDO2D_WORDS];
        unsigned int count = 0u;
        // the read took each statement of the text, and so its words split
        (void)statement_words_split(line.text, line.length, words, &count);
        const int said = (count != 0u) && (words[0].text[0] != ';');
        const int ends = said && statement_word_is(words[0], "end");
        const DuplicateLine *const held = duplicate_line_found(walk, line_at);
        int whole = !skips;
        if ((line_at == number) && (walk->into == REDDO2D_NONE))
        {
            const char *const end = line.text + line.length;
            const char *const past = statement_word_end(end, words[1]);
            mmgr_line_put(args->out, "skin ");
            statement_name_put(args->out, walk->name);
            (void)mmgr_line_put_n(args->out, past, (embed_word)(end - past));
            mmgr_line_ch(args->out, '\n');
            whole = 0;
            walk->added += 1u;
        }
        else if (held != EMBED_NULL)
        {
            const Reddo2dAttachment *const attachment = &skeleton->attachments[held->place];
            const int goes = duplicate_goes(args, walk->into, held->place);
            fits = !goes || duplicate_attachment_put(walk, &line, words, count, attachment);
            whole = 0;
            walk->added += goes ? 1u : 0u;
            skips = !goes || duplicate_links(args, attachment);
            body = 0;
        }
        else if (ends)
        {
            // an `end` closes the open body, else the skin
            open = body;
            whole = whole && (open || (walk->into == REDDO2D_NONE));
            body = 0;
            skips = walk->into != REDDO2D_NONE;
        }
        else
        {
            body = body || said;
            // a comment outside of a body is of the source, and a skin that is there does not take it
            whole = whole && (body || (walk->into == REDDO2D_NONE));
        }
        if (whole)
        {
            edit_text_put(args, at, edit_text_next(args, &line));
            walk->added += 1u;
        }
        at = edit_text_next(args, &line);
    }
    return fits;
}

unsigned int edit_key_end(const Reddo2dEditCfg *args, unsigned int at, unsigned int *lines)
{
    const StatementLine first = statement_line(args->text, args->length, at);
    unsigned int end = edit_text_next(args, &first);
    unsigned int next = end;
    unsigned int passed = 1u;
    int open = 1;
    *lines = 1u;
    while (open && (next < args->length))
    {
        const StatementLine line = statement_line(args->text, args->length, next);
        const int blank = (line.length == 0u) || (line.text[0] == ';');
        const int vertices = !blank && statement_begins(line, "vertices");
        next = edit_text_next(args, &line);
        passed += 1u;
        open = blank || vertices;
        end = vertices ? next : end;
        *lines = vertices ? passed : *lines;
    }
    return end;
}

// The deform key or the sequence key `key` at the byte `at` of its line `number` with a copy after it that names the
// new skin. The byte past the key and its lines of `vertices` goes into `at_out`, and the line there into `number_out`.
// The copy takes the curve of the key and its `vertices`
static void duplicate_key_put(DuplicateWalk *walk, const Reddo2dKey *key, unsigned int *at_out,
                              unsigned int *number_out)
{
    const Reddo2dEditCfg *const args = walk->args;
    VerbaLinea *const out = args->out;
    const StatementLine statement = statement_line(args->text, args->length, *at_out);
    const unsigned int first = edit_text_next(args, &statement);
    unsigned int lines = 1u;
    const unsigned int end = edit_key_end(args, *at_out, &lines);
    const unsigned int number = *number_out + lines;
    // the key goes first, and its copy comes in the same change
    duplicate_opened(walk, *at_out, *number_out, end, number);
    edit_text_put(args, *at_out, end);
    const char *const close =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = statement.text, .cap = statement.length, .byte = ')');
    const char *const open = skeleton_key_bracket(statement);
    if ((open != EMBED_NULL) && (close != EMBED_NULL))
    {
        const char *const from = args->text + statement.at;
        (void)mmgr_line_put_n(out, from, (embed_word)(open - from) + 1u);
        statement_name_put(out, key->name);
        mmgr_line_put(out, " skin ");
        statement_name_put(out, walk->name);
        edit_key_words_put(out, key);
        (void)mmgr_line_put_n(out, close, (embed_word)((statement.text + statement.length) - close));
        mmgr_line_ch(out, '\n');
        walk->added += 1u;
    }
    for (unsigned int at = first; at < end;)
    {
        const StatementLine line = statement_line(args->text, args->length, at);
        if (statement_begins(line, "vertices"))
        {
            edit_text_put(args, at, edit_text_next(args, &line));
            walk->added += 1u;
        }
        at = edit_text_next(args, &line);
    }
    *at_out = end;
    *number_out = number;
}

// The line that the block of the new skin goes before. It is 0 where the block goes after the last statement of the
// text, whose line then goes into `last_out`. The attachments of a drop go before the `end` of the skin `into`
static unsigned int duplicate_line(const Reddo2dSkeleton *skeleton, unsigned int into, unsigned int *last_out)
{
    if (into != REDDO2D_NONE)
    {
        *last_out = 0u;
        return skeleton->skins[into].end_line;
    }
    const unsigned int before = edit_skin_line(skeleton);
    *last_out =
        (before == 0u) ? EMBED_CALL(reddo2d_skeleton_line.last, Reddo2dSkeletonLineCfg, .skeleton_read = skeleton) : 0u;
    return before;
}

// The block of the new skin put at the byte `at` of the line `number`. With `after` at 1, the line there stays, and the
// block goes after it. 1, or 0 where a statement does not go
static int duplicate_placed(DuplicateWalk *walk, unsigned int at, unsigned int number, int after)
{
    const Reddo2dEditCfg *const args = walk->args;
    const StatementLine line = statement_line(args->text, args->length, at);
    const unsigned int to = after ? edit_text_next(args, &line) : at;
    const unsigned int next = after ? (number + 1u) : number;
    duplicate_opened(walk, at, number, to, next);
    edit_text_put(args, at, to);
    *args->lines_out =
        walk->added + ((walk->into != REDDO2D_NONE) ? args->skeleton_read->skins[walk->into].line : next);
    return duplicate_block_put(walk, walk->source_at, args->skeleton_read->skins[args->skin].line);
}

// The text of the walk with its changes onto `out`. 1, or 0 where the source is not in the text or a statement does not
// go
static int duplicate_walked(DuplicateWalk *walk)
{
    const Reddo2dEditCfg *const args = walk->args;
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const unsigned int source = skeleton->skins[args->skin].line;
    unsigned int last = 0u;
    const unsigned int before = duplicate_line(skeleton, walk->into, &last);
    unsigned int at = 0u;
    unsigned int number = 1u;
    int fits = 1;
    int placed = 0;
    walk->source_at = args->length;
    // the skin that takes a drop can stand before the source
    for (unsigned int line_at = 1u; (walk->into != REDDO2D_NONE) && (line_at < source) && (at < args->length);
         line_at += 1u)
    {
        const StatementLine line = statement_line(args->text, args->length, at);
        at = edit_text_next(args, &line);
        walk->source_at = at;
    }
    at = 0u;
    while (fits && (at < args->length))
    {
        walk->source_at = (number == source) ? at : walk->source_at;
        if (!placed && ((number == before) || (number == last)))
        {
            fits = (walk->source_at < args->length) && duplicate_placed(walk, at, number, number == last);
            placed = 1;
        }
        const DuplicateLine *const held = duplicate_line_found(walk, number);
        if ((held != EMBED_NULL) && (held->keyed != 0u))
        {
            duplicate_key_put(walk, &skeleton->keys[held->place], &at, &number);
            continue;
        }
        const StatementLine line = statement_line(args->text, args->length, at);
        at = edit_text_next(args, &line);
        number += 1u;
    }
    return fits && placed;
}

// The same from the lines that the caller gives. Those are the block of the source, the last statement where the new
// block goes after it, and each key with a copy. 0 too where a line does not read or the pool has no cell
static int duplicate_spans_walked(DuplicateWalk *walk)
{
    const Reddo2dEditCfg *const args = walk->args;
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    unsigned int last = 0u;
    const unsigned int before = duplicate_line(skeleton, walk->into, &last);
    const unsigned int place = (last != 0u) ? last : before;
    TreeSpans spans = {.span = g_platform_guard->temporary_buf_alloc(
                           ((embed_word)walk->count + 2u) * EMBED_SIZEOF(TreeSpan), args->owner)};
    if (spans.span == EMBED_NULL)
    {
        return 0;
    }
    spans.span[0] = (TreeSpan){.line = skeleton->skins[args->skin].line, .last = skeleton->skins[args->skin].end_line};
    spans.span[1] = (TreeSpan){.line = place, .last = place};
    spans.count = 2u;
    unsigned int animation = 0u;
    for (unsigned int at = 0u; at < walk->count; at += 1u)
    {
        const unsigned int line = walk->lines[at].line;
        while ((animation < skeleton->count.animations) && (skeleton->animations[animation].end_line < line))
        {
            animation += 1u;
        }
        if (walk->lines[at].keyed != 0u)
        {
            spans.span[spans.count] = (TreeSpan){.line = line, .last = skeleton->animations[animation].end_line - 1u};
            spans.count += 1u;
        }
    }
    TreeSpans keys = {.span = &spans.span[2], .count = spans.count - 2u};
    tree_spans_cut(skeleton, &keys, EMBED_NULL);
    const int read = tree_spans_read(args, &spans);
    Reddo2dEditCfg own = *args;
    own.text = spans.text;
    walk->args = &own;
    walk->source_at = 0u;
    const unsigned int whole = read ? spans.span[spans.count - 1u].end : 0u;
    int fits = read;
    int placed = 0;
    for (unsigned int at = 2u; fits && (at <= spans.count); at += 1u)
    {
        const int ends = at == spans.count;
        if (!placed && (ends || (spans.span[at].line >= place)))
        {
            // the block comes from the span of the source
            own.length = whole;
            fits = duplicate_placed(walk, spans.span[1].at, place, last != 0u);
            placed = 1;
        }
        if (fits && !ends)
        {
            unsigned int from = spans.span[at].at;
            unsigned int number = spans.span[at].line;
            own.length = spans.span[at].end;
            const DuplicateLine *const held = duplicate_line_found(walk, number);
            duplicate_key_put(walk, &skeleton->keys[held->place], &from, &number);
        }
    }
    walk->args = args;
    if (read)
    {
        g_platform_guard->buf_release(spans.text, args->owner);
    }
    g_platform_guard->buf_release(spans.span, args->owner);
    return fits;
}

// The copy of the skin of `args` into the skin of the walk. 1, or 0 where a statement does not go, or where `out` or
// the pool is full
static int duplicate_made(DuplicateWalk *made_walk)
{
    DuplicateWalk walk = *made_walk;
    const Reddo2dEditCfg *const args = walk.args;
    walk.count = duplicate_lines_put(args, walk.into, EMBED_NULL);
    DuplicateLine *const lines = (walk.count != 0u)
                                     ? (DuplicateLine *)g_platform_guard->temporary_buf_alloc(
                                           (unsigned long long)walk.count * EMBED_SIZEOF(DuplicateLine), args->owner)
                                     : EMBED_NULL;
    if ((walk.count != 0u) && (lines == EMBED_NULL))
    {
        return 0;
    }
    int made = 1;
    if (lines != EMBED_NULL)
    {
        (void)duplicate_lines_put(args, walk.into, lines);
        walk.lines = lines;
        made = statement_sorted(lines, walk.count, EMBED_SIZEOF(DuplicateLine), duplicate_line_order, args->owner) !=
               REDDO2D_NONE;
    }
    made = made && ((args->lines != EMBED_NULL) ? duplicate_spans_walked(&walk) : duplicate_walked(&walk));
    if (made)
    {
        duplicate_piece_ended(&walk);
        made = walk.fits && (mmgr_line_ok(args->out) != EMBED_FALSE);
    }
    if (lines != EMBED_NULL)
    {
        g_platform_guard->buf_release(lines, args->owner);
    }
    return made;
}

int reddo2d_edit_skin_duplicated(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    if ((args->skin >= skeleton->count.skins) || (skeleton->count.skins >= REDDO2D_SKINS))
    {
        return 0;
    }
    DuplicateWalk walk = {.args = args, .into = REDDO2D_NONE, .fits = 1};
    if (!duplicate_named(&walk))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->name_out, .src = walk.name, .bytes = EMBED_SIZEOF(walk.name));
    return duplicate_made(&walk);
}

int reddo2d_edit_skin_merged(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    if ((args->skin >= skeleton->count.skins) || (args->skin_to >= skeleton->count.skins) ||
        (args->skin == args->skin_to))
    {
        return 0;
    }
    DuplicateWalk walk = {.args = args, .into = args->skin_to, .fits = 1};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = walk.name, .src = skeleton->skins[args->skin_to].name,
               .bytes = EMBED_SIZEOF(walk.name));
    int goes = 0;
    for (unsigned int at = 0u; !goes && (at < skeleton->count.attachments); at += 1u)
    {
        goes = (skeleton->attachments[at].skin == args->skin) && duplicate_goes(args, args->skin_to, at);
    }
    return goes && duplicate_made(&walk);
}

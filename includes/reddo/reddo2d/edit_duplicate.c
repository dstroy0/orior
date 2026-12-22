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
// The change is one run of the text. It goes from the first place where the text changes to the last one, and so one
// write of the caller puts all of it
#include "edit_internal.h"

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

// A duplicate as the walk of the text makes it. It holds its arguments, the name of the new skin, and the records by
// their lines. Then comes the byte past the text that `out` has, and whether a first change came. Last come the lines
// that the changes put before the line on show
typedef struct
{
    const Reddo2dEditCfg *args;
    char name[REDDO2D_CHAIN_BYTES];
    const DuplicateLine *lines;
    unsigned int count;
    unsigned int put;
    int begun;
    unsigned int added;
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
    for (unsigned int at = 0u; at < (sizeof(s_keys) / sizeof(s_keys[0])); at += 1u)
    {
        own = own || statement_word_is(word, s_keys[at]);
    }
    return own;
}

// 1 where the deform key `key` takes a copy. That is a key of the source, but for a mesh whose copy inherits its keys
static int duplicate_key_copied(const Reddo2dEditCfg *args, const Reddo2dKey *key)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    if ((key->timeline != REDDO2D_TIMELINE_DEFORM) || (key->skin != args->skin))
    {
        return 0;
    }
    const unsigned int found =
        EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = key->name,
                   .skin = key->skin, .slot = REDDO2D_SKELETON_INDEX(key->target));
    const int inherits = (args->options & REDDO2D_DUPLICATE_INHERIT) != 0u;
    return (found != REDDO2D_NONE) && !(inherits && duplicate_links(args, &skeleton->attachments[found]));
}

// The attachments of the source and the keys that take a copy, put at `lines` where it is not NULL. The answer is their
// count
static unsigned int duplicate_lines_put(const Reddo2dEditCfg *args, DuplicateLine *lines)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        const int held = skeleton->attachments[at].skin == args->skin;
        if (held && (lines != NULL))
        {
            lines[count] = (DuplicateLine){skeleton->attachments[at].line, 0u, at};
        }
        count += (unsigned int)held;
    }
    const unsigned int keys = ((args->options & REDDO2D_DUPLICATE_KEYS) != 0u) ? skeleton->count.keys : 0u;
    for (unsigned int at = 0u; at < keys; at += 1u)
    {
        const int held = duplicate_key_copied(args, &skeleton->keys[at]);
        if (held && (lines != NULL))
        {
            lines[count] = (DuplicateLine){skeleton->keys[at].line, 1u, at};
        }
        count += (unsigned int)held;
    }
    return count;
}

// the record at the line `line`, from a binary search, or NULL where the line has none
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
    return ((low < walk->count) && (walk->lines[low].line == line)) ? &walk->lines[low] : NULL;
}

// The name of the new skin into the walk: the name of the source with no digits at its end, and a number. 1, or 0 where
// no name is free
static int duplicate_named(DuplicateWalk *walk)
{
    const Reddo2dSkeleton *const skeleton = walk->args->skeleton_read;
    char stem[REDDO2D_CHAIN_BYTES];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = stem, .src = skeleton->skins[walk->args->skin].name,
               .bytes = sizeof(stem));
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = stem, .cap = sizeof(stem));
    size_t at = 0u;
    // the walk jumps over each run of other bytes, then over each run of digits. The run that ends the name goes
    while (at < length)
    {
        at += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = stem + at, .cap = length - at,
                         .other = DUPLICATE_DIGITS);
        const size_t digits =
            EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = stem + at, .cap = length - at, .other = DUPLICATE_DIGITS);
        if (((at + digits) == length) && (at != 0u))
        {
            stem[at] = '\0';
        }
        at += digits;
    }
    return edit_name_free(skeleton, stem, 2u, walk->name);
}

// The change at the byte `at`, the start of the line `line`. The first change begins the run, and each other change
// takes the text since the change before it
static void duplicate_opened(DuplicateWalk *walk, unsigned int at, unsigned int line)
{
    const Reddo2dEditCfg *const args = walk->args;
    const unsigned int place = (at < args->length) ? line : 0u;
    if (walk->begun)
    {
        edit_text_put(args, walk->put, at);
    }
    else
    {
        args->places_out[0] = place;
        const int open = (at == args->length) && (at > 0u) && (args->text[at - 1u] != '\n');
        (void)mmgr_line_put_n(args->out, "\n", open ? 1u : 0u);
    }
    args->places_out[1] = place;
    walk->begun = 1;
    walk->put = at;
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
    VerbaLinea named = mmgr_line_over(path, sizeof(path));
    mmgr_line_put(&named, walk->name);
    mmgr_line_put(&named, "/");
    mmgr_line_put(&named, attachment->path);
    // the statement goes with the blanks before it, up to its type
    (void)mmgr_line_put_n(out, args->text + line->at, (size_t)(line->text - (args->text + line->at)));
    (void)mmgr_line_put_n(out, line->text, (size_t)(statement_word_end(end, words[1]) - line->text));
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
        (void)mmgr_line_put_n(out, from, (size_t)(statement_word_end(end, words[at + 1u]) - from));
    }
    if (renames)
    {
        mmgr_line_put(out, " path ");
        statement_name_put(out, path);
    }
    mmgr_line_ch(out, '\n');
    return !renames || (mmgr_line_ok(&named) != EMBED_FALSE);
}

// The block of the new skin onto `out`, from the block of the source at the byte `at` and the line `number`. The lines
// of the block go into `added`. 1, or 0 where a statement does not go
static int duplicate_block_put(DuplicateWalk *walk, unsigned int at, unsigned int number)
{
    const Reddo2dEditCfg *const args = walk->args;
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    int fits = 1;
    // whether the walk is in the skin, whether it is in a body, and whether that body goes out with its mesh
    int open = 1;
    int body = 0;
    int skips = 0;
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
        if (line_at == number)
        {
            const char *const end = line.text + line.length;
            const char *const past = statement_word_end(end, words[1]);
            mmgr_line_put(args->out, "skin ");
            statement_name_put(args->out, walk->name);
            (void)mmgr_line_put_n(args->out, past, (size_t)(end - past));
            mmgr_line_ch(args->out, '\n');
            whole = 0;
            walk->added += 1u;
        }
        else if (held != NULL)
        {
            const Reddo2dAttachment *const attachment = &skeleton->attachments[held->place];
            fits = duplicate_attachment_put(walk, &line, words, count, attachment);
            whole = 0;
            walk->added += 1u;
            skips = duplicate_links(args, attachment);
            body = 0;
        }
        else if (ends)
        {
            // an `end` closes the open body, else the skin
            open = body;
            body = 0;
            skips = 0;
        }
        else
        {
            body = body || said;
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

// The deform key `key` at the byte `at` of its line `number` with a copy after it that names the new skin. The byte
// past the key and its lines of `vertices` goes into `at_out`, and the line there into `number_out`. The copy takes the
// curve of the key and its `vertices`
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
    duplicate_opened(walk, end, number);
    const char *const close =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = statement.text, .cap = statement.length, .byte = ')');
    const char *const open =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = statement.text, .cap = statement.length, .byte = '(');
    if ((open != NULL) && (close != NULL))
    {
        const char *const from = args->text + statement.at;
        (void)mmgr_line_put_n(out, from, (size_t)(open - from) + 1u);
        statement_name_put(out, key->name);
        mmgr_line_put(out, " skin ");
        statement_name_put(out, walk->name);
        if (key->value[REDDO2D_DEFORM_OFFSET] != 0.0)
        {
            mmgr_line_put(out, " offset ");
            // the read takes a whole offset under REDDO2D_FILE_BYTES alone
            mmgr_line_decimal(out, (unsigned int)key->value[REDDO2D_DEFORM_OFFSET], 1u);
        }
        (void)mmgr_line_put_n(out, close, (size_t)((statement.text + statement.length) - close));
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

// The text of the walk with its changes onto `out`. 1, or 0 where the source is not in the text or a statement does not
// go
static int duplicate_walked(DuplicateWalk *walk)
{
    const Reddo2dEditCfg *const args = walk->args;
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const unsigned int source = skeleton->skins[args->skin].line;
    const unsigned int before = edit_skin_line(skeleton);
    unsigned int source_at = args->length;
    unsigned int at = 0u;
    unsigned int number = 1u;
    int fits = 1;
    int placed = 0;
    while (fits && ((at < args->length) || !placed))
    {
        if (!placed && ((number == before) || (at >= args->length)))
        {
            duplicate_opened(walk, at, number);
            *args->lines_out = number + walk->added;
            fits = (source_at < args->length) && duplicate_block_put(walk, source_at, source);
            placed = 1;
            continue;
        }
        source_at = (number == source) ? at : source_at;
        const DuplicateLine *const held = duplicate_line_found(walk, number);
        if ((held != NULL) && (held->keyed != 0u))
        {
            duplicate_key_put(walk, &skeleton->keys[held->place], &at, &number);
            continue;
        }
        const StatementLine line = statement_line(args->text, args->length, at);
        at = edit_text_next(args, &line);
        number += 1u;
    }
    return fits;
}

int reddo2d_edit_skin_duplicated(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    if ((args->skin >= skeleton->count.skins) || (skeleton->count.skins >= REDDO2D_SKINS))
    {
        return 0;
    }
    DuplicateWalk walk = {.args = args};
    if (!duplicate_named(&walk))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->name_out, .src = walk.name, .bytes = sizeof(walk.name));
    walk.count = duplicate_lines_put(args, NULL);
    DuplicateLine *const lines = (walk.count != 0u)
                                     ? (DuplicateLine *)g_platform_guard->temporary_buf_alloc(
                                           (unsigned long long)walk.count * sizeof(DuplicateLine), args->owner)
                                     : NULL;
    if ((walk.count != 0u) && (lines == NULL))
    {
        return 0;
    }
    int made = 1;
    if (lines != NULL)
    {
        (void)duplicate_lines_put(args, lines);
        walk.lines = lines;
        made = statement_sorted(lines, walk.count, sizeof(DuplicateLine), duplicate_line_order, args->owner) !=
               REDDO2D_NONE;
    }
    made = made && duplicate_walked(&walk) && (mmgr_line_ok(args->out) != EMBED_FALSE);
    if (lines != NULL)
    {
        g_platform_guard->buf_release(lines, args->owner);
    }
    return made;
}

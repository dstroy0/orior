// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_sequence.c: the sequence of a region, a mesh or a linked mesh, as the properties of Spine give it. The statement
// of the attachment takes the count of the images, the first number, the digits and the setup frame, and a path.
//
// An attachment with no sequence can have no sequence key. Thus a change that takes the sequence out takes its keys out
// too. The change is one run of the text, from the first line that changes to the last
#include "edit_internal.h"

#include "cellularum_laboro/cellularum_laboro.h"

// the keys of a sequence in a statement, with the path of its images first
#define SEQUENCE_WORDS 5u
static const char *const s_sequence_words[SEQUENCE_WORDS] = {"path", "count", "start", "digits", "setup"};
// the bytes that the five keys and their values add to a statement at most, with a path in quotes
#define SEQUENCE_ADDS ((2u * REDDO2D_CHAIN_BYTES) + 128u)

static int sequence_line_order(const void *left, const void *right)
{
    const unsigned int one = *(const unsigned int *)left;
    const unsigned int other = *(const unsigned int *)right;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// The lines that change put at `lines`, where it is not EMBED_NULL. They are the line of the attachment, and the line
// of each sequence key of an attachment that has no sequence now. The answer is their count
static unsigned int sequence_lines_put(const Reddo2dEditCfg *args, unsigned int *lines)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dAttachment *const attachment = &skeleton->attachments[args->attachment];
    unsigned int count = 1u;
    if (lines != EMBED_NULL)
    {
        lines[0] = attachment->line;
    }
    for (unsigned int at = 0u; (args->sequence_read->count == 0u) && (at < skeleton->count.keys); at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[at];
        const int goes = (key->timeline == REDDO2D_TIMELINE_SEQUENCE) && edit_key_attached(key, attachment);
        if (goes && (lines != EMBED_NULL))
        {
            lines[count] = key->line;
        }
        // a key that goes adds 1, and another adds 0
        count += (unsigned int)goes;
    }
    return count;
}

// The value of the key `word` of a sequence into `line`. 1, or 0 for a key that the statement leaves out. A first
// number of 1, no digits and a setup frame of 0 are the values that a statement has with no key
static int sequence_value_put(const Reddo2dEditCfg *args, unsigned int word, VerbaLinea *line)
{
    const Reddo2dSequence *const sequence = args->sequence_read;
    if (word == 0u)
    {
        statement_name_put(line, args->value_word);
        return 1;
    }
    const unsigned int numbers[SEQUENCE_WORDS] = {0u, sequence->count, sequence->start, sequence->digits,
                                                  sequence->setup};
    const unsigned int rests[SEQUENCE_WORDS] = {0u, 0u, 1u, 0u, 0u};
    mmgr_line_decimal(line, numbers[word], 1u);
    return (sequence->count != 0u) && (numbers[word] != rests[word]);
}

// The statement `statement` of the attachment onto `out` with the keys of its sequence. Each key goes from one half of
// a cell to the other. 1, or 0 where the statement does not go
static int sequence_statement_put(const Reddo2dEditCfg *args, const StatementLine *statement)
{
    const embed_word room = (embed_word)statement->length + SEQUENCE_ADDS;
    char *const cell = (char *)g_platform_guard->temporary_buf_alloc(2ULL * room, args->owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    const char *text = statement->text;
    unsigned int length = statement->length;
    int fits = 1;
    // an attachment with no new path keeps the path of its statement
    for (unsigned int word = (args->value_word != EMBED_NULL) ? 0u : 1u; fits && (word < SEQUENCE_WORDS); word += 1u)
    {
        char value[(2u * REDDO2D_CHAIN_BYTES) + 3u];
        VerbaLinea made = mmgr_line_over(value, EMBED_SIZEOF(value));
        const int given = sequence_value_put(args, word, &made);
        (void)mmgr_line_finish(&made);
        VerbaLinea out = mmgr_line_over(cell + ((word % 2u) * room), room);
        fits = EMBED_CALL(reddo2d_edit.attachment_keyed, Reddo2dEditCfg, .text = text, .length = length,
                          .key_word = s_sequence_words[word], .value_word = given ? value : EMBED_NULL, .out = &out);
        text = cell + ((word % 2u) * room);
        // a statement is a line of the text, and its length fits an unsigned int
        length = (unsigned int)out.at;
    }
    (void)mmgr_line_put_n(args->out, text, length);
    mmgr_line_ch(args->out, '\n');
    g_platform_guard->buf_release(cell, args->owner);
    return fits;
}

// The `count` sorted lines at `lines` changed, each one a piece. The statement of the attachment takes its keys, and
// each other line of them goes. With `spans`, each line has its span, and else the walk goes to the last of the lines.
// 1, or 0 where the statement does not go
static int sequence_walked(const Reddo2dEditCfg *args, const unsigned int *lines, unsigned int count,
                           const TreeSpans *spans)
{
    const unsigned int own = args->skeleton_read->attachments[args->attachment].line;
    Reddo2dEditCfg text = *args;
    unsigned int at = 0u;
    unsigned int put = 0u;
    unsigned int number = 1u;
    unsigned int passed = 0u;
    int fits = 1;
    while (fits && (passed < count) && ((spans != EMBED_NULL) || (at < args->length)))
    {
        if (spans != EMBED_NULL)
        {
            text.text = spans->text;
            text.length = spans->span[passed].end;
            at = spans->span[passed].at;
            put = at;
            number = lines[passed];
        }
        const StatementLine line = statement_line(text.text, text.length, at);
        const unsigned int next = edit_text_next(&text, &line);
        if (number == lines[passed])
        {
            // the change starts at the first of the lines
            edit_text_put(&text, (passed == 0u) ? at : put, at);
            Reddo2dSkeletonPiece piece = {.line = number, .out = 1u, .from = statement_put_bytes(args->out)};
            fits = (number != own) || sequence_statement_put(args, &line);
            piece.bytes = statement_put_bytes(args->out) - piece.from;
            fits = fits && ((args->pieces_out == EMBED_NULL) || platform_array_appended(args->pieces_out, &piece));
            args->places_out[1] = ((spans != EMBED_NULL) || (next < args->length)) ? (number + 1u) : 0u;
            put = next;
            passed += 1u;
        }
        at = next;
        number += 1u;
    }
    return fits && (passed == count);
}

// The same from the lines that the caller gives. 0 too where a line does not read or the pool has no cell
static int sequence_spans_walked(const Reddo2dEditCfg *args, const unsigned int *lines, unsigned int count)
{
    TreeSpans spans = {
        .span = g_platform_guard->temporary_buf_alloc((embed_word)count * EMBED_SIZEOF(TreeSpan), args->owner),
        .count = count};
    if (spans.span == EMBED_NULL)
    {
        return 0;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        spans.span[at] = (TreeSpan){.line = lines[at], .last = lines[at]};
    }
    const int read = tree_spans_read(args, &spans);
    const int walked = read && sequence_walked(args, lines, count, &spans);
    if (read)
    {
        g_platform_guard->buf_release(spans.text, args->owner);
    }
    g_platform_guard->buf_release(spans.span, args->owner);
    return walked;
}

int reddo2d_edit_sequence_put(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    if (args->attachment >= skeleton->count.attachments)
    {
        return 0;
    }
    const Reddo2dAttachment *const attachment = &skeleton->attachments[args->attachment];
    const Reddo2dSequence *const sequence = args->sequence_read;
    const int meshes =
        (attachment->type == REDDO2D_ATTACHMENT_MESH) || (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH);
    const int takes = meshes || ((attachment->type == REDDO2D_ATTACHMENT_REGION) && (attachment->shapes == 0u));
    const int holds = (sequence->count <= REDDO2D_SEQUENCE_IMAGES) && (sequence->start <= REDDO2D_SEQUENCE_START) &&
                      (sequence->digits <= REDDO2D_SEQUENCE_DIGITS) &&
                      ((sequence->count == 0u) || (sequence->setup < sequence->count));
    if (!takes || !holds)
    {
        return 0;
    }
    const unsigned int count = sequence_lines_put(args, EMBED_NULL);
    // the line of the attachment is one of the lines, and so the count is 1 at least
    unsigned int *const lines = (unsigned int *)g_platform_guard->temporary_buf_alloc(
        (embed_word)count * EMBED_SIZEOF(unsigned int), args->owner);
    if (lines == EMBED_NULL)
    {
        return 0;
    }
    (void)sequence_lines_put(args, lines);
    int made =
        statement_sorted(lines, count, EMBED_SIZEOF(unsigned int), sequence_line_order, args->owner) != REDDO2D_NONE;
    args->places_out[0] = lines[0];
    if (args->lines_out != EMBED_NULL)
    {
        // the keys before the attachment go, and its line goes up by them
        unsigned int before = 0u;
        while ((before < count) && (lines[before] < attachment->line))
        {
            before += 1u;
        }
        *args->lines_out = attachment->line - before;
    }
    made = made &&
           ((args->lines != EMBED_NULL) ? sequence_spans_walked(args, lines, count)
                                        : sequence_walked(args, lines, count, EMBED_NULL)) &&
           (mmgr_line_ok(args->out) != EMBED_FALSE);
    g_platform_guard->buf_release(lines, args->owner);
    return made;
}

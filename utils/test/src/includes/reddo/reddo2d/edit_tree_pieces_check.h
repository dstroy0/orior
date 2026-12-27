// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_tree_pieces_check.h: the pieces of the run of an edit of the tree, for the checks of those edits. The pieces
// alone, each in the place of its lines, must give the text that the whole run gives
#ifndef EDIT_TREE_PIECES_CHECK_H
#define EDIT_TREE_PIECES_CHECK_H
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/edit_tree.h"
#include "../../../ui/cli/cli_check.h"
#include "skeleton_same_check.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#define PIECES_TEXT 16384u
#define PIECES_CELL_DOUBLES (1u << 17u)
#define PIECES_MORE 64u
#define PIECES_MOST 1024u
// the keys of a long animation, and the bytes of its text
#define LONG_KEYS 400u
#define LONG_TEXT 32768u

// the bytes that the line of an edit holds before each flush
#define PIECES_STAGE 64u

// the bytes of the text of the line on show after its stage
static embed_word s_out_left;

// The flush of the line at `context`, which goes on in the next bytes of its text. 1, or 0 where the text is full
static int pieces_out_passed(void *context, const char *bytes, embed_word size)
{
    (void)bytes;
    VerbaLinea *const line = (VerbaLinea *)context;
    const embed_word freed = line->capacity - size;
    const embed_word more = (s_out_left < size) ? s_out_left : size;
    line->out += size;
    line->capacity = freed + more;
    s_out_left -= more;
    return line->capacity > 1u;
}

// The line `out` over the `room` bytes at `text`, which passes its bytes on as the line of a text that grows does. An
// edit that takes `at` of its line for a place in the text gives other pieces here. One line goes on at a time
static inline void pieces_out_begun(VerbaLinea *out, char *text, embed_word room)
{
    const embed_word stage = (room < PIECES_STAGE) ? room : PIECES_STAGE;
    *out = mmgr_line_over(text, stage);
    out->flush = pieces_out_passed;
    out->context = out;
    s_out_left = room - stage;
}

// the pieces of the edit on show, begun with none
static PlatformArray *pieces_begun(void)
{
    static PlatformArray s_pieces;
    platform_array_ended(&s_pieces);
    platform_array_begun(&s_pieces, EMBED_SIZEOF(Reddo2dSkeletonPiece), platform_owner_place(g_view_owner),
                         PLATFORM_TIER_MOVABLE);
    return &s_pieces;
}

// The place after `lines` more lines of the `length` bytes at `text`, from the place `at` on
static embed_word pieces_passed(const char *text, embed_word length, embed_word at, unsigned int lines)
{
    embed_word next = at;
    for (unsigned int each = 0u; (each < lines) && (next < length); each += 1u)
    {
        const char *const end =
            EMBED_CALL(memor.chr, MemoriaCfg, .src = text + next, .val = '\n', .bytes = length - next);
        // the line end lies inside the text
        next = (end != EMBED_NULL) ? ((embed_word)(end - text) + 1u) : length;
    }
    return next;
}

// The pieces `pieces` of the text `change` put into the `length` bytes at `text`, into `out`. They lie in the order of
// the text, and no two of them take the same line. 1, or 0 where they do not, or for no piece
static int pieces_applied(const PlatformArray *pieces, const char *text, embed_word length, const char *change,
                          VerbaLinea *out)
{
    embed_word at = 0u;
    unsigned int line = 1u;
    int fits = pieces->count != 0ULL;
    for (unsigned long long each = 0ULL; fits && (each < pieces->count); each += 1ULL)
    {
        Reddo2dSkeletonPiece piece;
        fits = platform_array_read(pieces, each, &piece) && (piece.line >= line);
        if (fits)
        {
            const embed_word from = pieces_passed(text, length, at, piece.line - line);
            (void)mmgr_line_put_n(out, text + at, from - at);
            (void)mmgr_line_put_n(out, change + piece.from, piece.bytes);
            at = pieces_passed(text, length, from, piece.out);
            line = piece.line + piece.out;
        }
    }
    (void)mmgr_line_put_n(out, text + at, length - at);
    return fits && (mmgr_line_finish(out) != EMBED_FALSE);
}

// whether those pieces give the text `made`
static int pieces_give(const PlatformArray *pieces, const char *text, embed_word length, const char *change,
                       const char *made)
{
    static char s_put[PIECES_TEXT];
    VerbaLinea out = mmgr_line_over(s_put, EMBED_SIZEOF(s_put));
    return pieces_applied(pieces, text, length, change, &out) &&
           (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_put, .other = made, .cap = PIECES_TEXT) != EMBED_FALSE);
}

// the `length` bytes at `text` read into `skeleton` with room for more records in `cell`: 1, or 0 where they do not
// read
static int pieces_read(const char *text, unsigned int length, Reddo2dSkeleton *skeleton, double *cell)
{
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
    if (EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = text, .length = length,
                   .counts_out = &counts) != REDDO2D_READ)
    {
        return 0;
    }
    unsigned int *const rooms[10] = {&counts.skins,  &counts.bones,       &counts.slots, &counts.constraints,
                                     &counts.events, &counts.attachments, &counts.keys,  &counts.tags,
                                     &counts.shapes, &counts.animations};
    for (unsigned int at = 0u; at < 10u; at += 1u)
    {
        *rooms[at] += PIECES_MORE;
    }
    counts.names += 6u * PIECES_MORE;
    counts.numbers += PIECES_TEXT / 8u;
    counts.links += PIECES_TEXT / 8u;
    counts.strings += PIECES_TEXT;
    if (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) >
        (PIECES_CELL_DOUBLES * EMBED_SIZEOF(double)))
    {
        return 0;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = cell, .skeleton = skeleton);
    return EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = text, .length = length, .skeleton = skeleton,
                      .owner = g_view_owner, .line_out = &line) == REDDO2D_READ;
}

// The edits whose pieces went into the skeleton in memory, and the edits that need a read of the whole text
static unsigned int s_pieces_put;
static unsigned int s_pieces_left;

// Whether the pieces `pieces` put into the skeleton of the `length` bytes at `text` give the skeleton of the text
// `made`. `way` is what they do. An edit that the tables do not take counts as one of `s_pieces_left`
static int pieces_follow(const PlatformArray *pieces, const char *text, unsigned int length, const char *change,
                         const char *made, unsigned int way)
{
    static double s_cells[2][PIECES_CELL_DOUBLES];
    static Reddo2dSkeletonPiece s_own[PIECES_MOST];
    Reddo2dSkeleton live;
    Reddo2dSkeleton fresh;
    // the text is below PIECES_TEXT bytes
    const unsigned int after = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = made, .cap = PIECES_TEXT);
    if ((pieces->count > PIECES_MOST) || !pieces_read(text, length, &live, s_cells[0]) ||
        !pieces_read(made, after, &fresh, s_cells[1]))
    {
        return 0;
    }
    for (unsigned long long at = 0ULL; at < pieces->count; at += 1ULL)
    {
        (void)platform_array_read(pieces, at, &s_own[at]);
    }
    const unsigned int answer =
        EMBED_CALL(reddo2d_skeleton.pieces_put, Reddo2dSkeletonCfg, .skeleton = &live, .pieces_read = s_own,
                   // the pieces are at most PIECES_MOST
                   .pieces_count = (unsigned int)pieces->count, .text = change, .way = way, .owner = g_view_owner);
    s_pieces_put += (answer == REDDO2D_READ) ? 1u : 0u;
    s_pieces_left += (answer == REDDO2D_READ) ? 0u : 1u;
    return (answer != REDDO2D_READ) || skeleton_same(&live, &fresh);
}

// a text whose lines an edit asks for, and the count of the lines that it gave
typedef struct
{
    const char *text;
    embed_word length;
    unsigned int *given;
} PiecesLines;

// the lines of the text of a PiecesLines, as a view gives them: 1, or 0 for a line past the text
static int pieces_line_read(const Reddo2dSkeletonLinesCfg *args)
{
    const PiecesLines *const lines = (const PiecesLines *)args->context;
    const embed_word from = pieces_passed(lines->text, lines->length, 0u, args->first - 1u);
    const embed_word to = pieces_passed(lines->text, lines->length, from, args->last - args->first + 1u);
    if ((args->first == 0u) || (args->last < args->first) || (to == from))
    {
        return 0;
    }
    const embed_word end = (lines->text[to - 1u] == '\n') ? 1u : 0u;
    (void)mmgr_line_put_n(args->out, lines->text + from, to - from - end);
    *lines->given += args->last - args->first + 1u;
    return 1;
}

// The skeleton of a long animation into `skeleton`, and its text into `lines` with the count `given`. The bone 2 has
// one key in the middle, and the two events have one key each at one time. The bone 1 has each other key. 1, or 0 where
// the text does not read
static int pieces_long_read(Reddo2dSkeleton *skeleton, PiecesLines *lines, unsigned int *given)
{
    static char s_long[LONG_TEXT];
    static double s_cells[PIECES_CELL_DOUBLES];
    VerbaLinea text = mmgr_line_over(s_long, EMBED_SIZEOF(s_long));
    mmgr_line_put(&text, "skeleton l\nbone root\nbone root.a\nbone root.b\nevent step\nevent stop\nanimation walk\n");
    for (unsigned int time = 1u; time <= LONG_KEYS; time += 1u)
    {
        mmgr_line_put(&text, "time ");
        mmgr_line_decimal(&text, time, 1u);
        const char *const key = (time == (LONG_KEYS / 4u)) ? "\nevent step\nevent stop\n" : "\nroot.a.rotate(deg 1)\n";
        mmgr_line_put(&text, (time == (LONG_KEYS / 2u)) ? "\nroot.b.rotate(deg 1)\n" : key);
    }
    mmgr_line_put(&text, "end\n");
    // the text is below LONG_TEXT bytes
    const unsigned int length = (unsigned int)text.at;
    *lines = (PiecesLines){.text = s_long, .length = length, .given = given};
    return (mmgr_line_finish(&text) != EMBED_FALSE) && pieces_read(s_long, length, skeleton, s_cells);
}

// whether the pieces `one` of the text `one_text` are the pieces `other` of the text `other_text`
static int pieces_same(const PlatformArray *one, const char *one_text, const PlatformArray *other,
                       const char *other_text)
{
    int same = one->count == other->count;
    for (unsigned long long at = 0ULL; same && (at < one->count); at += 1ULL)
    {
        Reddo2dSkeletonPiece own;
        Reddo2dSkeletonPiece held;
        same = platform_array_read(one, at, &own) && platform_array_read(other, at, &held) && (own.line == held.line) &&
               (own.out == held.out) && (own.bytes == held.bytes) &&
               bytes_same(one_text + own.from, other_text + held.from, own.bytes);
    }
    return same;
}

// The change of the edit `edit` with the arguments `args`, which have the whole text, against the same change from the
// lines that the edit asks for. Its pieces give the text `made`, and the skeleton of that text. `way` is what they do
static inline void pieces_carried_by(int (*edit)(const Reddo2dEditCfg *args), const Reddo2dEditCfg *args,
                                     const char *made, unsigned int way)
{
    static char s_whole[PIECES_TEXT];
    static char s_asked[PIECES_TEXT];
    static PlatformArray s_own;
    unsigned int places[2] = {0u, 0u};
    unsigned int line = 0u;
    unsigned int given = 0u;
    const PiecesLines lines = {.text = args->text, .length = args->length, .given = &given};
    VerbaLinea whole = mmgr_line_over(s_whole, EMBED_SIZEOF(s_whole));
    VerbaLinea asked;
    pieces_out_begun(&asked, s_asked, EMBED_SIZEOF(s_asked));
    PlatformArray *const pieces = pieces_begun();
    platform_array_begun(&s_own, EMBED_SIZEOF(Reddo2dSkeletonPiece), platform_owner_place(g_view_owner),
                         PLATFORM_TIER_MOVABLE);
    Reddo2dEditCfg own = *args;
    own.out = &whole;
    own.places_out = places;
    own.lines_out = &line;
    own.pieces_out = pieces;
    const int put = edit(&own);
    const unsigned int first = line;
    own.text = EMBED_NULL;
    own.length = 0u;
    own.lines = pieces_line_read;
    own.context = &lines;
    own.out = &asked;
    own.pieces_out = &s_own;
    cli_check(put && edit(&own) && (line == first) && pieces_same(pieces, s_whole, &s_own, s_asked),
              "the change from the lines that the edit asks for has the same pieces");
    cli_check(pieces_give(pieces, args->text, args->length, s_whole, made), "the pieces alone give the same text");
    cli_check(pieces_follow(pieces, args->text, args->length, s_whole, made, way),
              "the pieces put into the skeleton give that of the new text");
    platform_array_ended(&s_own);
}

// the same for an edit that keeps the line of each record
static inline void pieces_carried(int (*edit)(const Reddo2dEditCfg *args), const Reddo2dEditCfg *args, const char *made)
{
    pieces_carried_by(edit, args, made, REDDO2D_PIECES_RENAME);
}

#endif

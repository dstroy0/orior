// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123'\n'gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_press.c: the lines of a text as they were at the press of a drag. The edit of each move asks for the same
// lines in the same order. Thus the press holds the lines that the drag changes, and no other line of the text.
//
// The lines grow through the first move and outlast its call, and thus they are on the movable tier
#include "skeleton_press.h"

#include "../../../includes/platform/platform.h"
#include "../../../includes/reddo/reddo2d/dopesheet_edit.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "skeleton_editor.h"
#include "skeleton_text.h"

// Some lines of the press: their piece, with the lines in the text at the press and their bytes in the text of the
// press. Then come the count of the lines that the view has for them now, and the count after the run on its way
typedef struct
{
    Reddo2dSkeletonPiece piece;
    unsigned int now;
    unsigned int after;
} PressLines;

// The press: the bytes of its lines, a PressLines for each part of them, and the part that the next ask is for
typedef struct
{
    PlatformText text;
    PlatformArray parts;
    unsigned long long next;
    int held;
} SkeletonPress;

// only the thread of the window reads and writes it
static SkeletonPress s_press;

void skeleton_press_begun(void)
{
    skeleton_press_ended();
    const unsigned int place = platform_owner_place(g_skeleton_owner);
    platform_text_begun(&s_press.text, REDDO2D_FILE_BYTES, place, PLATFORM_TIER_MOVABLE);
    platform_array_begun(&s_press.parts, EMBED_SIZEOF(PressLines), place, PLATFORM_TIER_MOVABLE);
    s_press.next = 0ULL;
    s_press.held = 1;
}

void skeleton_press_ended(void)
{
    if (s_press.held)
    {
        platform_text_ended(&s_press.text);
        platform_array_ended(&s_press.parts);
        s_press.held = 0;
    }
}

// The part of the lines from `first` to `last` into `part`: 1, or 0 where the press does not have it. A move asks for
// the parts in the order of the first one, and thus the next part is the first look
static int press_found(unsigned int first, unsigned int last, PressLines *part)
{
    const unsigned long long count = s_press.parts.count;
    int found = 0;
    for (unsigned long long step = 0ULL; !found && (step < count); step += 1ULL)
    {
        const unsigned long long at = (s_press.next + step) % count;
        found = platform_array_read(&s_press.parts, at, part) && (part->piece.line == first) &&
                (part->piece.out == ((last - first) + 1u));
        s_press.next = found ? (at + 1ULL) : s_press.next;
    }
    return found;
}

// the lines from `first` to `last` of the press taken from the view `key` into `part`: 1, or 0 where they do not read
static int press_taken(const char *key, unsigned int first, unsigned int last, PressLines *part)
{
    // the drag did not change these lines, but those before them can have another count now
    unsigned int moved = 0u;
    for (unsigned long long at = 0ULL; at < s_press.parts.count; at += 1ULL)
    {
        PressLines own;
        const int before = platform_array_read(&s_press.parts, at, &own) && (own.piece.line < first);
        // the sum wraps below 0 as unsigned, and a line plus the sum wraps back
        moved += before ? (own.now - own.piece.out) : 0u;
    }
    const unsigned long long from = platform_text_size(&s_press.text);
    const int read = EMBED_CALL(skeleton_text_lines, Reddo2dSkeletonLinesCfg, .context = key, .first = first + moved,
                                .last = last + moved, .out = &s_press.text.line);
    mmgr_line_ch(&s_press.text.line, '\n');
    const unsigned int count = (last - first) + 1u;
    *part = (PressLines){.piece = {.line = first,
                                   .out = count,
                                   // a text under REDDO2D_FILE_BYTES fits an embed_word
                                   .from = (embed_word)from,
                                   .bytes = (embed_word)(platform_text_size(&s_press.text) - from)},
                         .now = count,
                         .after = count};
    const int whole =
        read && (mmgr_line_ok(&s_press.text.line) != EMBED_FALSE) && platform_array_appended(&s_press.parts, part);
    if (!whole)
    {
        platform_text_cut(&s_press.text, from);
    }
    return whole;
}

// The `bytes` bytes from `from` on of the text of the press onto `out`: 1, or 0 where the pool has no room
static int press_put(embed_word from, embed_word bytes, VerbaLinea *out)
{
    char *const cell = g_platform_guard->temporary_buf_alloc(bytes + 1u, g_skeleton_owner);
    const int read = (cell != EMBED_NULL) && platform_text_read(&s_press.text, from, cell, bytes);
    (void)mmgr_line_put_n(out, cell, read ? bytes : 0u);
    if (cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(cell, g_skeleton_owner);
    }
    return read;
}

int skeleton_press_lines(const Reddo2dSkeletonLinesCfg *args)
{
    PressLines part;
    // the last line of an ask has no line end
    return s_press.held && (args->first != 0u) && (args->last >= args->first) &&
           (press_found(args->first, args->last, &part) ||
            press_taken((const char *)args->context, args->first, args->last, &part)) &&
           press_put(part.piece.from, part.piece.bytes - 1u, args->out);
}

static int press_order(const void *left, const void *right)
{
    const unsigned int one = ((const PressLines *)left)->piece.line;
    const unsigned int other = ((const PressLines *)right)->piece.line;
    return (int)(one > other) - (int)(one < other);
}

// The parts at `parts` onto `text` and into `pieces`, each with the bytes of its piece of the run `run`, or else with
// those of the press. The `made` pieces of the run at `own` are in the order of the text, and so are the parts. 1, or 0
// for no room
static int press_pieces_put(const R2dSkeletonRun *run, const Reddo2dSkeletonPiece *own, PressLines *parts,
                            PlatformText *text, PlatformArray *pieces)
{
    unsigned long long next = 0ULL;
    unsigned int moved = 0u;
    int whole = 1;
    for (unsigned long long at = 0ULL; whole && (at < s_press.parts.count); at += 1ULL)
    {
        PressLines *const part = &parts[at];
        const int changes = (next < run->pieces.count) && (own[next].line == part->piece.line);
        const Reddo2dSkeletonPiece from = changes ? own[next] : part->piece;
        Reddo2dSkeletonPiece piece = {.line = part->piece.line + moved,
                                      .out = part->now,
                                      // a text under REDDO2D_FILE_BYTES fits an embed_word
                                      .from = (embed_word)platform_text_size(text),
                                      .bytes = from.bytes};
        if (changes)
        {
            (void)mmgr_line_put_n(&text->line, run->cell + from.from, from.bytes);
            unsigned long long units = 0ULL;
            // each line of a piece has its line end, and the lines of a text fit an unsigned int
            part->after =
                (unsigned int)EMBED_CALL(r2d_skeleton_run.end, R2dSkeletonRunCfg, .text = run->cell + from.from,
                                         .length = from.bytes, .units_out = &units);
            next += 1ULL;
        }
        else
        {
            whole = press_put(from.from, from.bytes, &text->line);
            part->after = part->piece.out;
        }
        // the sum wraps below 0 as unsigned, and a line plus the sum wraps back
        moved += part->now - part->piece.out;
        whole = whole && platform_array_appended(pieces, &piece) && platform_array_written(&s_press.parts, at, part);
    }
    return whole && (next == run->pieces.count) && (mmgr_line_ok(&text->line) != EMBED_FALSE);
}

int skeleton_press_turned(R2dSkeletonRun *run)
{
    s_press.next = 0ULL;
    Reddo2dSkeletonPiece *const own = dopesheet_array_copied(&run->pieces, run->owner);
    PressLines *const parts = dopesheet_array_copied(&s_press.parts, run->owner);
    PlatformText text;
    PlatformArray pieces;
    platform_text_begun(&text, REDDO2D_FILE_BYTES, platform_owner_place(run->owner), PLATFORM_TIER_MOVABLE);
    platform_array_begun(&pieces, EMBED_SIZEOF(Reddo2dSkeletonPiece), platform_owner_place(run->owner),
                         PLATFORM_TIER_MOVABLE);
    // the parts of a press are below the lines of its text
    const int made = (own != EMBED_NULL) && (parts != EMBED_NULL) &&
                     (statement_sorted(parts, (unsigned int)s_press.parts.count, EMBED_SIZEOF(PressLines), press_order,
                                       run->owner) == 0u) &&
                     press_pieces_put(run, own, parts, &text, &pieces);
    if (parts != EMBED_NULL)
    {
        g_platform_guard->buf_release(parts, run->owner);
    }
    if (own != EMBED_NULL)
    {
        g_platform_guard->buf_release(own, run->owner);
    }
    const unsigned int line = run->line;
    g_platform_guard->buf_release(run->cell, run->owner);
    platform_array_ended(&run->pieces);
    run->pieces = pieces;
    const int filled =
        EMBED_CALL(r2d_skeleton_run.filled, R2dSkeletonRunCfg, .run = run, .text_out = &text, .made = made);
    run->line = filled ? line : 0u;
    return filled;
}

void skeleton_press_followed(void)
{
    for (unsigned long long at = 0ULL; at < s_press.parts.count; at += 1ULL)
    {
        PressLines part;
        if (platform_array_read(&s_press.parts, at, &part))
        {
            part.now = part.after;
            (void)platform_array_written(&s_press.parts, at, &part);
        }
    }
}

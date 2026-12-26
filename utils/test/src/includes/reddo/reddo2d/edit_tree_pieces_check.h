// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_tree_pieces_check.h: the pieces of the run of an edit of the tree, for the checks of those edits. The pieces
// alone, each in the place of its lines, must give the text that the whole run gives
#ifndef EDIT_TREE_PIECES_CHECK_H
#define EDIT_TREE_PIECES_CHECK_H
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/edit_tree.h"
#include "../../../ui/cli/cli_check.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#define PIECES_TEXT 16384u

// the pieces of the edit on show, begun with none
static PlatformArray *pieces_begun(void)
{
    static PlatformArray s_pieces;
    platform_array_ended(&s_pieces);
    platform_array_begun(&s_pieces, sizeof(Reddo2dEditTreePiece), platform_owner_place(g_view_owner),
                         PLATFORM_TIER_MOVABLE);
    return &s_pieces;
}

// The place after `lines` more lines of the `length` bytes at `text`, from the place `at` on
static size_t pieces_passed(const char *text, size_t length, size_t at, unsigned int lines)
{
    size_t next = at;
    for (unsigned int each = 0u; (each < lines) && (next < length); each += 1u)
    {
        const char *const end =
            EMBED_CALL(memor.chr, MemoriaCfg, .src = text + next, .val = '\n', .bytes = length - next);
        // the line end lies inside the text
        next = (end != NULL) ? ((size_t)(end - text) + 1u) : length;
    }
    return next;
}

// Whether the pieces `pieces` of the text `change` put into the `length` bytes at `text` give the text `made`. They lie
// in the order of the text, and no two of them take the same line
static int pieces_give(const PlatformArray *pieces, const char *text, size_t length, const char *change,
                       const char *made)
{
    static char s_put[PIECES_TEXT];
    VerbaLinea out = mmgr_line_over(s_put, sizeof(s_put));
    size_t at = 0u;
    unsigned int line = 1u;
    int fits = pieces->count != 0ULL;
    for (unsigned long long each = 0ULL; fits && (each < pieces->count); each += 1ULL)
    {
        Reddo2dEditTreePiece piece;
        fits = platform_array_read(pieces, each, &piece) && (piece.line >= line);
        if (fits)
        {
            const size_t from = pieces_passed(text, length, at, piece.line - line);
            (void)mmgr_line_put_n(&out, text + at, from - at);
            (void)mmgr_line_put_n(&out, change + piece.from, piece.bytes);
            at = pieces_passed(text, length, from, piece.out);
            line = piece.line + piece.out;
        }
    }
    (void)mmgr_line_put_n(&out, text + at, length - at);
    return fits && (mmgr_line_finish(&out) != EMBED_FALSE) &&
           (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_put, .other = made, .cap = PIECES_TEXT) != EMBED_FALSE);
}

#endif

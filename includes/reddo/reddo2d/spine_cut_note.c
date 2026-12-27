// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_cut_note.c: the notes of the cut of an atlas of Spine. Each pair of the atlas goes into a table at the count of
// the pairs. The table sorts by name, and the first pair of each name stays. Those sort by line and give one note each,
// as the notes of the members of a JSON do (spine_note.c). Each region with no size then gives a note. The cell of the
// table goes back before the call returns
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "spine_cut_internal.h"
#include "statement.h"

// a pair of an atlas: its name in the text of the atlas, and the line of its page or its region
typedef struct
{
    const char *word;
    unsigned int length;
    unsigned int line;
} SpineCutPair;

// the order of two pairs by the bytes of their names, then by their lines
static int spine_pair_order(const void *left, const void *right)
{
    const SpineCutPair *const one = (const SpineCutPair *)left;
    const SpineCutPair *const other = (const SpineCutPair *)right;
    const unsigned int shorter = (one->length < other->length) ? one->length : other->length;
    const int names = (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->word, .other = other->word, .bytes = shorter);
    const int lengths = (one->length < other->length) ? -1 : ((one->length > other->length) ? 1 : 0);
    const int lines = (one->line < other->line) ? -1 : ((one->line > other->line) ? 1 : 0);
    return (names != 0) ? names : ((lengths != 0) ? lengths : lines);
}

// the order of two pairs by their lines, then by the places of their names in the text
static int spine_pair_line_order(const void *left, const void *right)
{
    const SpineCutPair *const one = (const SpineCutPair *)left;
    const SpineCutPair *const other = (const SpineCutPair *)right;
    const int lines = (one->line < other->line) ? -1 : ((one->line > other->line) ? 1 : 0);
    const int places = (one->word < other->word) ? -1 : ((one->word > other->word) ? 1 : 0);
    return (lines != 0) ? lines : places;
}

// The note `text` for the line `line` of the atlas of the cut, with the `length` bytes at `name` after it. A note of
// the import begins with a line of the export, and 0 is none (spine.h)
static void spine_cut_note_put(const SpineCut *cut, unsigned int line, const char *text, const char *name,
                               embed_word length)
{
    const embed_word whole = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = cut->file, .cap = REDDO2D_ART_PATH);
    const embed_word slash = spine_cut_slash(cut->file, whole);
    VerbaLinea *const out = &cut->args->notes_out->line;
    mmgr_line_put(out, "0: ");
    mmgr_line_put(out, (slash == whole) ? cut->file : (cut->file + slash + 1u));
    mmgr_line_ch(out, ':');
    mmgr_line_decimal(out, line, 1u);
    mmgr_line_put(out, ": ");
    mmgr_line_put(out, text);
    mmgr_line_put(out, ": ");
    mmgr_line_put_n(out, name, length);
    mmgr_line_ch(out, '\n');
}

// The notes of the pairs of the atlas of the cut, one for each name. The answer is REDDO2D_READ or REDDO2D_NO_CELL
static unsigned int spine_cut_pairs_noted(const SpineCut *cut, const char *text)
{
    const CellOwner *const owner = cut->args->owner;
    const unsigned int count = cut->atlas.pairs_count;
    if (count == 0u)
    {
        return REDDO2D_READ;
    }
    // each pair is a line of a text below REDDO2D_FILE_BYTES, and so the bytes of the table fit a size
    SpineCutPair *const pairs =
        (SpineCutPair *)g_platform_guard->temporary_buf_alloc((embed_word)count * EMBED_SIZEOF(SpineCutPair), owner);
    if (pairs == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const Reddo2dAtlasPair *const pair = &cut->atlas.pairs[at];
        pairs[at] = (SpineCutPair){.word = text + pair->name[0], .length = pair->name[1], .line = pair->line};
    }
    unsigned int answer =
        (statement_sorted(pairs, count, EMBED_SIZEOF(SpineCutPair), spine_pair_order, owner) == REDDO2D_NONE)
            ? REDDO2D_NO_CELL
            : REDDO2D_READ;
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const embed_bool again = (kept != 0u) && (pairs[at].length == pairs[kept - 1u].length) &&
                                 (EMBED_CALL(memor.cmp, MemoriaCfg, .src = pairs[at].word,
                                             .other = pairs[kept - 1u].word, .bytes = pairs[at].length) == 0);
        if (!again)
        {
            pairs[kept] = pairs[at];
            kept += 1u;
        }
    }
    answer = ((answer == REDDO2D_READ) &&
              (statement_sorted(pairs, kept, EMBED_SIZEOF(SpineCutPair), spine_pair_line_order, owner) == REDDO2D_NONE))
                 ? REDDO2D_NO_CELL
                 : answer;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < kept); at += 1u)
    {
        spine_cut_note_put(cut, pairs[at].line, "a value that the import does not know", pairs[at].word,
                           pairs[at].length);
    }
    g_platform_guard->buf_release(pairs, owner);
    return answer;
}

unsigned int spine_cut_noted(const SpineCut *cut, const char *text)
{
    if (cut->args->notes_out == EMBED_NULL)
    {
        return REDDO2D_READ;
    }
    const unsigned int answer = spine_cut_pairs_noted(cut, text);
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < cut->atlas.regions_count); at += 1u)
    {
        const Reddo2dAtlasRegion *const region = &cut->atlas.regions[at];
        if (spine_cut_unsized(region))
        {
            spine_cut_note_put(
                cut, region->line, "a region with no size has no image", region->name,
                EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = region->name, .cap = REDDO2D_CHAIN_BYTES));
        }
    }
    return answer;
}

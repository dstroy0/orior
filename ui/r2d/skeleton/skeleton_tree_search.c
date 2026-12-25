// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_tree_search.c: the text search of the tree. Each name is one line of a text, and the find of the document
// finds the lines
#include "skeleton_tree_search.h"

#include "../../../includes/develop/editor/document.h"
#include "../../../includes/platform/platform.h"
#include "../../../includes/text/text.h"

#include "cellularum_laboro/cellularum_laboro.h"

// the characters with a use in the text of a search, and those that a regular expression has a use for
#define SEARCH_WILD "*?\\"
#define SEARCH_SIGNS "*?\\.+^${}()|[]"
#define SEARCH_ESCAPED "*?/\\"

// the wildcards of the text `text`, `length` bytes, written into `line` as a regular expression
static void tree_search_wild(const char *text, unsigned long long length, VerbaLinea *line)
{
    unsigned long long at = 0ULL;
    while (at < length)
    {
        const unsigned long long run =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text + at, .cap = length - at, .other = SEARCH_SIGNS);
        mmgr_line_put_n(line, text + at, run);
        at += run;
        if (at >= length)
        {
            continue;
        }
        const char sign = text[at];
        const int escapes = (sign == '\\') && ((at + 1ULL) < length) &&
                            (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + at + 1ULL, .cap = 1ULL,
                                        .other = SEARCH_ESCAPED) == 1ULL);
        if (!escapes && ((sign == '*') || (sign == '?')))
        {
            mmgr_line_put(line, (sign == '*') ? ".*" : ".");
        }
        else
        {
            mmgr_line_ch(line, '\\');
            mmgr_line_ch(line, escapes ? text[at + 1ULL] : sign);
        }
        at += escapes ? 2ULL : 1ULL;
    }
}

// the row of the match, whose line among the names is its place in the tree
static void tree_match_read(const Found3Cfg *args)
{
    unsigned int *const matched = (unsigned int *)args->context;
    matched[args->line] = 1u;
}

// 1 where a search looks at the name of the row `row`
static int tree_row_searched(const R2dSkeletonTreeRow *row)
{
    return (row->kind != REDDO2D_TREE_GROUP) && (row->kind != REDDO2D_TREE_DRAWN) && (row->kind != REDDO2D_TREE_FOLDER);
}

int r2d_skeleton_tree_search_matched(const R2dSkeletonTreeSearchCfg *args)
{
    unsigned long long bytes = 1ULL;
    for (unsigned int at = 0u; at < args->rows; at += 1u)
    {
        args->matched_out[at] = 0u;
        bytes +=
            1ULL + EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->rows_read[at].name, .cap = REDDO2D_CHAIN_BYTES);
    }
    const unsigned long long length = args->length;
    if ((length == 0ULL) || (args->rows == 0u) || (length >= R2D_SKELETON_SEARCH_BYTES))
    {
        return length < R2D_SKELETON_SEARCH_BYTES;
    }
    // the starts and the lengths of the lines come first in the cell, then the units, and then the names
    const unsigned long long places = (unsigned long long)args->rows * sizeof(unsigned long long);
    const unsigned long long units = bytes * sizeof(unsigned short);
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc((2ULL * places) + units + bytes, args->owner);
    if (cell == NULL)
    {
        return 1;
    }
    char *const names = (char *)(cell + (2ULL * places) + units);
    VerbaLinea line = mmgr_line_over(names, bytes);
    for (unsigned int at = 0u; at < args->rows; at += 1u)
    {
        const R2dSkeletonTreeRow *const row = &args->rows_read[at];
        mmgr_line_put(&line, tree_row_searched(row) ? row->name : "");
        // the last name has no newline after it, and thus each line is a row
        if ((at + 1u) < args->rows)
        {
            mmgr_line_ch(&line, '\n');
        }
    }
    const unsigned long long size = mmgr_line_finish(&line);
    Lines lines = {.unit = (unsigned short *)(void *)(cell + (2ULL * places)),
                   .units_max = bytes,
                   .start = (unsigned long long *)(void *)cell,
                   .length = (unsigned long long *)(void *)(cell + places),
                   .lines_max = args->rows};
    EMBED_CALL(document_text_size.lines_get, DocumentTextSizeCfg, .text = names, .size = size, .lines_out = &lines);
    const char *const text = args->text;
    const int slashed =
        (length > 2ULL) && (text[0] == '/') && (text[length - 1ULL] == '/') && (text[length - 2ULL] != '\\');
    const int wild = !slashed && (EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text, .cap = length,
                                             .other = SEARCH_WILD) != length);
    char source[2u * R2D_SKELETON_SEARCH_BYTES];
    VerbaLinea pattern = mmgr_line_over(source, sizeof(source));
    if (wild)
    {
        tree_search_wild(text, length, &pattern);
    }
    else
    {
        mmgr_line_put_n(&pattern, text + (slashed ? 1 : 0), length - (slashed ? 2ULL : 0ULL));
    }
    (void)mmgr_line_finish(&pattern);
    char reason[R2D_SKELETON_SEARCH_BYTES];
    VerbaLinea refusal = mmgr_line_over(reason, sizeof(reason));
    const DocNeedle needle = {.query = source, .regex = slashed || wild};
    // a name has a match at each of its characters at the most
    const int reads =
        EMBED_CALL(document_lines.find_each, DocumentLinesCfg, .lines = &lines, .needle = &needle, .max = bytes,
                   .err_msg = &refusal, .each = tree_match_read, .context = args->matched_out);
    g_platform_guard->buf_release(cell, args->owner);
    return reads;
}

unsigned int r2d_skeleton_tree_search_stepped(const R2dSkeletonTreeSearchCfg *args)
{
    const unsigned int rows = args->rows;
    // from no row, the first step takes the first row of the tree, or the last one
    unsigned int row = (args->at < rows) ? args->at : (args->forward ? (rows - 1u) : 0u);
    for (unsigned int count = 0u; count < rows; count += 1u)
    {
        const unsigned int after = ((row + 1u) < rows) ? (row + 1u) : 0u;
        const unsigned int before = (row != 0u) ? (row - 1u) : (rows - 1u);
        row = args->forward ? after : before;
        if ((args->rows_read[row].matched != 0u) && (args->rows_read[row].out == 0u))
        {
            return row;
        }
    }
    return REDDO2D_NONE;
}

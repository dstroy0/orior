// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_tree_search.c: the text search of the tree. The text becomes one regular expression, and a name matches
// where the expression matches a part of it
#include "skeleton_tree_search.h"

#include "../../../includes/platform/platform.h"
#include "../../../includes/text/regexp/regexp.h"

#include "cellularum_laboro/cellularum_laboro.h"

// The characters that a regular expression has a use for, and those that a backslash takes as themselves in the text of
// a search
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

// 1 where a search looks at the name of the row `row`
static int tree_row_searched(const R2dSkeletonTreeRow *row)
{
    return (row->kind != REDDO2D_TREE_GROUP) && (row->kind != REDDO2D_TREE_DRAWN) && (row->kind != REDDO2D_TREE_FOLDER);
}

// 1 where `regexp` matches a character or more of the name `name`
static int tree_name_matched(const Regexp *regexp, const char *name)
{
    // a name has no more characters than bytes
    unsigned int characters[REDDO2D_CHAIN_BYTES];
    const unsigned long long size = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES);
    const unsigned long long count = EMBED_CALL(regexp_text.characters, RegexpTextCfg, .text = name, .size = size,
                                                .characters = characters, .capacity_u64 = REDDO2D_CHAIN_BYTES);
    int matched = 0;
    for (unsigned long long at = 0ULL; !matched && (at < count); at += 1ULL)
    {
        RegexpSpan groups[REGEXP_GROUPS + 1u];
        matched = EMBED_CALL(regexp_text_u_32s.match_into, RegexpTextU32sCfg, .regexp = regexp, .text_u32s = characters,
                             .length = count, .at = at, .groups = groups) &&
                  (groups[0].to > groups[0].from);
    }
    return matched;
}

int r2d_skeleton_tree_search_matched(const R2dSkeletonTreeSearchCfg *args)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->matched_out, .val = 0,
               .bytes = (embed_word)args->rows * EMBED_SIZEOF(*args->matched_out));
    const unsigned long long length = args->length;
    if ((length == 0ULL) || (args->rows == 0u) || (length >= R2D_SKELETON_SEARCH_BYTES))
    {
        return length < R2D_SKELETON_SEARCH_BYTES;
    }
    RegexpWorkState *const work = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(RegexpWorkState), args->owner);
    if (work == EMBED_NULL)
    {
        return 1;
    }
    const char *const text = args->text;
    const int slashed =
        (length > 2ULL) && (text[0] == '/') && (text[length - 1ULL] == '/') && (text[length - 2ULL] != '\\');
    char source[2u * R2D_SKELETON_SEARCH_BYTES];
    VerbaLinea pattern = mmgr_line_over(source, EMBED_SIZEOF(source));
    if (slashed)
    {
        mmgr_line_put_n(&pattern, text + 1, length - 2ULL);
    }
    else
    {
        tree_search_wild(text, length, &pattern);
    }
    (void)mmgr_line_finish(&pattern);
    // an expression that reads only with no `u` reads as the find of a page reads one
    static const char *const s_flags[] = {"iu", "i"};
    Regexp regexp;
    int reads = 0;
    for (unsigned int at = 0u; !reads && (at < 2u); at += 1u)
    {
        char reason[R2D_SKELETON_SEARCH_BYTES];
        VerbaLinea refusal = mmgr_line_over(reason, EMBED_SIZEOF(reason));
        EMBED_CALL(regexp_capacity.capacity, RegexpWorkStateCfg, .regexp_out = &regexp, .work_state = work);
        reads = EMBED_CALL(regexp_source.read, RegexpSourceCfg, .regexp_out = &regexp, .source = source,
                           .flags = s_flags[at], .err_msg = &refusal);
    }
    for (unsigned int at = 0u; reads && (at < args->rows); at += 1u)
    {
        const R2dSkeletonTreeRow *const row = &args->rows_read[at];
        args->matched_out[at] = (tree_row_searched(row) && tree_name_matched(&regexp, row->name)) ? 1u : 0u;
    }
    g_platform_guard->buf_release(work, args->owner);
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

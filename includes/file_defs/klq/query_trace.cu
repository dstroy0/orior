// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// query_trace.cu: the trace's flags read from their table, and a word of them written back by name
#include "../../platform/platform.h"
#include "../../text/parsers/tree_folder.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "query_trace.h"

// the order of the texts `left` and `right`, each read to its terminator or to `cap`: below 0 where `left`
// comes first, 0 where they are the same, above 0 where `right` does
static inline int query_trace_text_order(const char *left, const char *right, embed_word cap)
{
    const embed_word left_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = left, .cap = cap);
    const embed_word right_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = right, .cap = cap);
    const embed_word shorter = (left_length < right_length) ? left_length : right_length;
    const embed_word reach = (shorter < cap) ? (shorter + 1u) : cap;
    const embed_word differs =
        EMBED_CALL(cellul.diff, CatenaFinitaCfg, .src = left, .cap = reach, .other = right, .ci = EMBED_FALSE);
    if (differs >= reach)
    {
        return 0;
    }
    // a byte of a text read as unsigned, and its order as a signed count
    return (int)(unsigned char)left[differs] - (int)(unsigned char)right[differs];
}

int query_trace_path(char *path, embed_word bytes)
{
    return tree_folder_from(__FILE__, 1u, "klq/query_trace.tsv", path, bytes);
}

// the `length` bytes at `cell` copied into `out`, `bytes` of it, terminated: 1 where they fit
static int query_trace_copied(const char *cell, embed_word length, char *out, embed_word bytes)
{
    VerbaLinea line = mmgr_line_over(out, bytes);
    (void)mmgr_line_put_n(&line, cell, length);
    return (mmgr_line_finish(&line) == length) && (mmgr_line_ok(&line) != 0);
}

// the place of `character` in the `length` bytes at `text`, or `length` where it is not there
static embed_word query_trace_find(const char *text, embed_word length, char character)
{
    const char *const found =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text, .cap = length, .byte = (embed_u8)character);
    // a byte found lies inside the text, at or past its start
    return ((found != NULL) && (found < (text + length))) ? (embed_word)(found - text) : length;
}

// One line of the table, the `length` bytes at `line`, read onto the end of `trace`. 1, or 0 where it gives no flag
// of one bit, one two names share, or a name or gloss past its bytes
static int query_trace_line(const char *line, embed_word length, unsigned long long *seen_bits, QueryTrace *trace)
{
    const embed_word name_at = query_trace_find(line, length, '\t');
    const embed_word name_length =
        (name_at < length) ? query_trace_find(&line[name_at + 1u], length - name_at - 1u, '\t') : 0u;
    const embed_word gloss_at = name_at + 1u + name_length;
    char flag_text[32];
    QueryTraceFlag *const made = &trace->flags[(trace->count < QUERY_TRACE_FLAGS_MAX) ? trace->count : 0u];
    const int cut =
        (name_at < length) && (trace->count < QUERY_TRACE_FLAGS_MAX) &&
        query_trace_copied(line, name_at, flag_text, sizeof(flag_text)) &&
        query_trace_copied(&line[name_at + 1u], name_length, made->name, sizeof(made->name)) &&
        query_trace_copied((gloss_at < length) ? &line[gloss_at + 1u] : "",
                           (gloss_at < length) ? (length - gloss_at - 1u) : 0u, made->gloss, sizeof(made->gloss));
    const unsigned long long word = (cut != 0)
                                        ? (unsigned long long)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg,
                                                                         .src = flag_text, .end = NULL, .base = 16u)
                                        : 0ULL;
    const int fresh = (cut != 0) && (made->name[0] != '\0') && (query_trace_flag(trace, made->name) == 0ULL);
    if ((fresh == 0) || (word == 0ULL) || ((word & (word - 1ULL)) != 0ULL) || ((*seen_bits & word) != 0ULL))
    {
        return 0;
    }
    *seen_bits |= word;
    made->word = word;
    trace->count += 1u;
    return 1;
}

int query_trace_read(const char *path, QueryTrace *trace, VerbaLinea *error)
{
    trace->count = 0u;
    unsigned long long size = 0ULL;
    char *const cell =
        (platform_file_size(path, &size) != 0)
            ? (char *)platform_cell_taken(size + 1ULL, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
            : NULL;
    unsigned long long read = 0ULL;
    if ((cell == NULL) || (platform_file_read(path, cell, size, &read) == 0))
    {
        platform_cell_released(cell, platform_place_g_program_owner);
        mmgr_line_put(error, path);
        mmgr_line_put(error, " could not be opened");
        return 0;
    }
    cell[read] = '\0';
    unsigned int number = 0u;
    unsigned long long seen_bits = 0ULL;
    embed_word at = 0u;
    int ok = 1;
    while ((ok != 0) && (at < read))
    {
        const embed_word end = at + query_trace_find(&cell[at], (embed_word)read - at, '\n');
        number += 1u;
        // a line's carriage return before its newline is not of the line
        const embed_word length = ((end > at) && (cell[end - 1u] == '\r')) ? (end - at - 1u) : (end - at);
        const int skipped = (number == 1u) || (length == 0u) || (cell[at] == '#');
        ok = skipped || query_trace_line(&cell[at], length, &seen_bits, trace);
        at = end + 1u;
    }
    platform_cell_released(cell, platform_place_g_program_owner);
    if (ok == 0)
    {
        mmgr_line_put(error, path);
        mmgr_line_ch(error, ':');
        mmgr_line_decimal(error, number, 1u);
        mmgr_line_put(error, ": a flag of more than one bit, or one bit or one name twice");
        return 0;
    }
    return 1;
}

unsigned long long query_trace_flag(const QueryTrace *trace, const char *name)
{
    for (unsigned int at = 0u; at < trace->count; at += 1u)
    {
        if (query_trace_text_order(trace->flags[at].name, name, PLATFORM_TEXT_TO_TERMINATOR) == 0)
        {
            return trace->flags[at].word;
        }
    }
    return 0ULL;
}

void query_trace_names(const QueryTrace *trace, unsigned long long word, VerbaLinea *names)
{
    int first = 1;
    for (unsigned int at = 0u; at < trace->count; at += 1u)
    {
        if ((word & trace->flags[at].word) != 0ULL)
        {
            mmgr_line_put(names, (first != 0) ? "" : " ");
            mmgr_line_put(names, trace->flags[at].name);
            first = 0;
        }
    }
}

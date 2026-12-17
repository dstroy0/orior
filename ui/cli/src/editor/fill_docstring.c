// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// fill_docstring.c: the paragraph of a Python docstring. The call finds the triple-quoted strings from the text's first
// line, and takes the first that contains the cursor's line. Its paragraph is the lines around the cursor's that are
// neither blank nor its quotes alone. The closing quotes stay inside the margin: the last word goes down a line where
// they would not
#include "fill_internal.h"

// A triple-quoted string: its quote and its first and last lines
typedef struct
{
    const char *quote;
    unsigned int start;
    unsigned int end;
} CliFillString;

typedef struct
{
    const char *text;
    unsigned long long size;
    unsigned int at;
    CliFillString *found;
    const CliFillLine *line;
    const char *quote;
    CliFilled *filled;
    const char *lead;
    unsigned long long comment_prefix_size;
    unsigned long long start_of_words;
    unsigned int width;
} FillDocstringCtx;
// the first string from the text's first line that contains the line `at`: 1, or 0 where none does
EMBED_INLINE int docstring_around(const FillDocstringCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    unsigned int at = args->at;
    CliFillLine line = {0ULL, 0ULL, 0u};
    (void)EMBED_CALL(cli_fill_text_size_internal.line_at, CliFillTextSizeCtx, .text = text, .size = size, .index = 0u,
                     .line = &line);
    const char *open = NULL;
    unsigned int open_start = 0u;
    for (;;)
    {
        if ((line.index > at) && (open == NULL))
        {
            return 0;
        }
        unsigned long long rest = line.start;
        int going = 1;
        while (going)
        {
            unsigned long long place = 0ULL;
            const int closed = (open != NULL) && EMBED_CALL(cli_text_size_at.find, CliTextSizeAtCfg,
                                                            .text = text + rest, .length_value = line.end - rest,
                                                            .required = open, .size = 3u, .at_pointer = &place);
            if ((open != NULL) && !closed)
            {
                going = 0;
                continue;
            }
            // The walk ends at the top of the first line past `at` where no string is open. Thus a string that closes
            // here opened at or before `at`
            if (closed && (open_start <= at) && (at <= line.index)) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/6
            {
                args->found->quote = open;
                args->found->start = open_start;
                args->found->end = line.index;
                return 1;
            }
            if (closed)
            {
                open = NULL;
                rest += place + 3u;
                continue;
            }
            unsigned long long double_at = 0ULL;
            unsigned long long single_at = 0ULL;
            const int has_double =
                EMBED_CALL(cli_text_size_at.find, CliTextSizeAtCfg, .text = text + rest,
                           .length_value = line.end - rest, .required = "\"\"\"", .size = 3u, .at_pointer = &double_at);
            const int has_single =
                EMBED_CALL(cli_text_size_at.find, CliTextSizeAtCfg, .text = text + rest,
                           .length_value = line.end - rest, .required = "'''", .size = 3u, .at_pointer = &single_at);
            if (!has_double && !has_single)
            {
                going = 0;
                continue;
            }
            const int double_first = has_double && (!has_single || (double_at < single_at));
            open = double_first ? "\"\"\"" : "'''";
            open_start = line.index;
            rest += (double_first ? double_at : single_at) + 3u;
        }
        if (!EMBED_CALL(cli_fill_text_size_internal.after, CliFillTextSizeCtx, .text = text, .size = size,
                        .line = &line))
        {
            return 0;
        }
    }
}

// whether a line is blank or the quotes alone
EMBED_INLINE int docstring_blank(const FillDocstringCtx *args)
{
    const char *text = args->text;
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    EMBED_CALL(cli_text_size_from_u_64s.trim, CliTextSizeFromU64sCfg, .text = text + args->line->start,
               .size = args->line->end - args->line->start, .from_u64s = &from, .to_u64s = &to);
    return (to == from) ||
           ((to - from == 3u) &&
            (memor.cmp(&(MemoriaCfg){.src = text + args->line->start + from, .other = args->quote, .bytes = 3u}) == 0));
}

// the last line written, with its last word sent down a line under `lead` where the closing quotes would pass the
// margin. Its words start at `start_of_words`
EMBED_INLINE void docstring_close(const FillDocstringCtx *args)
{
    CliFilled *filled = args->filled;
    unsigned long long size = 0ULL;
    const char *const last = EMBED_CALL(cli_fill_filled_size_internal.filled_last, CliFillFilledSizeCtx,
                                        .filled_read = filled, .size_pointer = &size);
    unsigned long long space = 0ULL;
    // A line begins with its lead, `start_of_words` bytes on the last line, and only for a word that follows it. Thus
    // the last line is never shorter than its lead. A space past the lead is a space that the last search finds too
    if ((EMBED_CALL(cli_text_size_byte.characters, // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
                    CliTextSizeByteCfg, .text = last, .size = size) +
             3u <=
         args->width) ||
        (args->start_of_words > size) || // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
        !EMBED_CALL(cli_text_size_at.find, CliTextSizeAtCfg, .text = last + args->start_of_words,
                    .length_value = size - args->start_of_words, .required = " ", .size = 1u, .at_pointer = &space) ||
        !EMBED_CALL(cli_text_size_at.find_last, CliTextSizeAtCfg, .text = last, .length_value = size, .required = " ",
                    .size = 1u, .at_pointer = &space))
    {
        return;
    }
    VerbaLinea *const out = filled->out;
    const unsigned long long cut = filled->line_start + space;
    const unsigned long long word_text = size - space - 1u;
    const unsigned long long end = cut + 1u + args->comment_prefix_size + word_text;
    if (end >= out->capacity)
    {
        out->at = out->capacity;
        return;
    }
    memor.move_up(&(MemoriaCfg){.dst = out->out + cut + 1u + args->comment_prefix_size,
                                .src = out->out + cut + 1u,
                                .bytes = (embed_word)word_text});
    memor.cpy(
        &(MemoriaCfg){.dst = out->out + cut + 1u, .src = args->lead, .bytes = (embed_word)args->comment_prefix_size});
    out->out[cut] = '\n';
    out->at = end;
    filled->line_start = cut + 1u;
    filled->lines += 1u;
}

int cli_fill_docstring(const CliFillTextCtx *args)
{
    CliFillString string = {NULL, 0u, 0u};
    if (!EMBED_CALL(docstring_around, FillDocstringCtx, .text = args->text, .size = args->size, .at = args->at->index,
                    .found = &string) ||
        EMBED_CALL(docstring_blank, FillDocstringCtx, .text = args->text, .line = args->at, .quote = string.quote))
    {
        return 0;
    }
    CliFillLine first = *args->at;
    CliFillLine before = first;
    // a line past the string's first line has a line before it
    while ((first.index > string.start) &&
           EMBED_CALL(cli_fill_text_size_internal.before, CliFillTextSizeCtx, .text = args->text,
                      .line = &before) && // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
           !EMBED_CALL(docstring_blank, FillDocstringCtx, .text = args->text, .line = &before, .quote = string.quote))
    {
        first = before;
    }
    CliFillLine last = *args->at;
    CliFillLine after = last;
    // a line before the string's last line has a line after it
    while ((last.index < string.end) &&
           EMBED_CALL(cli_fill_text_size_internal.after, CliFillTextSizeCtx, .text = args->text, .size = args->size,
                      .line = &after) && // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
           !EMBED_CALL(docstring_blank, FillDocstringCtx, .text = args->text, .line = &after, .quote = string.quote))
    {
        last = after;
    }
    const char *const lead = args->text + first.start;
    const unsigned long long comment_prefix_size = EMBED_CALL(cli_text_size_from_u_64s.lead, CliTextSizeFromU64sCfg,
                                                              .text = lead, .size = first.end - first.start);
    unsigned long long opening = 0ULL;
    if (first.index == string.start)
    {
        // The string's first line holds its opening quotes after the whitespace at its start, where the walk found them
        if (!EMBED_CALL(cli_text_size_at.find, // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
                        CliTextSizeAtCfg, .text = lead + comment_prefix_size,
                        .length_value = first.end - first.start - comment_prefix_size, .required = string.quote,
                        .size = 3u, .at_pointer = &opening))
        {
            // GCOVR_EXCL_START
            return 0;
            // GCOVR_EXCL_STOP
        }
        opening += 3u;
    }
    const int closing = (last.index == string.end);
    // the texts that the call fills, one for each line from the first to the last, a cell of this call
    const unsigned int lines = last.index - first.index + 1u;
    char *const slices = g_platform_guard->temporary_buf_alloc(
        (unsigned long long)lines * (sizeof(const char *) + sizeof(unsigned long long)), g_cli_editor_owner);
    if (slices == NULL)
    {
        return 0;
    }
    // the texts' starts first, on a pointer's boundary, then their sizes
    const char **const slice_text = (const char **)(void *)slices;
    unsigned long long *const slice_size =
        (unsigned long long *)(void *)(slices + ((unsigned long long)lines * sizeof(const char *)));
    unsigned int count = 0u;
    // the loop leaves by its break at the last line, and so its count never reaches the lines
    for (CliFillLine line = first; count < lines;) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
    {
        unsigned long long from = 0ULL;
        unsigned long long to = 0ULL;
        EMBED_CALL(cli_text_size_from_u_64s.trim, CliTextSizeFromU64sCfg, .text = args->text + line.start,
                   .size = line.end - line.start, .from_u64s = &from, .to_u64s = &to);
        const char *body = args->text + line.start + from;
        unsigned long long body_size = to - from;
        if ((line.index == first.index) && (opening > 0u))
        {
            body += opening;
            body_size -= opening;
            const unsigned long long skipped =
                EMBED_CALL(cli_text_size_from_u_64s.lead, CliTextSizeFromU64sCfg, .text = body, .size = body_size);
            body += skipped;
            body_size -= skipped;
        }
        if ((line.index == last.index) && closing)
        {
            // A closing line with text after its quotes, as `"""doc"""  # noqa`, is no paragraph that the fill writes.
            // Its words would put that text inside the string, and the quotes again after it. The body holds the
            // closing quotes, and so it is never shorter than them
            if ((body_size < 3u) || // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
                (memor.cmp(&(MemoriaCfg){.src = body + body_size - 3u, .other = string.quote, .bytes = 3u}) != 0))
            {
                g_platform_guard->buf_release(slices, g_cli_editor_owner);
                return 0;
            }
            body_size -= 3u;
            body_size = EMBED_CALL(cli_text_size_byte.trimmed_end, CliTextSizeByteCfg, .text = body, .size = body_size);
        }
        slice_text[count] = body;
        slice_size[count] = body_size;
        count += 1u;
        // Each line before the last has a line after it, since the walk that found the last line passed it
        if ((line.index == last.index) || // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
            !EMBED_CALL(cli_fill_text_size_internal.after, CliFillTextSizeCtx, .text = args->text, .size = args->size,
                        .line = &line))
        {
            break;
        }
    }
    EMBED_CALL(cli_fill_filled_internal.words, CliFillFilledCtx, .filled = args->filled, .slice_text = slice_text,
               .slice_size = slice_size, .slice = 0u, .count = count, .first = lead,
               .first_size = comment_prefix_size + opening, .rest = lead, .remainder_size = comment_prefix_size,
               .width = args->width);
    g_platform_guard->buf_release(slices, g_cli_editor_owner);
    if (closing)
    {
        const unsigned long long start_of_words =
            (args->filled->lines == 1u) ? comment_prefix_size + opening : comment_prefix_size;
        EMBED_CALL(docstring_close, FillDocstringCtx, .filled = args->filled, .lead = lead,
                   .comment_prefix_size = comment_prefix_size, .start_of_words = start_of_words, .width = args->width);
        mmgr_line_put_n(args->filled->out, string.quote, 3u);
    }
    EMBED_CALL(cli_fill_text_filled_internal.edit_get, CliFillTextFilledCtx, .text = args->text,
               .first_fill_line_pointer = &first, .last = &last, .filled_read = args->filled, .edit = args->edit);
    return 1;
}

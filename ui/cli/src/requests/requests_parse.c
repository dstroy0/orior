// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// requests_parse.c: a file of requests read as JetBrains' HTTP Client writes one. That is each request from its line of
// `###` or the top of the file, and its name. Also its request line and the address that runs on under it, and its
// headers. Then its body or the file that the call reads it from. Last, the variables that the file sets. The call
// splits its lines as Rust's str::lines splits them, and trims white characters as Rust's str::trim trims them
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/text.h"
#include "requests_internal.h"

// the max lines of a file read, and the bytes that its pool reserves past twice the file's. Every stored text is of the
// file, and its address is the only one stored twice
#define CLI_REQUESTS_LINES (1u << 18u)
#define CLI_REQUESTS_POOL_MORE 64ULL

// Where each line of the file starts and ends, two cells of its count of lines. They are of one call of the parse, as
// two threads can parse at the same time
typedef struct
{
    unsigned long long *start;
    unsigned long long *end;
} RequestsLines;

typedef struct
{
    const char *text;
    unsigned long long line;
    unsigned long long start;
    unsigned long long end;
    const char *prefix;
    const char *word_text;
    unsigned long long size;
    CliRequestsParsed *parsed;
    char split;
    CliRequestsText *name;
    CliRequestsText *value;
    CliRequest *request;
    unsigned long long at;
    unsigned long long last;
    unsigned long long first;
    const RequestsLines *lines;
} RequestsParseCtx;
// whether line `line` is blank once trimmed
EMBED_INLINE int parse_blank(const RequestsParseCtx *args)
{
    const char *text = args->text;
    unsigned long long start = args->lines->start[args->line];
    unsigned long long end = args->lines->end[args->line];
    EMBED_CALL(cli_requests_text_start_internal.trim, CliRequestsTextStartCtx, .text = text, .start = &start,
               .end = &end);
    return start == end;
}

// whether `size` bytes from `start` begin with `prefix`
EMBED_INLINE int parse_begins(const RequestsParseCtx *args)
{
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = args->prefix, .cap = POOL_BYTES});
    return (args->end - args->start >= size) &&
           (memor.cmp(
                &(MemoriaCfg){.src = args->text + args->start, .other = args->prefix, .bytes = (embed_word)size}) == 0);
}

// whether a word is all capitals, as a method is
EMBED_INLINE int parse_is_method(const RequestsParseCtx *args)
{
    return (args->size > 0u) &&
           (cellul.span(&(CatenaFinitaCfg){
                .src = args->word_text, .cap = args->size, .other = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"}) == args->size);
}

// `size` bytes of `text` stored in the parse's pool: where they are, and the parse full where they do not fit
EMBED_INLINE CliRequestsText parse_store(const RequestsParseCtx *args)
{
    unsigned long long size = args->size;
    CliRequestsText text_span = {0ULL, 0ULL};
    if (args->parsed->used + size + 1u > args->parsed->text_capacity)
    {
        args->parsed->full = 1;
        return text_span;
    }
    text_span.at = args->parsed->used;
    text_span.size = size;
    memor.cpy(
        &(MemoriaCfg){.dst = args->parsed->text + args->parsed->used, .src = args->text, .bytes = (embed_word)size});
    args->parsed->text[args->parsed->used + size] = '\0';
    args->parsed->used += size + 1u;
    return text_span;
}

// a part of a line split at the first `split`, each side trimmed and stored: 1, or 0 where the part contains no `split`
EMBED_INLINE int parse_pair(const RequestsParseCtx *args)
{
    const char *text = args->text;
    unsigned long long start = args->start;
    unsigned long long end = args->end;
    CliRequestsText *name = args->name;
    CliRequestsText *value = args->value;
    const char *const at =
        memor.chr(&(MemoriaCfg){.src = text + start, .val = args->split, .bytes = (embed_word)(end - start)});
    if (at == EMBED_NULL)
    {
        return 0;
    }
    unsigned long long name_start = start;
    unsigned long long name_end = (unsigned long long)(at - text);
    unsigned long long value_start = name_end + 1u;
    unsigned long long value_end = end;
    EMBED_CALL(cli_requests_text_start_internal.trim, CliRequestsTextStartCtx, .text = text, .start = &name_start,
               .end = &name_end);
    EMBED_CALL(cli_requests_text_start_internal.trim, CliRequestsTextStartCtx, .text = text, .start = &value_start,
               .end = &value_end);
    *name = EMBED_CALL(parse_store, RequestsParseCtx, .parsed = args->parsed, .text = text + name_start,
                       .size = name_end - name_start);
    *value = EMBED_CALL(parse_store, RequestsParseCtx, .parsed = args->parsed, .text = text + value_start,
                        .size = value_end - value_start);
    return 1;
}

// a comment or a variable line before a request line, trimmed, read: the request's name, whether it follows
// redirects, or a variable of the file. 1 where the line is one of these
EMBED_INLINE int parse_head_line(const RequestsParseCtx *args)
{
    const char *text = args->text;
    unsigned long long start = args->start;
    unsigned long long end = args->end;
    if ((text[start] == '#') ||
        EMBED_CALL(parse_begins, RequestsParseCtx, .text = text, .start = start, .end = end, .prefix = "//"))
    {
        start += (text[start] == '#') ? 1u : 2u;
        EMBED_CALL(cli_requests_text_start_internal.trim, CliRequestsTextStartCtx, .text = text, .start = &start,
                   .end = &end);
        if (EMBED_CALL(parse_begins, RequestsParseCtx, .text = text, .start = start, .end = end, .prefix = "@name"))
        {
            start += 5u;
            EMBED_CALL(cli_requests_text_start_internal.trim, CliRequestsTextStartCtx, .text = text, .start = &start,
                       .end = &end);
            start = EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = text, .at = start,
                               .size = end, .set = "=");
            EMBED_CALL(cli_requests_text_start_internal.trim, CliRequestsTextStartCtx, .text = text, .start = &start,
                       .end = &end);
            args->request->name = EMBED_CALL(parse_store, RequestsParseCtx, .parsed = args->parsed,
                                             .text = text + start, .size = end - start);
        }
        else if ((end - start == 12u) && EMBED_CALL(parse_begins, RequestsParseCtx, .text = text, .start = start,
                                                    .end = end, .prefix = "@no-redirect"))
        {
            args->request->redirect = 0;
        }
        return 1;
    }
    if (text[start] != '@')
    {
        return 0;
    }
    CliRequestsText name = {0ULL, 0ULL};
    CliRequestsText value = {0ULL, 0ULL};
    if (EMBED_CALL(parse_pair, RequestsParseCtx, .parsed = args->parsed, .text = text, .start = start + 1u, .end = end,
                   .split = '=', .name = &name, .value = &value))
    {
        if (args->parsed->variables == CLI_REQUESTS_VARIABLES)
        {
            args->parsed->full = 1;
            return 1;
        }
        args->parsed->variable_name[args->parsed->variables] = name;
        args->parsed->variable_value[args->parsed->variables] = value;
        args->parsed->variables += 1u;
    }
    return 1;
}

// the end of the word at `at` of a line, the start of the next past the white characters after it
EMBED_INLINE unsigned long long parse_word_end(const RequestsParseCtx *args)
{
    const char *text = args->text;
    unsigned long long at = args->at;
    unsigned long long end = args->end;
    while ((at < end) && (EMBED_CALL(cli_requests_text_at_internal.white_at, CliRequestsTextAtCtx, .text = text,
                                     .at = at, .end_value = end) == 0ULL))
    {
        at += 1u;
    }
    return at;
}

EMBED_INLINE unsigned long long parse_word_next(const RequestsParseCtx *args)
{
    const char *text = args->text;
    unsigned long long at = args->at;
    unsigned long long end = args->end;
    unsigned long long reserved = 1ULL;
    while ((at < end) && (reserved > 0ULL))
    {
        reserved = EMBED_CALL(cli_requests_text_at_internal.white_at, CliRequestsTextAtCtx, .text = text, .at = at,
                              .end_value = end);
        at += reserved;
    }
    return at;
}

// the request line, trimmed, read: a method and an address, or an address alone, sent as a GET
EMBED_INLINE void parse_request_line(const RequestsParseCtx *args)
{
    const unsigned long long first_end =
        EMBED_CALL(parse_word_end, RequestsParseCtx, .text = args->text, .at = args->start, .end = args->end);
    const unsigned long long second =
        EMBED_CALL(parse_word_next, RequestsParseCtx, .text = args->text, .at = first_end, .end = args->end);
    const unsigned long long second_end =
        EMBED_CALL(parse_word_end, RequestsParseCtx, .text = args->text, .at = second, .end = args->end);
    if ((second < args->end) && EMBED_CALL(parse_is_method, RequestsParseCtx, .word_text = args->text + args->start,
                                           .size = first_end - args->start))
    {
        args->request->method = EMBED_CALL(parse_store, RequestsParseCtx, .parsed = args->parsed,
                                           .text = args->text + args->start, .size = first_end - args->start);
        args->request->url = EMBED_CALL(parse_store, RequestsParseCtx, .parsed = args->parsed,
                                        .text = args->text + second, .size = second_end - second);
        return;
    }
    args->request->method =
        EMBED_CALL(parse_store, RequestsParseCtx, .parsed = args->parsed, .text = "GET", .size = 3u);
    args->request->url = EMBED_CALL(parse_store, RequestsParseCtx, .parsed = args->parsed,
                                    .text = args->text + args->start, .size = first_end - args->start);
}

// the address running on in indented lines from line `at`, each trimmed and joined to it: the line after them
EMBED_INLINE unsigned long long parse_url_lines(const RequestsParseCtx *args)
{
    const char *text = args->text;
    unsigned long long at = args->at;
    const unsigned long long first = at;
    unsigned long long size = args->request->url.size;
    while ((at <= args->last) && (args->lines->end[at] > args->lines->start[at]) &&
           (EMBED_CALL(cli_requests_text_at_internal.white_at, CliRequestsTextAtCtx, .text = text,
                       .at = args->lines->start[at], .end_value = args->lines->end[at]) > 0ULL) &&
           !EMBED_CALL(parse_blank, RequestsParseCtx, .lines = args->lines, .text = text, .line = at))
    {
        unsigned long long start = args->lines->start[at];
        unsigned long long end = args->lines->end[at];
        EMBED_CALL(cli_requests_text_start_internal.trim, CliRequestsTextStartCtx, .text = text, .start = &start,
                   .end = &end);
        size += end - start;
        at += 1ULL;
    }
    if ((at == first) || (args->parsed->used + size + 1u > args->parsed->text_capacity))
    {
        args->parsed->full = args->parsed->full || (at != first);
        return at;
    }
    CliRequestsText url = {args->parsed->used, size};
    memor.cpy(&(MemoriaCfg){.dst = args->parsed->text + args->parsed->used,
                            .src = args->parsed->text + args->request->url.at,
                            .bytes = (embed_word)args->request->url.size});
    args->parsed->used += args->request->url.size;
    for (unsigned long long line = first; line < at; line += 1ULL)
    {
        unsigned long long start = args->lines->start[line];
        unsigned long long end = args->lines->end[line];
        EMBED_CALL(cli_requests_text_start_internal.trim, CliRequestsTextStartCtx, .text = text, .start = &start,
                   .end = &end);
        memor.cpy(&(MemoriaCfg){
            .dst = args->parsed->text + args->parsed->used, .src = text + start, .bytes = (embed_word)(end - start)});
        args->parsed->used += end - start;
    }
    args->parsed->text[args->parsed->used] = '\0';
    args->parsed->used += 1u;
    args->request->url = url;
    return at;
}

// the headers from line `at` to the first blank line, a comment passed over: the line after them
EMBED_INLINE unsigned long long parse_headers(const RequestsParseCtx *args)
{
    const char *text = args->text;
    unsigned long long at = args->at;
    while ((at <= args->last) &&
           !EMBED_CALL(parse_blank, RequestsParseCtx, .lines = args->lines, .text = text, .line = at))
    {
        unsigned long long start = args->lines->start[at];
        unsigned long long end = args->lines->end[at];
        EMBED_CALL(cli_requests_text_start_internal.trim, CliRequestsTextStartCtx, .text = text, .start = &start,
                   .end = &end);
        at += 1ULL;
        if ((text[start] == '#') ||
            EMBED_CALL(parse_begins, RequestsParseCtx, .text = text, .start = start, .end = end, .prefix = "//"))
        {
            continue;
        }
        CliRequestsText name = {0ULL, 0ULL};
        CliRequestsText value = {0ULL, 0ULL};
        if (!EMBED_CALL(parse_pair, RequestsParseCtx, .parsed = args->parsed, .text = text, .start = start, .end = end,
                        .split = ':', .name = &name, .value = &value))
        {
            continue;
        }
        if (args->request->headers == CLI_REQUESTS_HEADERS)
        {
            args->parsed->full = 1;
            continue;
        }
        args->request->header_name[args->request->headers] = name;
        args->request->header_value[args->request->headers] = value;
        args->request->headers += 1u;
    }
    return at;
}

// the body from line `at` to line `last`, with its blank lines at the start and at the end passed over. The call cuts
// it at the first handler, a line of `> ` or `>> `. The body is a file named by its one line of `< `, else its lines
// joined
EMBED_INLINE void parse_body(const RequestsParseCtx *args)
{
    const char *text = args->text;
    unsigned long long at = args->at;
    while ((at <= args->last) &&
           EMBED_CALL(parse_blank, RequestsParseCtx, .lines = args->lines, .text = text, .line = at))
    {
        at += 1ULL;
    }
    unsigned long long end = at;
    while ((end <= args->last) &&
           !EMBED_CALL(parse_begins, RequestsParseCtx, .text = text, .start = args->lines->start[end],
                       .end = args->lines->end[end], .prefix = "> ") &&
           !EMBED_CALL(parse_begins, RequestsParseCtx, .text = text, .start = args->lines->start[end],
                       .end = args->lines->end[end], .prefix = ">> "))
    {
        end += 1ULL;
    }
    while ((end > at) &&
           EMBED_CALL(parse_blank, RequestsParseCtx, .lines = args->lines, .text = text, .line = end - 1u))
    {
        end -= 1ULL;
    }
    if (end == at)
    {
        return;
    }
    if ((end - at == 1u) && EMBED_CALL(parse_begins, RequestsParseCtx, .text = text, .start = args->lines->start[at],
                                       .end = args->lines->end[at], .prefix = "< "))
    {
        unsigned long long start = args->lines->start[at] + 2u;
        unsigned long long stop = args->lines->end[at];
        EMBED_CALL(cli_requests_text_start_internal.trim, CliRequestsTextStartCtx, .text = text, .start = &start,
                   .end = &stop);
        args->request->body_file = EMBED_CALL(parse_store, RequestsParseCtx, .parsed = args->parsed,
                                              .text = text + start, .size = stop - start);
        args->request->has_body_file = 1;
        return;
    }
    unsigned long long size = end - at - 1u;
    for (unsigned long long line = at; line < end; line += 1ULL)
    {
        size += args->lines->end[line] - args->lines->start[line];
    }
    if (args->parsed->used + size + 1u > args->parsed->text_capacity)
    {
        args->parsed->full = 1;
        return;
    }
    args->request->body.at = args->parsed->used;
    args->request->body.size = size;
    for (unsigned long long line = at; line < end; line += 1ULL)
    {
        if (line > at)
        {
            args->parsed->text[args->parsed->used] = '\n';
            args->parsed->used += 1u;
        }
        memor.cpy(&(MemoriaCfg){.dst = args->parsed->text + args->parsed->used,
                                .src = text + args->lines->start[line],
                                .bytes = (embed_word)(args->lines->end[line] - args->lines->start[line])});
        args->parsed->used += args->lines->end[line] - args->lines->start[line];
    }
    args->parsed->text[args->parsed->used] = '\0';
    args->parsed->used += 1u;
    args->request->has_body = 1;
}

// a request's part of the file, lines `first` to `last`, read into `request`: 1, or 0 where it has no request line
EMBED_INLINE int parse_request(const RequestsParseCtx *args)
{
    const char *text = args->text;
    memor.set(&(MemoriaCfg){.dst = args->request, .val = 0, .bytes = EMBED_SIZEOF(*args->request)});
    args->request->start = args->first;
    args->request->end = args->last;
    args->request->redirect = 1;
    unsigned long long at = args->first;
    unsigned long long start = EMBED_CALL(parse_word_next, RequestsParseCtx, .text = text, .at = args->lines->start[at],
                                          .end = args->lines->end[at]);
    if (EMBED_CALL(parse_begins, RequestsParseCtx, .text = text, .start = start, .end = args->lines->end[at],
                   .prefix = "###"))
    {
        unsigned long long end = args->lines->end[at];
        start += 3u;
        EMBED_CALL(cli_requests_text_start_internal.trim, CliRequestsTextStartCtx, .text = text, .start = &start,
                   .end = &end);
        args->request->name = EMBED_CALL(parse_store, RequestsParseCtx, .parsed = args->parsed, .text = text + start,
                                         .size = end - start);
        at += 1ULL;
    }
    int found = 0;
    while (!found && (at <= args->last))
    {
        start = args->lines->start[at];
        unsigned long long end = args->lines->end[at];
        EMBED_CALL(cli_requests_text_start_internal.trim, CliRequestsTextStartCtx, .text = text, .start = &start,
                   .end = &end);
        at += 1ULL;
        if ((start < end) && !EMBED_CALL(parse_head_line, RequestsParseCtx, .parsed = args->parsed,
                                         .request = args->request, .text = text, .start = start, .end = end))
        {
            EMBED_CALL(parse_request_line, RequestsParseCtx, .parsed = args->parsed, .request = args->request,
                       .text = text, .start = start, .end = end);
            args->request->line = at - 1ULL;
            found = 1;
        }
    }
    if (!found)
    {
        return 0;
    }
    at = EMBED_CALL(parse_url_lines, RequestsParseCtx, .lines = args->lines, .parsed = args->parsed,
                    .request = args->request, .text = text, .at = at, .last = args->last);
    at = EMBED_CALL(parse_headers, RequestsParseCtx, .lines = args->lines, .parsed = args->parsed,
                    .request = args->request, .text = text, .at = at, .last = args->last);
    EMBED_CALL(parse_body, RequestsParseCtx, .lines = args->lines, .parsed = args->parsed, .request = args->request,
               .text = text, .at = at, .last = args->last);
    return 1;
}

// the lines of `size` bytes of `text`, a newline ending each but the last, CLI_REQUESTS_LINES at max
EMBED_INLINE unsigned long long parse_lines_count(const RequestsParseCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    unsigned long long lines = 0ULL;
    unsigned long long at = 0ULL;
    while ((at < size) && (lines < CLI_REQUESTS_LINES))
    {
        at = EMBED_CALL(platform_text_at.line_at, TextAtCfg, .text = text, .at = at, .size = size).next;
        lines += 1ULL;
    }
    return lines;
}

// What one call of parse_read works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    CliRequest request;
} CliParseReadCell;

// parse_read, working in `cell`
EMBED_INLINE int parse_read_with(const RequestsParseCtx *args, CliParseReadCell *cell)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    unsigned long long lines = 0ULL;
    unsigned long long at = 0ULL;
    while ((at < size) && (lines < CLI_REQUESTS_LINES))
    {
        const TextLine bounds = EMBED_CALL(platform_text_at.line_at, TextAtCfg, .text = text, .at = at, .size = size);
        unsigned long long end = bounds.stop;
        args->lines->start[lines] = at;
        at = bounds.next;
        end -= bounds.stop - bounds.cut;
        args->lines->end[lines] = end;
        lines += 1ULL;
    }
    if (at < size)
    {
        args->parsed->full = 1;
        return 0;
    }
    // a request is one part of the file, from its top or a line of `###`. Thus the counted parts are the max of them
    unsigned long long parts = (lines > 0ULL) ? 1ULL : 0ULL;
    for (unsigned long long line = 1ULL; line < lines; line += 1ULL)
    {
        parts += EMBED_CALL(parse_begins, RequestsParseCtx, .text = text,
                            .start = EMBED_CALL(parse_word_next, RequestsParseCtx, .text = text,
                                                .at = args->lines->start[line], .end = args->lines->end[line]),
                            .end = args->lines->end[line], .prefix = "###")
                     ? 1ULL
                     : 0ULL;
    }
    parts = (parts < CLI_REQUESTS_MAX) ? parts : CLI_REQUESTS_MAX;
    args->parsed->requests =
        g_platform_guard->temporary_buf_alloc((parts + 1ULL) * EMBED_SIZEOF(*args->parsed->requests), g_requests_owner);
    if (args->parsed->requests == EMBED_NULL)
    {
        args->parsed->full = 1;
        return 0;
    }
    // a part counted is below CLI_REQUESTS_MAX, which an unsigned int stores
    args->parsed->requests_capacity = (unsigned int)parts;
    unsigned long long first = 0ULL;
    while (first < lines)
    {
        unsigned long long next = first + 1ULL;
        while ((next < lines) &&
               !EMBED_CALL(parse_begins, RequestsParseCtx, .text = text,
                           .start = EMBED_CALL(parse_word_next, RequestsParseCtx, .text = text,
                                               .at = args->lines->start[next], .end = args->lines->end[next]),
                           .end = args->lines->end[next], .prefix = "###"))
        {
            next += 1ULL;
        }
        if (EMBED_CALL(parse_request, RequestsParseCtx, .lines = args->lines, .parsed = args->parsed,
                       .request = &cell->request, .text = text, .first = first, .last = next - 1ULL))
        {
            args->parsed->full = args->parsed->full || (args->parsed->count == args->parsed->requests_capacity);
            if (args->parsed->count < args->parsed->requests_capacity)
            {
                args->parsed->requests[args->parsed->count] = cell->request;
                args->parsed->count += 1u;
            }
        }
        first = next;
    }
    return !args->parsed->full;
}

// the file's lines read into the lines' cells, and its requests read: 1, or 0 where it is larger than `parsed` fits
EMBED_INLINE int parse_read(const RequestsParseCtx *args)
{
    CliParseReadCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_requests_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const int done = parse_read_with(args, cell);
    g_platform_guard->buf_release(cell, g_requests_owner);
    return done;
}

int cli_requests_parse(const CliRequestsTextSizeParsedCtx *args)
{
    const char *text = args->text;
    g_platform_guard->buf_release(args->parsed->requests, g_requests_owner);
    g_platform_guard->buf_release(args->parsed->text, g_requests_owner);
    args->parsed->requests = EMBED_NULL;
    args->parsed->requests_capacity = 0u;
    args->parsed->text = EMBED_NULL;
    args->parsed->text_capacity = 0ULL;
    args->parsed->count = 0u;
    args->parsed->variables = 0u;
    args->parsed->used = 0ULL;
    args->parsed->full = 0;
    const unsigned long long lines = EMBED_CALL(parse_lines_count, RequestsParseCtx, .text = text, .size = args->size);
    const unsigned long long pool = (2ULL * args->size) + CLI_REQUESTS_POOL_MORE;
    args->parsed->text_capacity = (pool < CLI_REQUESTS_TEXT) ? pool : CLI_REQUESTS_TEXT;
    args->parsed->text = g_platform_guard->temporary_buf_alloc(args->parsed->text_capacity, g_requests_owner);
    RequestsLines table;
    table.start =
        (args->parsed->text != EMBED_NULL)
            ? g_platform_guard->temporary_buf_alloc((lines + 1ULL) * EMBED_SIZEOF(*table.start), g_requests_owner)
            : EMBED_NULL;
    table.end = (table.start != EMBED_NULL)
                    ? g_platform_guard->temporary_buf_alloc((lines + 1ULL) * EMBED_SIZEOF(*table.end), g_requests_owner)
                    : EMBED_NULL;
    const int read = (table.end != EMBED_NULL) && EMBED_CALL(parse_read, RequestsParseCtx, .lines = &table,
                                                             .text = text, .size = args->size, .parsed = args->parsed);
    args->parsed->full = args->parsed->full || (table.end == EMBED_NULL);
    g_platform_guard->buf_release(table.end, g_requests_owner);
    g_platform_guard->buf_release(table.start, g_requests_owner);
    return read;
}

const CliRequest *cli_requests_at(const CliRequestsCtx *args)
{
    for (unsigned int index = args->parsed_read->count; index > 0u; index -= 1u)
    {
        if (args->parsed_read->requests[index - 1u].start <= args->line_u64)
        {
            return &args->parsed_read->requests[index - 1u];
        }
    }
    return (args->parsed_read->count > 0u) ? &args->parsed_read->requests[0] : EMBED_NULL;
}

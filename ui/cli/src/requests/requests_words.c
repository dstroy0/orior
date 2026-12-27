// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// requests_words.c: the words of a shell line as bash reads them. A word can be in single quotes, double quotes or
// `$'...'`. A backslash takes the character after it, and a backslash at the end of a line joins it to the next. A line
// copied for cmd reads as bash reads it. Each caret takes the character after it as it is, and a caret at the end of a
// line joins it to the next.
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "requests_internal.h"

typedef struct
{
    unsigned int character;
    const char *line;
    unsigned long long size;
    unsigned long long at_value;
    unsigned int *character_pointer;
    CliRequestsWords *words;
    const char *bytes;
    unsigned long long *start;
    unsigned long long *at;
} RequestsWordsCtx;

// whether a character is white as Rust's char::is_whitespace has it
EMBED_INLINE int words_white(const RequestsWordsCtx *args)
{
    return ((args->character >= 0x09u) && (args->character <= 0x0du)) || (args->character == 0x20u) ||
           (args->character == 0x85u) || (args->character == 0xa0u) || (args->character == 0x1680u) ||
           ((args->character >= 0x2000u) && (args->character <= 0x200au)) || (args->character == 0x2028u) ||
           (args->character == 0x2029u) || (args->character == 0x202fu) || (args->character == 0x205fu) ||
           (args->character == 0x3000u);
}

// the bytes of the character at `at` of `size` bytes, one at the fewest
EMBED_INLINE unsigned long long words_character(const RequestsWordsCtx *args)
{
    unsigned long long at = args->at_value;
    unsigned int *character = args->character_pointer;
    return EMBED_CALL(json_tree_length.lossy_character, JsonTreeLengthCfg,
                      .text_bytes = (const unsigned char *)args->line, .length = args->size, .at = at,
                      .character = character);
}

// `size` bytes put on the word in its read. 1, or 0 where the pool is full
EMBED_INLINE int words_append(const RequestsWordsCtx *args)
{
    const char *bytes = args->bytes;
    if (args->words->used + args->size + 1u > EMBED_SIZEOF(args->words->text))
    {
        return 0;
    }
    memor.cpy(
        &(MemoriaCfg){.dst = args->words->text + args->words->used, .src = bytes, .bytes = (embed_word)args->size});
    args->words->used += args->size;
    return 1;
}

// the word in its read ended and stored. 1, or 0 where the pool or the list is full
EMBED_INLINE int words_end(const RequestsWordsCtx *args)
{
    unsigned long long *start = args->start;
    if ((args->words->count == CLI_REQUESTS_CURL_WORDS) || (args->words->used + 1u > EMBED_SIZEOF(args->words->text)))
    {
        return 0;
    }
    args->words->word_text[args->words->count].at = *start;
    args->words->word_text[args->words->count].size = args->words->used - *start;
    args->words->text[args->words->used] = '\0';
    args->words->used += 1u;
    args->words->count += 1u;
    *start = args->words->used;
    return 1;
}

// a `$'...'` quote read from its characters at `*at`, past its closing quote, onto the word: 1, or 0 where the pool is
// full
EMBED_INLINE int words_dollar(const RequestsWordsCtx *args)
{
    unsigned long long *at = args->at;
    int fits = 1;
    while (fits && (*at < args->size) && (args->line[*at] != '\''))
    {
        if ((args->line[*at] == '\\') && (*at + 1u < args->size))
        {
            *at += 1u;
            const char character = args->line[*at];
            char plain;
            switch (character)
            {
            case 'n': {
                plain = '\n';
                break;
            }
            case 't': {
                plain = '\t';
                break;
            }
            case 'r': {
                plain = '\r';
                break;
            }
            case '0': {
                plain = '\0';
                break;
            }
            default: {
                plain = character;
                break;
            }
            }
            unsigned int whole = 0u;
            const unsigned long long reserved =
                EMBED_CALL(words_character, RequestsWordsCtx, .line = args->line, .size = args->size, .at_value = *at,
                           .character_pointer = &whole);
            fits = (plain != character)
                       ? EMBED_CALL(words_append, RequestsWordsCtx, .words = args->words, .bytes = &plain, .size = 1u)
                       : EMBED_CALL(words_append, RequestsWordsCtx, .words = args->words, .bytes = args->line + *at,
                                    .size = reserved);
            *at += reserved;
        }
        else
        {
            unsigned int whole = 0u;
            const unsigned long long reserved =
                EMBED_CALL(words_character, RequestsWordsCtx, .line = args->line, .size = args->size, .at_value = *at,
                           .character_pointer = &whole);
            fits = EMBED_CALL(words_append, RequestsWordsCtx, .words = args->words, .bytes = args->line + *at,
                              .size = reserved);
            *at += reserved;
        }
    }
    *at += 1u;
    return fits;
}

// a double quote read from its characters at `*at`, past its closing quote, onto the word. 1, 0 where the pool is full,
// or -1 where it does not close
EMBED_INLINE int words_double(const RequestsWordsCtx *args)
{
    unsigned long long *at = args->at;
    int fits = 1;
    while (fits && (*at < args->size) && (args->line[*at] != '"'))
    {
        if ((args->line[*at] == '\\') && (*at + 1u < args->size) &&
            (cellul.chr(&(CatenaFinitaCfg){.src = "\"\\$`", .cap = POOL_BYTES, .byte = args->line[*at + 1u]}) !=
             EMBED_NULL) &&
            (args->line[*at + 1u] != '\0'))
        {
            *at += 1u;
        }
        unsigned int whole = 0u;
        const unsigned long long reserved =
            EMBED_CALL(words_character, RequestsWordsCtx, .line = args->line, .size = args->size, .at_value = *at,
                       .character_pointer = &whole);
        fits = EMBED_CALL(words_append, RequestsWordsCtx, .words = args->words, .bytes = args->line + *at,
                          .size = reserved);
        *at += reserved;
    }
    if (*at >= args->size)
    {
        return -1;
    }
    *at += 1u;
    return fits;
}

int cli_requests_words(const CliRequestsSizeCtx *args)
{
    args->words->count = 0u;
    args->words->used = 0ULL;
    unsigned long long start = 0ULL;
    int started = 0;
    int read = 1;
    unsigned long long at = 0ULL;
    while ((read == 1) && (at < args->size))
    {
        const char character = args->line[at];
        const int joined = (character == '\\') && (at + 1u < args->size) &&
                           ((args->line[at + 1u] == '\n') ||
                            ((args->line[at + 1u] == '\r') && (at + 2u < args->size) && (args->line[at + 2u] == '\n')));
        if (joined)
        {
            at += (args->line[at + 1u] == '\r') ? 3u : 2u;
        }
        else if (character == '\\')
        {
            unsigned int whole = 0u;
            const unsigned long long reserved =
                (at + 1u < args->size)
                    ? EMBED_CALL(words_character, RequestsWordsCtx, .line = args->line, .size = args->size,
                                 .at_value = at + 1u, .character_pointer = &whole)
                    : 0u;
            read = (reserved == 0u) || EMBED_CALL(words_append, RequestsWordsCtx, .words = args->words,
                                                  .bytes = args->line + at + 1u, .size = reserved);
            started = started || (reserved > 0u);
            at += 1u + ((reserved > 0u) ? reserved : 1u);
        }
        else if (character == '\'')
        {
            const char *const close = memor.chr(
                &(MemoriaCfg){.src = args->line + at + 1u, .val = '\'', .bytes = (embed_word)(args->size - at - 1u)});
            if (close == EMBED_NULL)
            {
                read = -1;
                break;
            }
            const unsigned long long end = (unsigned long long)(close - args->line);
            read = EMBED_CALL(words_append, RequestsWordsCtx, .words = args->words, .bytes = args->line + at + 1u,
                              .size = end - at - 1u);
            started = 1;
            at = end + 1u;
        }
        else if ((character == '$') && (at + 1u < args->size) && (args->line[at + 1u] == '\''))
        {
            at += 2u;
            read = EMBED_CALL(words_dollar, RequestsWordsCtx, .line = args->line, .size = args->size, .at = &at,
                              .words = args->words);
            started = 1;
        }
        else if (character == '"')
        {
            at += 1u;
            read = EMBED_CALL(words_double, RequestsWordsCtx, .line = args->line, .size = args->size, .at = &at,
                              .words = args->words);
            started = 1;
        }
        else
        {
            unsigned int whole = 0u;
            const unsigned long long reserved =
                EMBED_CALL(words_character, RequestsWordsCtx, .line = args->line, .size = args->size, .at_value = at,
                           .character_pointer = &whole);
            if (EMBED_CALL(words_white, RequestsWordsCtx, .character = whole))
            {
                read = !started || EMBED_CALL(words_end, RequestsWordsCtx, .words = args->words, .start = &start);
                started = 0;
            }
            else
            {
                read = EMBED_CALL(words_append, RequestsWordsCtx, .words = args->words, .bytes = args->line + at,
                                  .size = reserved);
                started = 1;
            }
            at += reserved;
        }
    }
    read = ((read == 1) && started) ? EMBED_CALL(words_end, RequestsWordsCtx, .words = args->words, .start = &start)
                                    : read;
    if (read == -1)
    {
        mmgr_line_put(args->err_msg, command_line_message("requests-words.quote-does-not-close"));
    }
    else if (read == 0)
    {
        mmgr_line_put(args->err_msg, command_line_message("requests-curl.curl-command-larger-than"));
    }
    return read == 1;
}

void cli_requests_uncareted(const CliRequestsSizeOutCtx *args)
{
    unsigned long long at = 0ULL;
    while (at < args->size)
    {
        if ((args->line[at] == '^') && (at + 1u < args->size))
        {
            const char next = args->line[at + 1u];
            if ((next == '\r') || (next == '\n'))
            {
                at += 2u;
                at += ((next == '\r') && (at < args->size) && (args->line[at] == '\n')) ? 1u : 0u;
                continue;
            }
            at += 1u;
        }
        unsigned int whole = 0u;
        const unsigned long long reserved = EMBED_CALL(words_character, RequestsWordsCtx, .line = args->line,
                                                       .size = args->size, .at_value = at, .character_pointer = &whole);
        mmgr_line_put_n(args->out, args->line + at, reserved);
        at += reserved;
    }
}

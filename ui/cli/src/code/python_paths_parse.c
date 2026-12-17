// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// python_paths_parse.c: an expression read from a script's text as the Python paths reading takes it. That is names,
// strings, whole numbers, tuples and lists, attributes, calls, indexes and slices, `/` and `+`. The call passes over a
// keyword argument's name
#include "../../../../includes/regexp/regexp.h"
#include "../editor/files_internal.h"
#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "python_paths_internal.h"

unsigned int cli_py_text_append(const CliPythonPathsTextCtx *args)
{
    if ((args->py->used + args->length + 1ULL) > args->py->text_max)
    {
        return CLI_PY_NONE;
    }
    const unsigned int at = args->py->used;
    memor.cpy(&(MemoriaCfg){.dst = args->py->text + at, .src = args->text, .bytes = args->length});
    args->py->text[at + args->length] = '\0';
    // the texts are below their max, CLI_PY_TEXT bytes at max, which an unsigned int stores
    args->py->used += (unsigned int)args->length + 1u;
    return at;
}

const char *cli_py_text(const CliPythonPathsAtCtx *args)
{
    return args->py->text + args->at;
}

// the capacity that remains for the texts, as a line that the call writes a text in where it puts it
static VerbaLinea cli_text_line(const CliPy *py)
{
    return (VerbaLinea){py->text + py->used, py->text_max - py->used, 0ULL};
}

typedef struct
{
    const VerbaLinea *line;
    unsigned int from;
    unsigned int to;
    unsigned int type;
    unsigned int text;
    long long number;
    unsigned int left;
    unsigned int right;
    unsigned int first_value;
    unsigned int count_value;
    unsigned int at;
    unsigned int character;
    unsigned int *start;
    unsigned int mark;
    unsigned int *first;
    unsigned int *count;
    unsigned int close;
    unsigned int quote;
    int raw;
    CliPy *py;
} PythonPathsParseCtx;
// the text written in `line`, which cli_text_line gave, put: its place, or CLI_PY_NONE where it did not fit
EMBED_INLINE unsigned int cli_text_line_append(const PythonPathsParseCtx *args)
{
    if (!mmgr_line_ok(args->line))
    {
        return CLI_PY_NONE;
    }
    const unsigned int at = args->py->used;
    args->py->text[at + args->line->at] = '\0';
    // the line fits in the capacity that remains for the texts, below text_max, which an unsigned int stores
    args->py->used += (unsigned int)args->line->at + 1u;
    return at;
}

// the characters from `from` to `to` put as a text: its place, or CLI_PY_NONE
EMBED_INLINE unsigned int cli_characters_append(const PythonPathsParseCtx *args)
{
    VerbaLinea line = cli_text_line(args->py);
    for (unsigned int at = args->from; at < args->to; at += 1u)
    {
        EMBED_CALL(cli_line_character_internal.utf8_append, CliLineLetterCtx, .line = &line,
                   .character = args->py->character[at]);
    }
    return EMBED_CALL(cli_text_line_append, PythonPathsParseCtx, .py = args->py, .line = &line);
}

// an expression made: its place, or CLI_PY_NONE where the reading has no capacity for more
EMBED_INLINE unsigned int cli_expr_init(const PythonPathsParseCtx *args)
{
    if ((args->py->exprs >= args->py->exprs_max) || ((args->type <= CLI_EXPR_TEXT) && (args->text == CLI_PY_NONE)))
    {
        return CLI_PY_NONE;
    }
    args->py->expr[args->py->exprs] =
        (CliExpr){args->type, args->text, args->number, args->left, args->right, args->first_value, args->count_value};
    args->py->exprs += 1u;
    return args->py->exprs - 1u;
}

// whether the character at `at` is `character`
EMBED_INLINE int cli_character_is(const PythonPathsParseCtx *args)
{
    return (args->at < args->py->characters) && (args->py->character[args->at] == args->character);
}

// whitespace and line joins passed over
static void cli_blank(CliPy *py)
{
    while ((py->at < py->characters) && (EMBED_CALL(cli_files_character_internal.fuzzy_white, CliFilesLetterCtx,
                                                    .character = py->character[py->at]) ||
                                         (py->character[py->at] == '\\')))
    {
        py->at += 1u;
    }
}

// whether `character` comes next, past whitespace, taken where it does
EMBED_INLINE int cli_eat(const PythonPathsParseCtx *args)
{
    cli_blank(args->py);
    if (EMBED_CALL(cli_character_is, PythonPathsParseCtx, .py = args->py, .at = args->py->at,
                   .character = args->character))
    {
        args->py->at += 1u;
        return 1;
    }
    return 0;
}

// a word of characters, numbers and `_` taken: 1 with where it starts into `start`, or 0 where none starts here
EMBED_INLINE int cli_word(const PythonPathsParseCtx *args)
{
    unsigned int *start = args->start;
    *start = args->py->at;
    while ((args->py->at < args->py->characters) &&
           EMBED_CALL(cli_files_character_internal.hit_wordy, CliFilesLetterCtx,
                      .character = args->py->character[args->py->at]))
    {
        args->py->at += 1u;
    }
    return args->py->at > *start;
}

static unsigned int cli_expr(CliPy *py);

// the items of the list that the call reads, from `mark` on the stack, put in the items. 1 with their place and count,
// or 0
EMBED_INLINE int cli_list_end(const PythonPathsParseCtx *args)
{
    unsigned int *first = args->first;
    unsigned int *count = args->count;
    const unsigned int length = args->py->stacked - args->mark;
    if ((args->py->items + length) > args->py->items_max)
    {
        args->py->stacked = args->mark;
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->py->item + args->py->items,
                            .src = args->py->stack + args->mark,
                            .bytes = length * sizeof(unsigned int)});
    *first = args->py->items;
    *count = length;
    args->py->items += length;
    args->py->stacked = args->mark;
    return 1;
}

// expressions parted by `,` up to `close`, a keyword argument's name passed over: 1 with their place and count, or 0
EMBED_INLINE int cli_list(const PythonPathsParseCtx *args)
{
    const unsigned int mark = args->py->stacked;
    for (;;)
    {
        if (EMBED_CALL(cli_eat, PythonPathsParseCtx, .py = args->py, .character = args->close))
        {
            return EMBED_CALL(cli_list_end, PythonPathsParseCtx, .py = args->py, .mark = mark, .first = args->first,
                              .count = args->count);
        }
        const unsigned int start = args->py->at;
        unsigned int word_text = 0u;
        if (EMBED_CALL(cli_word, PythonPathsParseCtx, .py = args->py, .start = &word_text))
        {
            cli_blank(args->py);
            const int keyword = EMBED_CALL(cli_character_is, PythonPathsParseCtx, .py = args->py, .at = args->py->at,
                                           .character = '=') &&
                                !EMBED_CALL(cli_character_is, PythonPathsParseCtx, .py = args->py,
                                            .at = args->py->at + 1u, .character = '=');
            args->py->at = keyword ? (args->py->at + 1u) : start;
        }
        const unsigned int item = cli_expr(args->py);
        if ((item == CLI_PY_NONE) || (args->py->stacked >= args->py->items_max))
        {
            args->py->stacked = mark;
            return 0;
        }
        args->py->stack[args->py->stacked] = item;
        args->py->stacked += 1u;
        if (!EMBED_CALL(cli_eat, PythonPathsParseCtx, .py = args->py, .character = ','))
        {
            if (EMBED_CALL(cli_eat, PythonPathsParseCtx, .py = args->py, .character = args->close))
            {
                return EMBED_CALL(cli_list_end, PythonPathsParseCtx, .py = args->py, .mark = mark, .first = args->first,
                                  .count = args->count);
            }
            args->py->stacked = mark;
            return 0;
        }
    }
}

// a string read from its opening quote at `quote`, escapes read where it is not raw: its expression, or CLI_PY_NONE
// where it does not end
EMBED_INLINE unsigned int cli_string(const PythonPathsParseCtx *args)
{
    VerbaLinea line = cli_text_line(args->py);
    const unsigned int mark = args->py->character[args->quote];
    args->py->at = args->quote + 1u;
    while (args->py->at < args->py->characters)
    {
        const unsigned int next = args->py->character[args->py->at];
        args->py->at += 1u;
        if (next == mark)
        {
            return EMBED_CALL(cli_expr_init, PythonPathsParseCtx, .py = args->py, .type = CLI_EXPR_TEXT,
                              .text =
                                  EMBED_CALL(cli_text_line_append, PythonPathsParseCtx, .py = args->py, .line = &line),
                              .number = 0LL, .left = 0u, .right = 0u, .first_value = 0u, .count_value = 0u);
        }
        if ((next == '\\') && !args->raw)
        {
            if (args->py->at < args->py->characters)
            {
                const unsigned int escaped = args->py->character[args->py->at];
                args->py->at += 1u;
                const int unescaped = (escaped == 't') ? '\t' : escaped;
                EMBED_CALL(cli_line_character_internal.utf8_append, CliLineLetterCtx, .line = &line,
                           .character = (escaped == 'n') ? '\n' : unescaped);
            }
            continue;
        }
        EMBED_CALL(cli_line_character_internal.utf8_append, CliLineLetterCtx, .line = &line, .character = next);
    }
    return CLI_PY_NONE;
}

// a name, a string, a whole number, or a tuple or list: its expression, or CLI_PY_NONE
static unsigned int cli_primary(CliPy *py)
{
    cli_blank(py);
    if (py->at >= py->characters)
    {
        return CLI_PY_NONE;
    }
    const unsigned int character = py->character[py->at];
    unsigned int first = 0u;
    unsigned int count = 0u;
    if ((character == '(') || (character == '['))
    {
        py->at += 1u;
        if (!EMBED_CALL(cli_list, PythonPathsParseCtx, .py = py, .close = (character == '(') ? ')' : ']',
                        .first = &first, .count = &count))
        {
            return CLI_PY_NONE;
        }
        return ((character == '(') && (count == 1u))
                   ? py->item[first]
                   : EMBED_CALL(cli_expr_init, PythonPathsParseCtx, .py = py, .type = CLI_EXPR_MANY, .text = 0u,
                                .number = 0LL, .left = 0u, .right = 0u, .first_value = first, .count_value = count);
    }
    unsigned int start = 0u;
    // Explicit cast reads the byte as its code point
    if ((character < 0x80u) && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)character}))
    {
        EMBED_CALL(cli_word, PythonPathsParseCtx, .py = py, .start = &start);
        long long number = 0LL;
        for (unsigned int at = start; at < py->at; at += 1u)
        {
            const unsigned int digit = py->character[at] - '0';
            if ((digit > 9u) || (number > ((0x7fffffffffffffffLL - (long long)digit) / 10LL)))
            {
                return CLI_PY_NONE;
            }
            number = (number * 10LL) + (long long)digit;
        }
        return EMBED_CALL(cli_expr_init, PythonPathsParseCtx, .py = py, .type = CLI_EXPR_NUMBER, .text = 0u,
                          .number = number, .left = 0u, .right = 0u, .first_value = 0u, .count_value = 0u);
    }
    const unsigned int mark = py->at;
    unsigned int quote = mark;
    int raw = 0;
    int formatted = 0;
    while ((quote < py->characters) &&
           (((py->character[quote] | 0x20u) >= 'a') && ((py->character[quote] | 0x20u) <= 'z')))
    {
        raw = raw || ((py->character[quote] | 0x20u) == 'r');
        formatted = formatted || ((py->character[quote] | 0x20u) == 'f');
        quote += 1u;
    }
    if (((quote - mark) <= 2u) &&
        (EMBED_CALL(cli_character_is, PythonPathsParseCtx, .py = py, .at = quote, .character = '"') ||
         EMBED_CALL(cli_character_is, PythonPathsParseCtx, .py = py, .at = quote, .character = '\'')))
    {
        return formatted ? CLI_PY_NONE
                         : EMBED_CALL(cli_string, PythonPathsParseCtx, .py = py, .quote = quote, .raw = raw);
    }
    py->at = mark;
    if (!EMBED_CALL(cli_word, PythonPathsParseCtx, .py = py, .start = &start))
    {
        return CLI_PY_NONE;
    }
    return EMBED_CALL(cli_expr_init, PythonPathsParseCtx, .py = py, .type = CLI_EXPR_NAME,
                      .text =
                          EMBED_CALL(cli_characters_append, PythonPathsParseCtx, .py = py, .from = start, .to = py->at),
                      .number = 0LL, .left = 0u, .right = 0u, .first_value = 0u, .count_value = 0u);
}

// the subscript after a `[`, up to its `]`: the expression within, a slice read as its start, which the reading
// takes as 0, or CLI_PY_NONE
static unsigned int cli_subscript(CliPy *py)
{
    cli_blank(py);
    if (!EMBED_CALL(cli_character_is, PythonPathsParseCtx, .py = py, .at = py->at, .character = ':'))
    {
        return cli_expr(py);
    }
    while ((py->at < py->characters) && (py->character[py->at] != ']'))
    {
        py->at += 1u;
    }
    return EMBED_CALL(cli_expr_init, PythonPathsParseCtx, .py = py, .type = CLI_EXPR_NUMBER, .text = 0u, .number = 0LL,
                      .left = 0u, .right = 0u, .first_value = 0u, .count_value = 0u);
}

// a primary with its attributes, calls and indexes after it: its expression, or CLI_PY_NONE
static unsigned int cli_postfix(CliPy *py)
{
    unsigned int value = cli_primary(py);
    while (value != CLI_PY_NONE)
    {
        unsigned int first = 0u;
        unsigned int count = 0u;
        if (EMBED_CALL(cli_eat, PythonPathsParseCtx, .py = py, .character = '.'))
        {
            cli_blank(py);
            unsigned int start = 0u;
            if (!EMBED_CALL(cli_word, PythonPathsParseCtx, .py = py, .start = &start))
            {
                return CLI_PY_NONE;
            }
            value = EMBED_CALL(
                cli_expr_init, PythonPathsParseCtx, .py = py, .type = CLI_EXPR_ATTR,
                .text = EMBED_CALL(cli_characters_append, PythonPathsParseCtx, .py = py, .from = start, .to = py->at),
                .number = 0LL, .left = value, .right = 0u, .first_value = 0u, .count_value = 0u);
        }
        else if (EMBED_CALL(cli_eat, PythonPathsParseCtx, .py = py, .character = '('))
        {
            if (!EMBED_CALL(cli_list, PythonPathsParseCtx, .py = py, .close = ')', .first = &first, .count = &count))
            {
                return CLI_PY_NONE;
            }
            value = EMBED_CALL(cli_expr_init, PythonPathsParseCtx, .py = py, .type = CLI_EXPR_CALL, .text = 0u,
                               .number = 0LL, .left = value, .right = 0u, .first_value = first, .count_value = count);
        }
        else if (EMBED_CALL(cli_eat, PythonPathsParseCtx, .py = py, .character = '['))
        {
            const unsigned int index = cli_subscript(py);
            if ((index == CLI_PY_NONE) || !EMBED_CALL(cli_eat, PythonPathsParseCtx, .py = py, .character = ']'))
            {
                return CLI_PY_NONE;
            }
            value = EMBED_CALL(cli_expr_init, PythonPathsParseCtx, .py = py, .type = CLI_EXPR_INDEX, .text = 0u,
                               .number = 0LL, .left = value, .right = index, .first_value = 0u, .count_value = 0u);
        }
        else
        {
            return value;
        }
    }
    return CLI_PY_NONE;
}

// postfix expressions joined by `/` and added by `+`: the expression, or CLI_PY_NONE
static unsigned int cli_expr(CliPy *py)
{
    unsigned int left = cli_postfix(py);
    while (left != CLI_PY_NONE)
    {
        const int join = EMBED_CALL(cli_eat, PythonPathsParseCtx, .py = py, .character = '/');
        if (!join && !EMBED_CALL(cli_eat, PythonPathsParseCtx, .py = py, .character = '+'))
        {
            return left;
        }
        const unsigned int right = cli_postfix(py);
        if (right == CLI_PY_NONE)
        {
            return CLI_PY_NONE;
        }
        left =
            EMBED_CALL(cli_expr_init, PythonPathsParseCtx, .py = py, .type = join ? CLI_EXPR_JOIN : CLI_EXPR_ADD,
                       .text = 0u, .number = 0LL, .left = left, .right = right, .first_value = 0u, .count_value = 0u);
    }
    return CLI_PY_NONE;
}

unsigned int cli_py_parse(const CliPythonPathsTextCtx *args)
{
    // a character count is below the reading's max, which an unsigned int stores
    args->py->characters =
        (unsigned int)EMBED_CALL(regexp_text.characters, RegexpTextCfg, .text = args->text, .size = args->length,
                                 .characters = args->py->character, .capacity_u64 = args->py->characters_max);
    args->py->at = 0u;
    args->py->stacked = 0u;
    const unsigned int expr = cli_expr(args->py);
    cli_blank(args->py);
    return (args->py->at >= args->py->characters) ? expr : CLI_PY_NONE;
}

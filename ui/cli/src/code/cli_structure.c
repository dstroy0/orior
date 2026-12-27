// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cli_structure.c: a text's tokens line by line, the shortest edit between two sequences, and each token and line
// numbered by its text
#include "../../../../includes/text/regexp/regexp.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "structure_internal.h"

typedef struct
{
    const char *at;
    const char *end;
    unsigned int *bytes;
    unsigned int character;
    const unsigned int *a;
    int n;
    const unsigned int *b;
    int m;
    CatalogStep *steps;
    unsigned int capacity;
    const CliSide *one;
    unsigned int at_u32;
    const CliSide *other;
    unsigned int other_at;
    unsigned int line;
    unsigned int other_line;
    CliSide *side;
    unsigned int *names;
    unsigned int *line_names;
    struct CliStructureState *state;
} StructureCtx;

// the character of UTF-8 at `at` before `end`, its bytes into `bytes`: a byte that starts no character is U+FFFD, one
// byte
EMBED_INLINE unsigned int cli_character(const StructureCtx *args)
{
    unsigned int *bytes = args->bytes;
    const unsigned char lead = (unsigned char)args->at[0];
    unsigned int length;
    if (lead < 0x80u)
    {
        length = 1u;
    }
    else if ((lead >> 5u) == 6u)
    {
        length = 2u;
    }
    else if ((lead >> 4u) == 14u)
    {
        length = 3u;
    }
    else if ((lead >> 3u) == 30u)
    {
        length = 4u;
    }
    else
    {
        length = 0u;
    }
    if ((length == 0u) || ((unsigned long long)(args->end - args->at) < length))
    {
        *bytes = 1u;
        // The call reads a byte before the end, and a character of one byte fits there. Thus a byte that comes here
        // starts no whole character
        return (length == 1u) ? lead : 0xfffdu; // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
    }
    static const unsigned int s_prefix_bits[5] = {0x00u, 0x7fu, 0x1fu, 0x0fu, 0x07u};
    unsigned int character = lead & s_prefix_bits[length];
    for (unsigned int step = 1u; step < length; step += 1u)
    {
        const unsigned char next = (unsigned char)args->at[step];
        if ((next >> 6u) != 2u)
        {
            *bytes = 1u;
            return 0xfffdu;
        }
        character = (character << 6u) | (next & 0x3fu);
    }
    *bytes = length;
    return character;
}

// how many UTF-16 units a character takes
EMBED_INLINE unsigned int cli_units(const StructureCtx *args)
{
    return (args->character >= 0x10000u) ? 2u : 1u;
}

EMBED_INLINE int cli_is_whitespace(const StructureCtx *args)
{
    return ((args->character >= 0x09u) && (args->character <= 0x0du)) || (args->character == 0x20u) ||
           (args->character == 0x85u) || (args->character == 0xa0u) || (args->character == 0x1680u) ||
           ((args->character >= 0x2000u) && (args->character <= 0x200au)) || (args->character == 0x2028u) ||
           (args->character == 0x2029u) || (args->character == 0x202fu) || (args->character == 0x205fu) ||
           (args->character == 0x3000u);
}

EMBED_INLINE int cli_starts_name_character(const StructureCtx *args)
{
    unsigned int character = args->character;
    return EMBED_CALL(regexp_character.property, RegexpLetterCfg, .property = REGEXP_CHARACTER,
                      .character = character) ||
           (character == '_') || (character == '$');
}

EMBED_INLINE int cli_alphanumeric(const StructureCtx *args)
{
    unsigned int character = args->character;
    return EMBED_CALL(regexp_character.property, RegexpLetterCfg, .property = REGEXP_CHARACTER,
                      .character = character) ||
           EMBED_CALL(regexp_character.property, RegexpLetterCfg, .property = REGEXP_NUMBER, .character = character);
}

// what a token goes on to take after its first character: a name's characters, a number's, or a string's to its closing
// quote
enum
{
    CLI_ALLOC_NAME,
    CLI_ALLOC_NUMBER,
    CLI_ALLOC_STRING,
    CLI_ALLOC_SIGN
};

int cli_structure_lex(const CliStructureTextCtx *args)
{
    const char *text = args->text;
    const char *const end = text + args->size;
    const char *at = text;
    unsigned int line = 0u;
    unsigned int column = 0u;
    args->side->text = text;
    args->side->tokens = 0u;
    args->side->lines = 1u;
    args->side->line_first[0] = 0u;
    while (at < end)
    {
        unsigned int bytes = 0u;
        const unsigned int character =
            EMBED_CALL(cli_character, StructureCtx, .state = args->state, .at = at, .end = end, .bytes = &bytes);
        if (character == '\n')
        {
            line += 1u;
            column = 0u;
            if (args->side->lines >= CLI_STRUCTURE_LINES)
            {
                return 0;
            }
            args->side->line_first[args->side->lines] = args->side->tokens;
            args->side->lines += 1u;
            at += bytes;
            continue;
        }
        if (EMBED_CALL(cli_is_whitespace, StructureCtx, .state = args->state, .character = character))
        {
            column += EMBED_CALL(cli_units, StructureCtx, .state = args->state, .character = character);
            at += bytes;
            continue;
        }
        if (args->side->tokens >= CLI_STRUCTURE_TOKENS)
        {
            return 0;
        }
        const unsigned int from = column;
        // a place in the text below what a side contains, which an unsigned int counts
        const unsigned int start = (unsigned int)(at - text);
        column += EMBED_CALL(cli_units, StructureCtx, .state = args->state, .character = character);
        at += bytes;
        unsigned int take;
        if (EMBED_CALL(cli_starts_name_character, StructureCtx, .state = args->state, .character = character))
        {
            take = CLI_ALLOC_NAME;
        }
        // Explicit cast reads the byte as its code point
        else if ((character < 0x80u) && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)character}))
        {
            take = CLI_ALLOC_NUMBER;
        }
        else if ((character == '"') || (character == '\'') || (character == '`'))
        {
            take = CLI_ALLOC_STRING;
        }
        else
        {
            take = CLI_ALLOC_SIGN;
        }
        int escaped = 0;
        int closed = 0;
        while ((take != CLI_ALLOC_SIGN) && (at < end))
        {
            unsigned int next_bytes = 0u;
            const unsigned int next = EMBED_CALL(cli_character, StructureCtx, .state = args->state, .at = at,
                                                 .end = end, .bytes = &next_bytes);
            int continues = next != '\n';
            if (continues && (take == CLI_ALLOC_NAME))
            {
                continues = EMBED_CALL(cli_alphanumeric, StructureCtx, .state = args->state, .character = next) ||
                            (next == '_') || (next == '$');
            }
            else if (continues && (take == CLI_ALLOC_NUMBER))
            {
                continues = EMBED_CALL(cli_alphanumeric, StructureCtx, .state = args->state, .character = next) ||
                            (next == '.') || (next == '_');
            }
            else if (continues)
            {
                continues = !closed;
                closed = closed || (!escaped && (next == character));
                escaped = !escaped && (next == '\\');
            }
            if (!continues)
            {
                break;
            }
            column += EMBED_CALL(cli_units, StructureCtx, .state = args->state, .character = next);
            at += next_bytes;
        }
        // as above, a place in the text a side contains
        const CliToken token = {line, from, column, start, (unsigned int)(at - text)};
        args->side->token[args->side->tokens] = token;
        args->side->tokens += 1u;
    }
    args->side->line_first[args->side->lines] = args->side->tokens;
    return 1;
}

// Myers' shortest edit. It stores one band of its frontier for each edit. What it stores grows with the edits and not
// with the sequences, in the compare's capacity

EMBED_INLINE unsigned int cli_myers(const StructureCtx *args)
{
    const int max = ((args->n + args->m) < (int)CLI_MAX_EDITS) ? (args->n + args->m) : (int)CLI_MAX_EDITS;
    const int middle = max + 1;
    memor.set(&(MemoriaCfg){.dst = args->state->frontier,
                            .val = 0,
                            .bytes = EMBED_SIZEOF(args->state->frontier[0]) * (embed_word)((2 * max) + 3)});
    int found = -1;
    {
        int d = 0;
        while ((found < 0) && (d <= max))
        {
            // the frontier before this edit stored, d squared on, the band from middle - d to middle + d
            memor.cpy(&(MemoriaCfg){.dst = args->state->trace + (d * d),
                                    .src = args->state->frontier + (middle - d),
                                    .bytes = EMBED_SIZEOF(int) * (embed_word)((2 * d) + 1)});
            int k = -d;
            while ((found < 0) && (k <= d))
            {
                const int at = middle + k;
                int x = ((k == -d) || ((k != d) && (args->state->frontier[at - 1] < args->state->frontier[at + 1])))
                            ? args->state->frontier[at + 1]
                            : (args->state->frontier[at - 1] + 1);
                int y = x - k;
                while ((x < args->n) && (y < args->m) && (args->a[x] == args->b[y]))
                {
                    x += 1;
                    y += 1;
                }
                args->state->frontier[at] = x;
                if ((x >= args->n) && (y >= args->m))
                {
                    found = d;
                }
                k += 2;
            }
            d += 1;
        }
    }
    if (found < 0)
    {
        return CLI_STRUCTURE_NONE;
    }
    // the steps taken backward from the end, then turned about
    unsigned int count = 0u;
    int x = args->n;
    int y = args->m;
    for (int d = found; d >= 1; d -= 1)
    {
        const int *const before = args->state->trace + (d * d);
        const int k = x - y;
        const int down = (k == -d) || ((k != d) && (before[k - 1 + d] < before[k + 1 + d]));
        const int back_k = down ? (k + 1) : (k - 1);
        const int back_x = before[back_k + d];
        const int back_y = back_x - back_k;
        while ((x > back_x) && (y > back_y) && (count < args->capacity))
        {
            x -= 1;
            y -= 1;
            // the places are inside the sequences, which an unsigned int counts
            const CatalogStep step = {CLI_STEP_EQUAL, (unsigned int)x, (unsigned int)y};
            args->steps[count] = step;
            count += 1u;
        }
        if (count >= args->capacity)
        {
            return CLI_STRUCTURE_NONE;
        }
        if (down)
        {
            y -= 1;
            const CatalogStep step = {CLI_STEP_IN, 0u, (unsigned int)y};
            args->steps[count] = step;
        }
        else
        {
            x -= 1;
            const CatalogStep step = {CLI_STEP_OUT, (unsigned int)x, 0u};
            args->steps[count] = step;
        }
        count += 1u;
    }
    // The walk back ends on the diagonal through the start, where the two places are the same. Thus y is above 0
    // where x is
    while ((x > 0) && (y > 0) && (count < args->capacity)) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/6
    {
        x -= 1;
        y -= 1;
        const CatalogStep step = {CLI_STEP_EQUAL, (unsigned int)x, (unsigned int)y};
        args->steps[count] = step;
        count += 1u;
    }
    for (unsigned int low = 0u; (count != 0u) && (low < (count - 1u - low)); low += 1u)
    {
        const CatalogStep pivot = args->steps[low];
        args->steps[low] = args->steps[count - 1u - low];
        args->steps[count - 1u - low] = pivot;
    }
    return count;
}

unsigned int cli_structure_shortest(const CliStructureACtx *args)
{
    unsigned int head = 0u;
    while ((head < args->n) && (head < args->m) && (args->a[head] == args->b[head]))
    {
        head += 1u;
    }
    unsigned int tail = 0u;
    while (((head + tail) < args->n) && ((head + tail) < args->m) &&
           (args->a[args->n - 1u - tail] == args->b[args->m - 1u - tail]))
    {
        tail += 1u;
    }
    if ((args->n + args->m) > args->capacity)
    {
        return CLI_STRUCTURE_NONE;
    }
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < head; at += 1u)
    {
        const CatalogStep step = {CLI_STEP_EQUAL, at, at};
        args->steps[count] = step;
        count += 1u;
    }
    // the sequences are below what a side contains, which an int counts
    const unsigned int core =
        EMBED_CALL(cli_myers, StructureCtx, .state = args->state, .a = args->a + head,
                   .n = (int)(args->n - head - tail), .b = args->b + head, .m = (int)(args->m - head - tail),
                   .steps = args->steps + count, .capacity = args->capacity - count);
    if (core == CLI_STRUCTURE_NONE)
    {
        return core;
    }
    for (unsigned int at = count; at < (count + core); at += 1u)
    {
        args->steps[at].x += head;
        args->steps[at].y += head;
    }
    count += core;
    for (unsigned int back = 0u; back < tail; back += 1u)
    {
        const CatalogStep step = {CLI_STEP_EQUAL, args->n - tail + back, args->m - tail + back};
        args->steps[count] = step;
        count += 1u;
    }
    return count;
}

// whether two tokens' texts are the same
EMBED_INLINE int cli_token_same(const StructureCtx *args)
{
    const CliSide *other = args->other;
    const CliToken *const left = &args->one->token[args->at_u32];
    const CliToken *const right = &other->token[args->other_at];
    return ((left->end - left->start) == (right->end - right->start)) &&
           (memor.cmp(&(MemoriaCfg){.src = args->one->text + left->start,
                                    .other = other->text + right->start,
                                    .bytes = left->end - left->start}) == 0);
}

// whether two lines contain tokens of the same texts, one for one
EMBED_INLINE int cli_line_same(const StructureCtx *args)
{
    const unsigned int count = args->one->line_first[args->line + 1u] - args->one->line_first[args->line];
    if ((args->other->line_first[args->other_line + 1u] - args->other->line_first[args->other_line]) != count)
    {
        return 0;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (args->one->token_name[args->one->line_first[args->line] + at] !=
            args->other->token_name[args->other->line_first[args->other_line] + at])
        {
            return 0;
        }
    }
    return 1;
}

// the order of two names, by their hash: below 0, 0 or above 0
static int cli_name_order(const void *left, const void *right)
{
    const CliNameRecord *const one = (const CliNameRecord *)left;
    const CliNameRecord *const other = (const CliNameRecord *)right;
    return (one->hash < other->hash) ? -1 : ((one->hash > other->hash) ? 1 : 0);
}

// 1 where the name `record` names what the place `at` of `side` holds: a token's text, or a line's tokens where `lines`
static int cli_name_is(const CliNameRecord *record, const CliSide *side, unsigned int at, int lines)
{
    return lines ? EMBED_CALL(cli_line_same, StructureCtx, .one = record->side, .line = record->at, .other = side,
                              .other_line = at)
                 : EMBED_CALL(cli_token_same, StructureCtx, .one = record->side, .at_u32 = record->at, .other = side,
                              .other_at = at);
}

// the number of the name of `hash` that the place `at` of `side` holds, 0 where the names have none. The run goes
// first, then the order from the first record of the hash, which a binary search finds
static unsigned int cli_name_found(const CliNameOrder *names, unsigned long long hash, const CliSide *side,
                                   unsigned int at, int lines)
{
    for (unsigned int each = 0u; each < names->run_count; each += 1u)
    {
        if ((names->run[each].hash == hash) && cli_name_is(&names->run[each], side, at, lines))
        {
            return names->run[each].name;
        }
    }
    unsigned int low = 0u;
    unsigned int high = names->ordered;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (names->order[middle].hash < hash)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    for (unsigned int each = low; (each < names->ordered) && (names->order[each].hash == hash); each += 1u)
    {
        if (cli_name_is(&names->order[each], side, at, lines))
        {
            return names->order[each].name;
        }
    }
    return 0u;
}

// `record` made a name: into the run, the run sorted once and merged into the order from its end first where it is
// full
static void cli_name_made(CliNameOrder *names, CliNameRecord record)
{
    if (names->run_count == CLI_STRUCTURE_NAME_RUN)
    {
        (void)memor.sort(&(MemoriaCfg){.dst = names->run,
                                       .scratch = names->room,
                                       .count = names->run_count,
                                       .bytes = EMBED_SIZEOF(CliNameRecord),
                                       .order = cli_name_order});
        unsigned int from_order = names->ordered;
        unsigned int from_run = names->run_count;
        unsigned int to = names->ordered + names->run_count;
        while (from_run != 0u)
        {
            const int order_first =
                (from_order != 0u) && (names->order[from_order - 1u].hash > names->run[from_run - 1u].hash);
            to -= 1u;
            if (order_first)
            {
                from_order -= 1u;
                names->order[to] = names->order[from_order];
            }
            else
            {
                from_run -= 1u;
                names->order[to] = names->run[from_run];
            }
        }
        names->ordered += names->run_count;
        names->run_count = 0u;
    }
    names->run[names->run_count] = record;
    names->run_count += 1u;
}

// a side's tokens, then its lines, each given the number of its text, a new one where the text is new
static int cli_side_by_name(const StructureCtx *args)
{
    unsigned int *names = args->names;
    unsigned int *line_names = args->line_names;
    for (unsigned int at = 0u; at < args->side->tokens; at += 1u)
    {
        const CliToken *const token = &args->side->token[at];
        unsigned long long hash = 0xcbf29ce484222325ULL;
        for (unsigned int byte = token->start; byte < token->end; byte += 1u)
        {
            hash = (hash ^ (unsigned char)args->side->text[byte]) * 0x100000001b3ULL;
        }
        unsigned int name = cli_name_found(&args->state->token_names, hash, args->side, at, 0);
        if (name == 0u)
        {
            if (*names >= (CLI_STRUCTURE_NAMES / 2u))
            {
                return 0;
            }
            *names += 1u;
            name = *names;
            cli_name_made(&args->state->token_names, (CliNameRecord){hash, args->side, at, name});
        }
        args->side->token_name[at] = name;
    }
    for (unsigned int line = 0u; line < args->side->lines; line += 1u)
    {
        unsigned long long hash = 0xcbf29ce484222325ULL;
        for (unsigned int at = args->side->line_first[line]; at < args->side->line_first[line + 1u]; at += 1u)
        {
            hash = (hash ^ args->side->token_name[at]) * 0x100000001b3ULL;
        }
        unsigned int name = cli_name_found(&args->state->line_names, hash, args->side, line, 1);
        if (name == 0u)
        {
            if (*line_names >= (CLI_STRUCTURE_NAMES / 2u))
            {
                return 0;
            }
            *line_names += 1u;
            name = *line_names;
            cli_name_made(&args->state->line_names, (CliNameRecord){hash, args->side, line, name});
        }
        args->side->line_name[line] = name;
    }
    return 1;
}

int cli_structure_by_name(const CliStructureOldCtx *args)
{
    args->state->token_names.ordered = 0u;
    args->state->token_names.run_count = 0u;
    args->state->line_names.ordered = 0u;
    args->state->line_names.run_count = 0u;
    unsigned int names = 0u;
    unsigned int line_names = 0u;
    // A side holds CLI_STRUCTURE_TOKENS tokens and CLI_STRUCTURE_LINES lines, each below half the names. Thus the first
    // side always finds its names, and only the second can pass half of them
    return EMBED_CALL(cli_side_by_name, StructureCtx, .state = args->state, .side = args->old, .names = &names,
                      /* GCOVR_EXCL_BR_WITHOUT_HIT: 1/2 */ .line_names = &line_names) &&
           EMBED_CALL(cli_side_by_name, StructureCtx, .state = args->state, .side = args->now, .names = &names,
                      .line_names = &line_names);
}

int cli_structure_starts_name(const CliStructureSideCtx *args)
{
    const char *const at = args->side_read->text + args->side_read->token[args->token].start;
    unsigned int bytes = 0u;
    return EMBED_CALL(cli_starts_name_character, StructureCtx, .state = args->state,
                      .character = EMBED_CALL(cli_character, StructureCtx, .state = args->state, .at = at,
                                              .end = args->side_read->text + args->side_read->token[args->token].end,
                                              .bytes = &bytes));
}

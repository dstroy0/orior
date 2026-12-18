// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// document.c: a text's lines of UTF-16 units as the page splits them, and find over them. The sift finds text. The
// regular expressions that the colorer reads find a pattern, or text without case outside ASCII
#include "../../../../includes/editor/document.h"
#include "../../../../includes/regexp/regexp.h"
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/json_tree/json_tree.h"
#include "../text/sift.h"
#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"

// A text's lines joined, each ended by "\n", and the unit each starts at, the units' count last, in a cell sized to
// them
typedef struct
{
    unsigned short *unit;
    unsigned long long used;
    unsigned long long *start;
    unsigned int lines;
} CliJoined;
// A search's work state, each part in a cell sized to what it holds. That is the text's lines joined, and the sought
// units. Also the found matches, with work state for as many as the joined units hold of the sought units,
// CLI_FIND_MATCHES at max
typedef struct
{
    CliJoined joined;
    unsigned short *required;
    unsigned long long (*match)[3];
    unsigned long long match_capacity;
} CliFindWorkState;
typedef struct
{
    CliLines *lines_out;
    unsigned int character;
    const CliLines *lines;
    CliJoined *joined;
    unsigned short unit;
    const unsigned short *line;
    unsigned long long length;
    unsigned long long from;
    unsigned long long to;
    const CliDocNeedle *needle;
    VerbaLinea *out;
    unsigned int line_u32;
    unsigned int *characters;
    unsigned int *cols;
    unsigned long long max;
    CliFound3 each;
    void *context;
    VerbaLinea *err_msg;
    CliFindWorkState *work_state;
    unsigned long long size;
} DocumentCtx;

// the two units outside ASCII that a search without case folds into it: the long s and the Kelvin sign
#define CLI_LONG_S 0x017fu
#define CLI_KELVIN 0x212au

// `unit` as a search without case reads it. A capital goes to its small character, the long s to s, and the Kelvin sign
// to k. Every other unit stays itself
EMBED_INLINE unsigned short cli_unit_folded(const DocumentCtx *args)
{
    if ((args->unit >= 0x41u) && (args->unit <= 0x5au))
    {
        // a capital and its small character differ in the one bit 0x20
        return (unsigned short)(args->unit | 0x20u);
    }
    if (args->unit == CLI_LONG_S)
    {
        return (unsigned short)'s';
    }
    if (args->unit == CLI_KELVIN)
    {
        return (unsigned short)'k';
    }
    return args->unit;
}

// a character put after the lines' units, as UTF-16
EMBED_INLINE void cli_unit_append(const DocumentCtx *args)
{
    const unsigned long long need = (args->character > 0xffffu) ? 2ULL : 1ULL;
    if ((args->lines_out->used + need) > args->lines_out->units_max)
    {
        args->lines_out->full = 1;
        return;
    }
    if (args->character > 0xffffu)
    {
        const unsigned int rest = args->character - 0x10000u;
        // each half of a pair of surrogates is below 2^16
        args->lines_out->unit[args->lines_out->used] = (unsigned short)(0xd800u + (rest >> 10u));
        args->lines_out->unit[args->lines_out->used + 1ULL] = (unsigned short)(0xdc00u + (rest & 0x3ffu));
    }
    else
    {
        // a character of the basic plane is below 2^16
        args->lines_out->unit[args->lines_out->used] = (unsigned short)args->character;
    }
    args->lines_out->used += need;
}

void cli_document_lines_get(const CliDocumentTextSizeCfg *args)
{
    CliLines *lines = args->lines_out;
    lines->used = 0ULL;
    lines->lines = 0u;
    lines->full = 0;
    lines->crlf = 0;
    unsigned long long at = 0ULL;
    for (;;)
    {
        const char *const newline =
            (at < args->size) ? memor.chr(&(MemoriaCfg){.src = args->text + at, .val = '\n', .bytes = args->size - at})
                              : NULL;
        // a newline found lies in the text, at or past `at`
        const unsigned long long end = (newline != NULL) ? (unsigned long long)(newline - args->text) : args->size;
        unsigned long long length = end - at;
        const int returned = (length > 0ULL) && (args->text[end - 1ULL] == '\r');
        lines->crlf = lines->crlf || (returned && (newline != NULL));
        length -= returned ? 1ULL : 0ULL;
        if (lines->lines >= lines->lines_max)
        {
            lines->full = 1;
            return;
        }
        lines->start[lines->lines] = lines->used;
        if (lines->begun != NULL)
        {
            lines->begun[lines->lines] = CLI_DOC_UNCOLORED;
            lines->ended[lines->lines] = CLI_DOC_UNCOLORED;
            lines->regions[lines->lines] = 0u;
            lines->runs[lines->lines] = CLI_DOC_NO_RUNS;
        }
        for (unsigned long long place = at; place < (at + length);)
        {
            unsigned int character = 0u;
            place += EMBED_CALL(cli_json_tree_length.lossy_character, CliJsonTreeLengthCfg,
                                .text_bytes = (const unsigned char *)args->text, .length = at + length, .at = place,
                                .character = &character);
            EMBED_CALL(cli_unit_append, DocumentCtx, .lines_out = lines, .character = character);
        }
        lines->length[lines->lines] = lines->used - lines->start[lines->lines];
        lines->lines += 1u;
        if (newline == NULL)
        {
            return;
        }
        at = end + 1ULL;
    }
}

CliShape cli_document_shape_get(const CliDocumentLinesOutCfg *args)
{
    CliShape shape = {args->lines->lines, 0ULL};
    for (unsigned int at = 0u; at < args->lines->lines; at += 1u)
    {
        shape.units += args->lines->length[at];
    }
    return shape;
}

unsigned int cli_document_unit_character(const CliDocumentUnitsCfg *args)
{
    unsigned long long *consumed = args->consumed;
    unsigned int character = args->units[args->at];
    *consumed = 1ULL;
    if ((character >= 0xd800u) && (character <= 0xdbffu) && ((args->at + 1ULL) < args->count) &&
        (args->units[args->at + 1ULL] >= 0xdc00u) && (args->units[args->at + 1ULL] <= 0xdfffu))
    {
        character = 0x10000u + ((character - 0xd800u) << 10u) + (args->units[args->at + 1ULL] - 0xdc00u);
        *consumed = 2ULL;
    }
    else if ((character >= 0xd800u) && (character <= 0xdfffu))
    {
        character = 0xfffdu;
    }
    return character;
}

void cli_document_units_write(const CliDocumentUnitsCountCfg *args)
{
    char bytes[8];
    mmgr_line_ch(args->out, '"');
    unsigned long long at = 0ULL;
    while (at < args->count)
    {
        unsigned long long consumed = 0ULL;
        const unsigned int character =
            EMBED_CALL(cli_document_units.unit_character, CliDocumentUnitsCfg, .units = args->units,
                       .count = args->count, .at = at, .consumed = &consumed);
        at += consumed;
        VerbaLinea one = {bytes, sizeof(bytes), 0ULL};
        EMBED_CALL(cli_line_character_internal.utf8_append, CliLineLetterCtx, .line = &one, .character = character);
        EMBED_CALL(cli_json_tree_length_out.json_escaped_lossy, CliJsonTreeLengthOutCfg, .out = args->out,
                   .text_bytes = (const unsigned char *)bytes, .length = one.at);
    }
    mmgr_line_ch(args->out, '"');
}

void cli_document_units_utf8(const CliDocumentUnitsCountCfg *args)
{
    unsigned long long at = 0ULL;
    while (at < args->count)
    {
        unsigned long long consumed = 0ULL;
        const unsigned int character =
            EMBED_CALL(cli_document_units.unit_character, CliDocumentUnitsCfg, .units = args->units,
                       .count = args->count, .at = at, .consumed = &consumed);
        at += consumed;
        EMBED_CALL(cli_line_character_internal.utf8_append, CliLineLetterCtx, .line = args->out,
                   .character = character);
    }
}

// the lines joined into `joined`, in a cell taken for them, given back with cli_joined_let_go: 1, or 0 where the cells
// cannot meet them
EMBED_INLINE int cli_joined_get(const DocumentCtx *args)
{
    const CliLines *lines = args->lines;
    CliJoined *joined = args->joined;
    unsigned long long units = lines->lines;
    for (unsigned int at = 0u; at < lines->lines; at += 1u)
    {
        units += lines->length[at];
    }
    // the units' bytes rounded up to a boundary of the starts after them
    const unsigned long long unit_bytes = ((units * sizeof(unsigned short)) + 7ULL) & ~7ULL;
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(
        unit_bytes + (((unsigned long long)lines->lines + 1ULL) * sizeof(unsigned long long)), g_cli_editor_owner);
    *joined = (CliJoined){(unsigned short *)(void *)cell, 0ULL, (unsigned long long *)(void *)(cell + unit_bytes), 0u};
    if (cell == NULL)
    {
        return 0;
    }
    for (unsigned int at = 0u; at < lines->lines; at += 1u)
    {
        joined->start[at] = joined->used;
        memor.cpy(&(MemoriaCfg){.dst = joined->unit + joined->used,
                                .src = lines->unit + lines->start[at],
                                .bytes = lines->length[at] * sizeof(unsigned short)});
        joined->used += lines->length[at];
        joined->unit[joined->used] = '\n';
        joined->used += 1ULL;
    }
    joined->start[lines->lines] = joined->used;
    joined->lines = lines->lines;
    return 1;
}

// the cell that the code joined the lines in, given back
EMBED_INLINE void cli_joined_let_go(const DocumentCtx *args)
{
    CliJoined *joined = args->joined;
    g_platform_guard->buf_release(joined->unit, g_cli_editor_owner);
    *joined = (CliJoined){NULL, 0ULL, NULL, 0u};
}

// a word's character as find reads one for whole words, where it is ASCII: a character, a digit, `_` or `$`. 1 or 0, or
// -1 for a unit outside ASCII, which the regular expressions' tables read
EMBED_INLINE int cli_word_unit(const DocumentCtx *args)
{
    if (args->unit >= 0x80u)
    {
        return -1;
    }
    // Explicit cast reads a unit below 0x80 as its byte
    return ascii.in(&(AsciiCfg){.type = MMGR_ASCII_ALNUM, .byte = (embed_u8)args->unit}) || (args->unit == '_') ||
           (args->unit == '$');
}

// whether the span [from, to) of a line is a whole word: 1 or 0, or -1 where a unit beside it is outside ASCII
EMBED_INLINE int cli_span_is_whole_word(const DocumentCtx *args)
{
    const int before =
        (args->from == 0ULL) ? 0 : EMBED_CALL(cli_word_unit, DocumentCtx, .unit = args->line[args->from - 1ULL]);
    const int after =
        (args->to == args->length) ? 0 : EMBED_CALL(cli_word_unit, DocumentCtx, .unit = args->line[args->to]);
    if ((before < 0) || (after < 0))
    {
        return -1;
    }
    return !before && !after;
}

// the max found matches that the code buffers until it knows that the sift's search is whole
#define CLI_FIND_MATCHES (1u << 20u)

// whether `character` is a character of a word as find reads one for whole words: a character, a number, `_` or `$`
EMBED_INLINE int cli_word_character(const DocumentCtx *args)
{
    unsigned int character = args->character;
    return (character == '_') || (character == '$') ||
           EMBED_CALL(regexp_character.property, RegexpLetterCfg, .property = REGEXP_CHARACTER,
                      .character = character) ||
           EMBED_CALL(regexp_character.property, RegexpLetterCfg, .property = REGEXP_NUMBER, .character = character);
}

// the query of `needle` written into `out` as a pattern's source: the query itself where it is a pattern, else with
// each sign a pattern reads escaped
EMBED_INLINE void cli_pattern_source(const DocumentCtx *args)
{
    VerbaLinea *out = args->out;
    if (args->needle->regex)
    {
        mmgr_line_put(out, args->needle->query);
        return;
    }
    static const char s_signs[] = ".*+?^${}()|[]\\";
    EMBED_CALL(cli_text_size_set.append_mark, CliTextSizeSetCfg, .out = out, .text = args->needle->query,
               .set = s_signs, .mark = '\\');
}

// the line `line` of `lines` as code points into `characters`, each one's col in UTF-16 units into `cols` and the
// line's length after the last: how many
EMBED_INLINE unsigned long long cli_line_characters(const DocumentCtx *args)
{
    const unsigned short *const unit = args->lines->unit + args->lines->start[args->line_u32];
    const unsigned long long length = args->lines->length[args->line_u32];
    unsigned long long count = 0ULL;
    unsigned long long place = 0ULL;
    while (place < length)
    {
        const int paired = (unit[place] >= 0xd800u) && (unit[place] < 0xdc00u) && ((place + 1ULL) < length) &&
                           (unit[place + 1ULL] >= 0xdc00u) && (unit[place + 1ULL] < 0xe000u);
        // a line's cols are below its length, which an unsigned int counts
        args->cols[count] = (unsigned int)place;
        args->characters[count] =
            paired ? (0x10000u + ((unit[place] - 0xd800u) << 10u) + (unit[place + 1ULL] - 0xdc00u)) : unit[place];
        place += paired ? 2ULL : 1ULL;
        count += 1ULL;
    }
    // the length is below 2^32, as a line's cols do
    args->cols[count] = (unsigned int)length;
    return count;
}

// the matches of `needle`, read as a pattern by the regular expressions that the colorer reads, under the `u` flag, and
// `i` where it runs without case. The code lets the `u` go where the pattern reads only without it and the search seeks
// no whole words, as the page's find reads one. It matches each line from each character that a match can start at. It
// passes over a match of no characters, and one that is no whole word where the search seeks whole words. It passes
// each to `each` with its line and its cols in UTF-16 units. It searches the lines whole until one ends with `max`
// found.
//
// 1, or 0 with why given where the pattern does not read or the cells cannot meet it
static int cli_found_pattern(const DocumentCtx *args)
{
    VerbaLinea *err_msg = args->err_msg;
    char source[2u * REGEXP_CHARACTERS];
    VerbaLinea written = {source, sizeof(source), 0ULL};
    EMBED_CALL(cli_pattern_source, DocumentCtx, .needle = args->needle, .out = &written);
    if (mmgr_line_finish(&written) == 0ULL)
    {
        mmgr_line_put(err_msg, cli_message("document.query-too-long-read"));
        return 0;
    }
    unsigned long long longest = 0ULL;
    for (unsigned int line = 0u; line < args->lines->lines; line += 1u)
    {
        longest = (args->lines->length[line] > longest) ? args->lines->length[line] : longest;
    }
    const unsigned long long bytes = sizeof(RegexpWorkState) + (2ULL * (longest + 1ULL) * sizeof(unsigned int));
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(bytes, g_cli_editor_owner);
    if (cell == NULL)
    {
        mmgr_line_put(err_msg, cli_message("document.not-enough-memory-search"));
        return 0;
    }
    unsigned int *const characters = (unsigned int *)(void *)(cell + sizeof(RegexpWorkState));
    unsigned int *const cols = characters + longest + 1ULL;
    Regexp regexp;
    EMBED_CALL(regexp_capacity.capacity, RegexpWorkStateCfg, .regexp_out = &regexp,
               .work_state = (RegexpWorkState *)(void *)cell);
    const unsigned long long output = err_msg->at;
    int read = EMBED_CALL(regexp_source.read, RegexpSourceCfg, .regexp_out = &regexp, .source = source,
                          .flags = args->needle->match_case ? "u" : "iu", .err_msg = err_msg);
    if (!read && !args->needle->word_text)
    {
        err_msg->at = output;
        EMBED_CALL(regexp_capacity.capacity, RegexpWorkStateCfg, .regexp_out = &regexp,
                   .work_state = (RegexpWorkState *)(void *)cell);
        read = EMBED_CALL(regexp_source.read, RegexpSourceCfg, .regexp_out = &regexp, .source = source,
                          .flags = args->needle->match_case ? "" : "i", .err_msg = err_msg);
    }
    unsigned long long found = 0ULL;
    for (unsigned int line = 0u; read && (line < args->lines->lines) && (found < args->max); line += 1u)
    {
        const unsigned long long count = EMBED_CALL(cli_line_characters, DocumentCtx, .lines = args->lines,
                                                    .line_u32 = line, .characters = characters, .cols = cols);
        for (unsigned long long at = 0ULL; at < count;)
        {
            RegexpSpan groups[REGEXP_GROUPS + 1u];
            const int starts = (!regexp.anchored || (at == 0ULL)) &&
                               (regexp.first.empty || EMBED_CALL(regexp_first_set.allows, RegexpCfg,
                                                                 .first = &regexp.first, .character = characters[at]));
            const int matched = starts &&
                                EMBED_CALL(regexp_text_u_32s.match_into, RegexpTextU32sCfg, .regexp = &regexp,
                                           .text_u32s = characters, .length = count, .at = at, .groups = groups) &&
                                (groups[0].to > groups[0].from);
            const unsigned long long to = matched ? groups[0].to : at;
            const int whole =
                !args->needle->word_text ||
                (((at == 0ULL) || !EMBED_CALL(cli_word_character, DocumentCtx, .character = characters[at - 1ULL])) &&
                 ((to == count) || !EMBED_CALL(cli_word_character, DocumentCtx, .character = characters[to])));
            if (matched && whole)
            {
                EMBED_CALL(args->each, CliFound3Cfg, .context = args->context, .line = line, .from = cols[at],
                           .to = cols[to]);
                found += 1ULL;
                at = to;
                continue;
            }
            at += 1ULL;
        }
    }
    g_platform_guard->buf_release(cell, g_cli_editor_owner);
    return read;
}

// the search of `size` sought units through the work state's joined lines, the lines `lines`, with each match passed to
// `each`. Where the search seeks whole words and a unit beside a match is outside ASCII, the code searches again as a
// pattern. 1, or 0 with why given
EMBED_INLINE int cli_found_each(const DocumentCtx *args);

int cli_document_find_each(const CliDocumentLinesCfg *args)
{
    int ascii_only = 1;
    ascii_only = ascii_only &&
                 EMBED_CALL(cli_text_size_byte.all_ascii, CliTextSizeByteCfg, .text = args->needle->query,
                            .size = cellul.len(&(CatenaFinitaCfg){.src = args->needle->query, .cap = CLI_POOL_BYTES}));
    if (args->needle->regex || (!args->needle->match_case && !ascii_only))
    {
        return EMBED_CALL(cli_found_pattern, DocumentCtx, .lines = args->lines, .needle = args->needle,
                          .max = args->max, .each = args->each, .context = args->context, .err_msg = args->err_msg);
    }
    const unsigned long long query_size =
        cellul.len(&(CatenaFinitaCfg){.src = args->needle->query, .cap = CLI_POOL_BYTES});
    // a unit of the query takes a byte of it at the least. The code writes the unit after the last as a pair's
    // second
    CliFindWorkState work_state = {
        {NULL, 0ULL, NULL, 0u},
        g_platform_guard->temporary_buf_alloc((query_size + 1ULL) * sizeof(unsigned short), g_cli_editor_owner),
        NULL,
        0ULL};
    if (work_state.required == NULL)
    {
        mmgr_line_put(args->err_msg, cli_message("document.not-enough-memory-search"));
        return 0;
    }
    unsigned long long size = 0ULL;
    for (unsigned long long at = 0ULL; at < query_size;)
    {
        unsigned int character = 0u;
        at += EMBED_CALL(cli_json_tree_length.lossy_character, CliJsonTreeLengthCfg,
                         .text_bytes = (const unsigned char *)args->needle->query, .length = query_size, .at = at,
                         .character = &character);
        const unsigned long long need = (character > 0xffffu) ? 2ULL : 1ULL;
        // each unit of a character is below 2^16
        work_state.required[size] =
            (unsigned short)((character > 0xffffu) ? (0xd800u + ((character - 0x10000u) >> 10u)) : character);
        work_state.required[size + 1ULL] = (unsigned short)(0xdc00u + ((character - 0x10000u) & 0x3ffu));
        size += need;
    }
    int newline = 0;
    for (unsigned long long at = 0ULL; at < size; at += 1ULL)
    {
        newline = newline || (work_state.required[at] == '\n');
    }
    const int needle_any = (size != 0ULL) && !newline;
    const int joined =
        needle_any && EMBED_CALL(cli_joined_get, DocumentCtx, .lines = args->lines, .joined = &work_state.joined);
    if (joined)
    {
        const unsigned long long fit = (work_state.joined.used / size) + 1ULL;
        work_state.match_capacity = (fit < CLI_FIND_MATCHES) ? fit : CLI_FIND_MATCHES;
        work_state.match = g_platform_guard->temporary_buf_alloc(work_state.match_capacity * sizeof(*work_state.match),
                                                                 g_cli_editor_owner);
    }
    const int with_capacity = !needle_any || (joined && (work_state.match != NULL));
    if (!with_capacity)
    {
        mmgr_line_put(args->err_msg, cli_message("document.not-enough-memory-search"));
    }
    const int done =
        with_capacity &&
        (!needle_any || EMBED_CALL(cli_found_each, DocumentCtx, .work_state = &work_state, .lines = args->lines,
                                   .size = size, .needle = args->needle, .max = args->max, .each = args->each,
                                   .context = args->context, .err_msg = args->err_msg));
    g_platform_guard->buf_release(work_state.match, g_cli_editor_owner);
    EMBED_CALL(cli_joined_let_go, DocumentCtx, .joined = &work_state.joined);
    g_platform_guard->buf_release(work_state.required, g_cli_editor_owner);
    return done;
}

// A search's walk over the joined units as the sift passes each offset that it finds the needle at. The walk takes the
// matches in order, each past the one before, on a unit's boundary, and a whole word where the search seeks one. That
// is as the page searches each line whole, and stops before the first line that it starts with `max` found
typedef struct
{
    CliFindWorkState *work_state;
    const CliDocNeedle *needle;
    unsigned long long size;
    unsigned long long max;
    unsigned long long found;
    unsigned int line;
    unsigned int last;
    unsigned long long next;
    int stopped;
    int patterned;
} CliFindWalk;

static void cli_found_at(const CliEachAtCfg *args)
{
    CliFindWalk *const walk = (CliFindWalk *)args->context;
    const unsigned long long hit = args->at / 2ULL;
    // a hit between two units, or inside the match before, is none
    if (walk->stopped || walk->patterned || ((args->at % 2ULL) != 0ULL) || (hit < walk->next))
    {
        return;
    }
    const CliJoined *const joined = &walk->work_state->joined;
    while (joined->start[walk->line + 1u] <= hit)
    {
        walk->line += 1u;
    }
    if ((walk->last != 0xffffffffu) && (walk->line > walk->last))
    {
        walk->stopped = 1;
        return;
    }
    const unsigned long long from = hit - joined->start[walk->line];
    const unsigned long long to = from + walk->size;
    if (walk->needle->word_text)
    {
        const unsigned long long length = joined->start[walk->line + 1u] - joined->start[walk->line] - 1ULL;
        const int whole =
            EMBED_CALL(cli_span_is_whole_word, DocumentCtx, .line = joined->unit + joined->start[walk->line],
                       .length = length, .from = from, .to = to);
        if (whole < 0)
        {
            walk->patterned = 1;
            return;
        }
        if (!whole)
        {
            walk->next = hit + 1ULL;
            return;
        }
    }
    if (walk->found < walk->work_state->match_capacity)
    {
        walk->work_state->match[walk->found][0] = walk->line;
        walk->work_state->match[walk->found][1] = from;
        walk->work_state->match[walk->found][2] = to;
    }
    walk->found += 1ULL;
    if ((walk->found >= walk->max) && (walk->last == 0xffffffffu))
    {
        walk->last = walk->line;
    }
    walk->next = hit + walk->size;
}

EMBED_INLINE int cli_found_each(const DocumentCtx *args)
{
    // a search without case folds the work state's units and the needle's first, each unit to the one that the page's
    // search folds it to. The sift reads them as they are: the units searched as their bytes, and the needle's laid out
    // the same way. A match starts on an even byte. A text within one of the sift's windows goes by Horspool's shifts,
    // and a longer one by the sift's plan
    if (!args->needle->match_case)
    {
        for (unsigned long long at = 0ULL; at < args->work_state->joined.used; at += 1ULL)
        {
            args->work_state->joined.unit[at] =
                EMBED_CALL(cli_unit_folded, DocumentCtx, .unit = args->work_state->joined.unit[at]);
        }
        for (unsigned long long at = 0ULL; at < args->size; at += 1ULL)
        {
            args->work_state->required[at] =
                EMBED_CALL(cli_unit_folded, DocumentCtx, .unit = args->work_state->required[at]);
        }
    }
    CliFindWalk walk = {args->work_state, args->needle, args->size, args->max, 0ULL, 0u, 0xffffffffu, 0ULL, 0, 0};
    (void)EMBED_CALL(
        cli_sift_length.find_all, CliSiftLengthCfg, .text = (const unsigned char *)args->work_state->joined.unit,
        .length = args->work_state->joined.used * 2ULL, .needle = (const unsigned char *)args->work_state->required,
        .needle_length = args->size * 2ULL, .fold = 0, .found = cli_found_at, .context = &walk);
    if (walk.patterned)
    {
        return cli_found_pattern(args);
    }
    for (unsigned long long one = 0ULL; (one < walk.found) && (one < args->work_state->match_capacity); one += 1ULL)
    {
        EMBED_CALL(args->each, CliFound3Cfg, .context = args->context, .line = args->work_state->match[one][0],
                   .from = args->work_state->match[one][1], .to = args->work_state->match[one][2]);
    }
    return 1;
}

// A match written as `[line, from, to]`, a comma before it where it is not the first
typedef struct
{
    VerbaLinea *out;
    unsigned long long written;
} CliMatchesOut;

static void cli_match_write(const CliFound3Cfg *args)
{
    CliMatchesOut *const matches = (CliMatchesOut *)args->context;
    mmgr_line_put(matches->out, (matches->written != 0ULL) ? ",[" : "[");
    mmgr_line_decimal(matches->out, args->line, 0u);
    mmgr_line_ch(matches->out, ',');
    mmgr_line_decimal(matches->out, args->from, 0u);
    mmgr_line_ch(matches->out, ',');
    mmgr_line_decimal(matches->out, args->to, 0u);
    mmgr_line_ch(matches->out, ']');
    matches->written += 1ULL;
}

int cli_document_find_in(const CliDocumentLinesOutCfg *args)
{
    // the matches written into `out` as they come, taken back out where the cells refuse the search
    const unsigned long long start = args->out->at;
    mmgr_line_ch(args->out, '[');
    CliMatchesOut matches = {args->out, 0ULL};
    const int found =
        EMBED_CALL(cli_document_lines.find_each, CliDocumentLinesCfg, .lines = args->lines, .needle = args->needle,
                   .max = args->max, .each = cli_match_write, .context = &matches, .err_msg = args->err_msg);
    mmgr_line_ch(args->out, ']');
    args->out->at = found ? args->out->at : start;
    return found;
}

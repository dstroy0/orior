// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// english_sift.c: the walk over the lines of a file, the spans of a marked one, and the two tests of a line
#include "english_sift.h"
#include "../text_corpus/text_corpus.h"
#include "../unicode_class/unicode_class.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "platform/platform.h"
#include "text/utf8/utf8.h"

// the most bytes of a code point in UTF-8, and the room for the kind of a span
#define ENGLISH_BYTES 4u
#define ENGLISH_KIND 256u
#define ENGLISH_MARKS_LEAST 3u

// A span of a line: its letter, its kind and its text, by their places in the line
typedef struct
{
    unsigned int mark;
    unsigned int kind;
    unsigned int kind_end;
    unsigned int text;
    unsigned int text_end;
} EnglishSpan;

// one code point as UTF-8 into `out`. The answer is its bytes
static unsigned int english_encoded(unsigned int point, unsigned char *out)
{
    const unsigned int more = (point < 0x80u) ? 0u : ((point < 0x800u) ? 1u : ((point < 0x10000u) ? 2u : 3u));
    static const unsigned int s_leads[ENGLISH_BYTES] = {0x00u, 0xC0u, 0xE0u, 0xF0u};
    // Explicit casts of values below 256
    out[0] = (unsigned char)(s_leads[more] | (point >> (6u * more)));
    for (unsigned int at = 1u; at <= more; at += 1u)
    {
        out[at] = (unsigned char)(0x80u | ((point >> (6u * (more - at))) & 0x3Fu));
    }
    return more + 1u;
}

static unsigned int english_encoded_run(const unsigned int *symbols, unsigned int from, unsigned int end,
                                        unsigned char *out)
{
    unsigned int length = 0u;
    for (unsigned int at = from; at < end; at += 1u)
    {
        length += english_encoded(symbols[at], &out[length]);
    }
    return length;
}

// the first line end from `at` on, or the size. A byte of 0 is a symbol of its line, and it ends nothing
static unsigned long long english_end(const unsigned char *text, unsigned long long at, unsigned long long size)
{
    // Explicit cast of the bytes of a file to its text
    return utf8_to_any(&(Utf8SetCfg){.text = (const char *)text, .at = at, .size = size, .set = "\r\n"});
}

int english_lines_opened(const char *path, unsigned int place, EnglishLines *lines)
{
    unsigned long long size = 0ULL;
    unsigned long long longest = 0ULL;
    const unsigned char *const text = platform_file_mapped(path, &size);
    *lines = (EnglishLines){.text = text, .size = size, .place = place};
    if (text == EMBED_NULL)
    {
        return 0;
    }
    // the longest line gives the room of both cells
    for (unsigned long long at = 0ULL; at < size;)
    {
        const unsigned long long end = english_end(text, at, size);
        longest = ((end - at) > longest) ? (end - at) : longest;
        at = end + 1ULL;
    }
    // the cells last as long as the walk: the persistent tier
    lines->symbols = (unsigned int *)platform_cell_taken((longest + 1ULL) * EMBED_SIZEOF(unsigned int), place,
                                                         PLATFORM_TIER_PERSISTENT);
    lines->bytes =
        (unsigned char *)platform_cell_taken((longest + 1ULL) * ENGLISH_BYTES, place, PLATFORM_TIER_PERSISTENT);
    if ((lines->symbols == EMBED_NULL) || (lines->bytes == EMBED_NULL) || (longest > 0xFFFFFFFFULL))
    {
        english_lines_closed(lines);
        return 0;
    }
    return 1;
}

void english_lines_closed(EnglishLines *lines)
{
    platform_cell_released(lines->bytes, lines->place);
    platform_cell_released(lines->symbols, lines->place);
    if (lines->text != EMBED_NULL)
    {
        platform_file_unmapped(lines->text, lines->size);
    }
    *lines = (EnglishLines){.place = lines->place};
}

int english_line_next(EnglishLines *lines, EnglishLine *line)
{
    if (lines->at >= lines->size)
    {
        return 0;
    }
    const unsigned char *const start = &lines->text[lines->at];
    const unsigned long long left = lines->size - lines->at;
    const unsigned long long run = english_end(start, 0ULL, left);
    // Explicit cast of a length that english_lines_opened bounded
    const unsigned int count = text_corpus_symbols(start, run, lines->symbols, (unsigned int)run);
    unsigned int first = 0u;
    unsigned int end = count;
    while ((first < end) && unicode_space(lines->symbols[first]))
    {
        first += 1u;
    }
    while ((end > first) && unicode_space(lines->symbols[end - 1u]))
    {
        end -= 1u;
    }
    *line = (EnglishLine){.symbols = lines->symbols,
                          .count = count,
                          .bytes = lines->bytes,
                          .length = english_encoded_run(lines->symbols, first, end, lines->bytes)};
    // CR LF is one line end
    const int both = ((run + 1ULL) < left) && (start[run] == '\r') && (start[run + 1ULL] == '\n');
    lines->at += run + (both ? 2ULL : 1ULL);
    return 1;
}

int english_writing(const EnglishLine *line)
{
    unsigned int marks = 0u;
    unsigned int letters = 0u;
    for (unsigned int at = 0u; at < line->count; at += 1u)
    {
        marks += unicode_space(line->symbols[at]) ? 0u : 1u;
        letters += (unicode_class(line->symbols[at]).type == UNICODE_TYPE_LETTER) ? 1u : 0u;
    }
    // both sides are whole, and below 2^39
    return (marks >= ENGLISH_MARKS_LEAST) &&
           (((unsigned long long)letters * 100ULL) >= ((unsigned long long)marks * ENGLISH_LETTERS));
}

int english_file_added(const char *path, unsigned int place, BytePairs *pairs, unsigned int *lines)
{
    EnglishLines walk;
    EnglishLine line;
    if (!english_lines_opened(path, place, &walk))
    {
        return 0;
    }
    while (english_line_next(&walk, &line))
    {
        *lines += (line.length != 0u) ? 1u : 0u;
        byte_pairs_added(pairs, line.bytes, line.length);
    }
    english_lines_closed(&walk);
    return 1;
}

// The span that starts at `at`, if one does: a T or an N, a point, a kind, a colon, and a text in braces
static int english_span(const EnglishLine *line, unsigned int at, EnglishSpan *span)
{
    const unsigned int *const symbols = line->symbols;
    *span = (EnglishSpan){.mark = symbols[at], .kind = at + 2u};
    if (((symbols[at] != 'T') && (symbols[at] != 'N')) || ((at + 1u) >= line->count) || (symbols[at + 1u] != '.'))
    {
        return 0;
    }
    unsigned int end = span->kind;
    while ((end < line->count) && (symbols[end] != ':') && (symbols[end] != '{') && (symbols[end] != '}') &&
           !unicode_space(symbols[end]))
    {
        end += 1u;
    }
    span->kind_end = end;
    span->text = end + 2u;
    if (((end + 1u) >= line->count) || (symbols[end] != ':') || (symbols[end + 1u] != '{'))
    {
        return 0;
    }
    end = span->text;
    while ((end < line->count) && (symbols[end] != '}'))
    {
        end += 1u;
    }
    span->text_end = end;
    return end < line->count;
}

// 1 where the kind of a span is a sentence of English. A gloss is labels, and it is far from English
static int english_kind(const EnglishLine *line, const EnglishSpan *span)
{
    char kind[(ENGLISH_KIND * ENGLISH_BYTES) + 1u] = {0};
    if ((span->kind_end - span->kind) > ENGLISH_KIND)
    {
        return 0;
    }
    // Explicit cast of a row of characters to the bytes that they are
    const unsigned int length = english_encoded_run(line->symbols, span->kind, span->kind_end, (unsigned char *)kind);
    static const char *const s_kinds[] = {"translation", "commentary"};
    int found = 0;
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_kinds) / EMBED_SIZEOF(s_kinds[0])); at += 1u)
    {
        found = found || (EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = kind, .cap = length, .other = s_kinds[at],
                                     .other_cap = PLATFORM_TEXT_TO_TERMINATOR) == EMBED_TRUE);
    }
    return found;
}

int english_marked_added(const char *path, unsigned int place, BytePairs *pairs, unsigned int *lines)
{
    EnglishLines walk;
    EnglishLine line;
    if (!english_lines_opened(path, place, &walk))
    {
        return 0;
    }
    while (english_line_next(&walk, &line))
    {
        const int note = (line.count != 0u) && (line.symbols[0] == '#');
        unsigned int at = 0u;
        while (!note && (at < line.count))
        {
            EnglishSpan span;
            const int found = english_span(&line, at, &span);
            if (found && (span.mark == 'N') && english_kind(&line, &span))
            {
                int solid = 0;
                for (unsigned int one = span.text; one < span.text_end; one += 1u)
                {
                    solid = solid || !unicode_space(line.symbols[one]);
                }
                if (solid)
                {
                    // the bytes of the line have their use already, and the span takes their room
                    const unsigned int length = english_encoded_run(line.symbols, span.text, span.text_end, walk.bytes);
                    byte_pairs_added(pairs, walk.bytes, length);
                    *lines += 1u;
                }
            }
            at = found ? (span.text_end + 1u) : (at + 1u);
        }
    }
    english_lines_closed(&walk);
    return 1;
}

EnglishSide english_side(const EnglishLine *line, const BytePairs *english, const BytePairs *language)
{
    if (!english_writing(line))
    {
        return ENGLISH_RESIDUE;
    }
    const double to_english = byte_pairs_surprise(english, line->bytes, line->length);
    const double to_language = byte_pairs_surprise(language, line->bytes, line->length);
    if ((to_english - to_language) > ENGLISH_MARGIN)
    {
        return ENGLISH_LANGUAGE;
    }
    return ((to_language - to_english) > ENGLISH_MARGIN) ? ENGLISH_ENGLISH : ENGLISH_RESIDUE;
}

// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// interlinear_gloss.c: the volume in lines, the test of a line of morphemes, and the English that comes after it
#include "interlinear_gloss.h"
#include "../text_corpus/text_corpus.h"
#include "../unicode_class/unicode_class.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

#define GLOSS_PAGE "===== page "
#define GLOSS_PAGE_BYTES 11u
#define GLOSS_PAGE_END " ====="
#define GLOSS_PAGE_END_BYTES 6u

// the least names of a category in a line of morphemes, and the most of each sign that a key to abbreviations has
#define GLOSS_TAGS_LEAST 2u
#define GLOSS_KEY_SIGNS 2u
// how many lines after the morphemes the English can come, as a long gloss goes on to a second line
#define GLOSS_LINES_AHEAD 4u
// the least place of the last quote after the first one
#define GLOSS_ENGLISH_LEAST 4u
// the room for a name of a category with its terminator
#define GLOSS_TAG 8u

static const char *const s_tags[] = {"SG",    "PL",   "DU",   "NOM",  "ACC",  "ERG",  "ABS",  "GEN",   "DAT",  "LOC",
                                     "ART",   "DEM",  "DET",  "POSS", "PASS", "CAUS", "APPL", "TR",    "INTR", "REFL",
                                     "RECIP", "IMPF", "PERF", "PROG", "ASP",  "TNS",  "PAST", "FUT",   "IRR",  "SUBJ",
                                     "IND",   "CONJ", "NEG",  "Q",    "WH",   "REP",  "EVID", "HYP",   "INCH", "RES",
                                     "REL",   "AUG",  "DIM",  "TEL",  "FACT", "DISC", "COMP", "CONCL", "CONF", "ADH",
                                     "REIN",  "KAT",  "CLF",  "MID",  "CTR",  "NCTR", "LEX"};

#define GLOSS_TAG_COUNT ((unsigned int)(EMBED_SIZEOF(s_tags) / EMBED_SIZEOF(s_tags[0])))
// the names that can come after a person, 1 to 3: the first three of the table
#define GLOSS_TAG_NUMBERS 3u

// the signs of a bound between two morphemes
static const unsigned int s_bounds[] = {'-', '=', 0x02ACu, 0x00ACu, 0x2027u, '.',     '<',    '>',
                                        '{', '}', '[',     ']',     0x2039u, 0x203Au, 0x02C8u};
// the quotes that can start and end the English
static const unsigned int s_openers[] = {0x2018u, 0x201Cu, '"', '\''};
static const unsigned int s_closers[] = {0x2019u, 0x201Du, '"', '\''};

#define GLOSS_ITEMS(table_) ((unsigned int)(EMBED_SIZEOF(table_) / EMBED_SIZEOF((table_)[0])))

static int gloss_among(unsigned int point, const unsigned int *points, unsigned int count)
{
    int among = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        among = among || (points[at] == point);
    }
    return among;
}

// the span with no space at either end
static InterlinearSpan gloss_trimmed(const unsigned int *symbols, InterlinearSpan span)
{
    while ((span.count != 0u) && unicode_space(symbols[span.first]))
    {
        span.first += 1u;
        span.count -= 1u;
    }
    while ((span.count != 0u) && unicode_space(symbols[span.first + span.count - 1u]))
    {
        span.count -= 1u;
    }
    return span;
}

// 1 where a word of `length` letters is a name of a category, with a person before a number or with none
static int gloss_tag(const char *word, unsigned int length)
{
    if ((length == 0u) || (length >= GLOSS_TAG))
    {
        return 0;
    }
    const int person = (word[0] >= '1') && (word[0] <= '3');
    const unsigned int most = person ? GLOSS_TAG_NUMBERS : GLOSS_TAG_COUNT;
    int found = 0;
    for (unsigned int at = 0u; at < most; at += 1u)
    {
        found = found || EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = person ? &word[1] : word, .cap = GLOSS_TAG,
                                    .other = s_tags[at], .other_cap = GLOSS_TAG);
    }
    return found;
}

// 1 where a line names categories, and is no key to the abbreviations. A key has more names than an example does. It
// chains its entries with ";" and ":", and no example does
static int gloss_line(const unsigned int *symbols, InterlinearSpan span)
{
    char word[GLOSS_TAG + 1u] = {0};
    unsigned int length = 0u;
    unsigned int tags = 0u;
    unsigned int chains = 0u;
    unsigned int entries = 0u;
    for (unsigned int at = 0u; at <= span.count; at += 1u)
    {
        const unsigned int point = (at < span.count) ? symbols[span.first + at] : ' ';
        const UnicodeType type = unicode_class(point).type;
        chains += (point == ';') ? 1u : 0u;
        entries +=
            ((point == ' ') && (at < span.count) && (at != 0u) && (symbols[span.first + at - 1u] == ':')) ? 1u : 0u;
        if ((type == UNICODE_TYPE_LETTER) || (type == UNICODE_TYPE_NUMBER) || (point == '_'))
        {
            if (length < GLOSS_TAG)
            {
                // Explicit cast of a point of ASCII. Another point is no letter of a name, and "_" stands for it
                word[length] = (point < 0x80u) ? (char)point : '_';
                length += 1u;
            }
            continue;
        }
        word[length] = '\0';
        tags += gloss_tag(word, length) ? 1u : 0u;
        length = 0u;
    }
    return (chains < GLOSS_KEY_SIGNS) && (entries < GLOSS_KEY_SIGNS) && (tags >= GLOSS_TAGS_LEAST);
}

// The English inside the quotes of a line, with a count of 0 where there is none. The last quote ends it, as the sign
// of a contraction is the same as the one that ends a quote
static InterlinearSpan gloss_english(const unsigned int *symbols, InterlinearSpan line)
{
    const InterlinearSpan span = gloss_trimmed(symbols, line);
    unsigned int opened = 0u;
    while ((opened < span.count) && !gloss_among(symbols[span.first + opened], s_openers, GLOSS_ITEMS(s_openers)))
    {
        opened += 1u;
    }
    unsigned int closed = span.count;
    while ((closed > (opened + 1u)) &&
           !gloss_among(symbols[span.first + closed - 1u], s_closers, GLOSS_ITEMS(s_closers)))
    {
        closed -= 1u;
    }
    // `closed` is one past the last quote
    if ((opened == span.count) || (closed <= (opened + GLOSS_ENGLISH_LEAST)))
    {
        return (InterlinearSpan){0u, 0u};
    }
    return gloss_trimmed(symbols, (InterlinearSpan){.first = span.first + opened + 1u, .count = closed - opened - 2u});
}

unsigned int interlinear_words(const unsigned int *symbols, unsigned int count)
{
    unsigned int words = 0u;
    int spaced = 1;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int space = unicode_space(symbols[at]);
        words += (spaced && !space) ? 1u : 0u;
        spaced = space;
    }
    return words;
}

unsigned int interlinear_morphemes(const unsigned int *symbols, unsigned int count)
{
    unsigned int total = 0u;
    unsigned int pieces = 0u;
    int word = 0;
    int bound = 1;
    for (unsigned int at = 0u; at <= count; at += 1u)
    {
        if ((at == count) || unicode_space(symbols[at]))
        {
            // a word of signs alone is one piece
            total += word ? ((pieces != 0u) ? pieces : 1u) : 0u;
            pieces = 0u;
            word = 0;
            bound = 1;
            continue;
        }
        const int here = gloss_among(symbols[at], s_bounds, GLOSS_ITEMS(s_bounds));
        pieces += (bound && !here) ? 1u : 0u;
        bound = here;
        word = 1;
    }
    return total;
}

unsigned int interlinear_examples(const InterlinearVolume *volume, InterlinearExample *examples)
{
    unsigned int found = 0u;
    for (unsigned int at = 0u; at < volume->line_count; at += 1u)
    {
        const InterlinearLine *const line = &volume->lines[at];
        InterlinearSpan english = {0u, 0u};
        if (!gloss_line(volume->symbols, line->span))
        {
            continue;
        }
        for (unsigned int ahead = at + 1u; (english.count == 0u) && (ahead <= (at + GLOSS_LINES_AHEAD)) &&
                                           (ahead < volume->line_count) && (volume->lines[ahead].page == line->page);
             ahead += 1u)
        {
            english = gloss_english(volume->symbols, volume->lines[ahead].span);
        }
        if (english.count == 0u)
        {
            continue;
        }
        if (examples != EMBED_NULL)
        {
            examples[found] = (InterlinearExample){
                .page = line->page, .gloss = gloss_trimmed(volume->symbols, line->span), .english = english};
        }
        found += 1u;
    }
    return found;
}

// 1 where a line of the file starts a page, with the number of the page
static int gloss_page(const char *line, unsigned long long size, unsigned int *page)
{
    if ((size <= (GLOSS_PAGE_BYTES + GLOSS_PAGE_END_BYTES)) ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = line, .other = GLOSS_PAGE, .bytes = GLOSS_PAGE_BYTES) != 0) ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &line[size - GLOSS_PAGE_END_BYTES], .other = GLOSS_PAGE_END,
                    .bytes = GLOSS_PAGE_END_BYTES) != 0))
    {
        return 0;
    }
    const embed_word digits = (embed_word)(size - GLOSS_PAGE_BYTES - GLOSS_PAGE_END_BYTES);
    if (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &line[GLOSS_PAGE_BYTES], .cap = digits, .other = "0123456789",
                   .other_cap = 11u) != digits)
    {
        return 0;
    }
    unsigned int number = 0u;
    for (embed_word at = 0u; at < digits; at += 1u)
    {
        number = (number * 10u) + (unsigned int)(line[GLOSS_PAGE_BYTES + at] - '0');
    }
    *page = number;
    return 1;
}

// 1 where a code point ends a line of a text, past the line ends of the file
static int gloss_ends_line(unsigned int point)
{
    return (point == 0x0Bu) || (point == 0x0Cu) || ((point >= 0x1Cu) && (point <= 0x1Eu)) || (point == 0x85u) ||
           (point == 0x2028u) || (point == 0x2029u);
}

// A line of the file as symbols after the `held` that are there, and as a line for each part of it. With no room for
// the lines it only counts them. The count of the symbols
static unsigned int gloss_line_taken(InterlinearVolume *volume, const char *line, unsigned long long size,
                                     unsigned int held, unsigned int page, int kept)
{
    unsigned int *const symbols = &volume->symbols[held];
    // Explicit cast: the caller holds the size of the file to the width of a count
    const unsigned int count = text_corpus_symbols((const unsigned char *)line, size, symbols, (unsigned int)size);
    unsigned int first = 0u;
    for (unsigned int at = 0u; at <= count; at += 1u)
    {
        if ((at < count) && !gloss_ends_line(symbols[at]))
        {
            continue;
        }
        if (kept)
        {
            volume->lines[volume->line_count] =
                (InterlinearLine){.span = {.first = held + first, .count = at - first}, .page = page};
        }
        volume->line_count += 1u;
        first = at + 1u;
    }
    return held + count;
}

// Every line of the pages, counted, and with `kept` put in the cells. A line that starts a page has a line end before
// it that no other such line has
static void gloss_walked(InterlinearVolume *volume, const char *bytes, unsigned long long size, int kept)
{
    unsigned long long at = 0ULL;
    unsigned int held = 0u;
    unsigned int page = 0u;
    int before = 1;
    volume->line_count = 0u;
    volume->page_count = 0u;
    while (at < size)
    {
        const embed_word span = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &bytes[at],
                                           .cap = (embed_word)(size - at), .other = "\r\n", .other_cap = 3u);
        const unsigned long long end = at + span;
        const int starts = !before && (end < size) && gloss_page(&bytes[at], span, &page);
        if (starts)
        {
            volume->page_count += 1u;
        }
        else if (volume->page_count != 0u)
        {
            held = gloss_line_taken(volume, &bytes[at], span, held, page, kept);
        }
        before = starts;
        at = end + 1ULL;
        at += ((at < size) && (bytes[end] == '\r') && (bytes[at] == '\n')) ? 1ULL : 0ULL;
    }
}

void interlinear_volume_released(InterlinearVolume *volume)
{
    platform_cell_released(volume->lines, volume->place);
    platform_cell_released(volume->symbols, volume->place);
    *volume = (InterlinearVolume){.place = volume->place};
}

int interlinear_volume_read(const char *path, unsigned int place, InterlinearVolume *volume)
{
    unsigned long long size = 0ULL;
    *volume = (InterlinearVolume){.place = place};
    const char *const bytes = (const char *)platform_file_mapped(path, &size);
    if (bytes == EMBED_NULL)
    {
        return 0;
    }
    // Both cells last as long as the volume, past this call: the persistent tier. A text has no more symbols than bytes
    volume->symbols = (size < 0xFFFFFFFFULL)
                          ? (unsigned int *)platform_cell_taken((size + 1ULL) * EMBED_SIZEOF(unsigned int), place,
                                                                PLATFORM_TIER_PERSISTENT)
                          : EMBED_NULL;
    if (volume->symbols != EMBED_NULL)
    {
        gloss_walked(volume, bytes, size, 0);
        volume->lines = (InterlinearLine *)platform_cell_cleared(
            volume->line_count + 1ULL, EMBED_SIZEOF(InterlinearLine), place, PLATFORM_TIER_PERSISTENT);
    }
    const int ok = volume->lines != EMBED_NULL;
    if (ok)
    {
        gloss_walked(volume, bytes, size, 1);
    }
    platform_file_unmapped((const unsigned char *)bytes, size);
    if (!ok)
    {
        interlinear_volume_released(volume);
    }
    return ok;
}

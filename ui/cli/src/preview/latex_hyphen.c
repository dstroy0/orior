// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// latex_hyphen.c: the places where TeX hyphenates a word, by the method of F. M. Liang. The language plugin gives the
// patterns and the exceptions in the table hyphenation of its typeset section.
//
// A pattern is a run of letters with a level at each place between them. A period stands for an end of the word. Each
// pattern that a word holds gives its levels to the word's places, and the highest level at a place stays. An odd level
// lets a hyphen go there, and an even one forbids it. A word of the exceptions takes its own hyphens instead
#include "latex_internal.h"

#include "../text/sort.h"

// The bounds of the tables: the patterns, the letters of one with its periods, and the exceptions. A pattern past them
// does not go in
#define HYPHEN_PATTERNS 5120u
#define HYPHEN_PATTERN_LETTERS 16u
#define HYPHEN_EXCEPTIONS 512u

// The fewest letters before a hyphen and after it, as \lefthyphenmin and \righthyphenmin set them for English
#define HYPHEN_LEFT 2u
#define HYPHEN_RIGHT 3u

// one pattern: its letters with zeros after them, and the level before each letter and after the last
typedef struct
{
    char letters[HYPHEN_PATTERN_LETTERS];
    unsigned char level[HYPHEN_PATTERN_LETTERS + 1u];
} HyphenPattern;

// one word of the exceptions: its letters with zeros after them, and a bit for each count of letters before a hyphen
typedef struct
{
    char letters[LATEX_HYPHEN_LETTERS + 1u];
    unsigned long long hyphens;
} HyphenException;

// The patterns in the order of their letters. Then the exceptions, how many of them come from the plugin, and whether
// they are in the order of their letters
static HyphenPattern s_patterns[HYPHEN_PATTERNS];
static unsigned int s_pattern_count;
static HyphenException s_exceptions[HYPHEN_EXCEPTIONS];
static unsigned int s_exception_count;
static unsigned int s_exceptions_loaded;
static int s_exceptions_sorted;

// two patterns in the order of the bytes of their letters
static int pattern_order(const void *one, const void *other)
{
    const embed_iword order = memor.cmp(&(MemoriaCfg){.src = one, .other = other, .bytes = HYPHEN_PATTERN_LETTERS});
    return (order > 0) - (order < 0);
}

// two exceptions in the order of the bytes of their letters
static int exception_order(const void *one, const void *other)
{
    const embed_iword order = memor.cmp(&(MemoriaCfg){.src = one, .other = other, .bytes = LATEX_HYPHEN_LETTERS + 1u});
    return (order > 0) - (order < 0);
}

// the pattern in the `length` bytes `text` put after the patterns, a digit the level of the place before its next letter
static void pattern_put(const char *text, unsigned int length)
{
    HyphenPattern made = {{0}, {0u}};
    unsigned int letters = 0u;
    for (unsigned int at = 0u; at < length; at += 1u)
    {
        if ((text[at] >= '0') && (text[at] <= '9'))
        {
            // a level is one digit
            made.level[letters] = (unsigned char)(text[at] - '0');
            continue;
        }
        if (letters >= HYPHEN_PATTERN_LETTERS)
        {
            return;
        }
        made.letters[letters] = text[at];
        letters += 1u;
    }
    if ((letters == 0u) || (s_pattern_count >= HYPHEN_PATTERNS))
    {
        return;
    }
    s_patterns[s_pattern_count] = made;
    s_pattern_count += 1u;
}

// the word in the `length` bytes `text` put after the exceptions, each - in it a place for a hyphen
static void exception_put(const char *text, unsigned int length)
{
    HyphenException made = {{0}, 0ULL};
    unsigned int letters = 0u;
    for (unsigned int at = 0u; at < length; at += 1u)
    {
        if (text[at] == '-')
        {
            made.hyphens |= 1ULL << letters;
            continue;
        }
        if (letters >= LATEX_HYPHEN_LETTERS)
        {
            return;
        }
        const int capital = (text[at] >= 'A') && (text[at] <= 'Z');
        // the small letter is 32 past the capital, inside a byte
        made.letters[letters] = capital ? (char)(text[at] + 32) : text[at];
        letters += 1u;
    }
    if ((letters == 0u) || (s_exception_count >= HYPHEN_EXCEPTIONS))
    {
        return;
    }
    s_exceptions[s_exception_count] = made;
    s_exception_count += 1u;
    s_exceptions_sorted = 0;
}

// each run of `length` bytes of `text` between blanks given to `put`
static void words_put(const char *text, unsigned long long length, void (*put)(const char *text, unsigned int length))
{
    static const char s_blanks[] = " \t\n";
    for (unsigned long long at = 0ULL; at < length;)
    {
        const unsigned long long start =
            at + cellul.span(&(CatenaFinitaCfg){.src = text + at, .cap = length - at, .other = s_blanks});
        const unsigned long long end =
            start + cellul.span_not(&(CatenaFinitaCfg){.src = text + start, .cap = length - start, .other = s_blanks});
        if (end > start)
        {
            // a run of the text is far inside a word
            put(text + start, (unsigned int)(end - start));
        }
        at = end;
    }
}

// the member `name` of the plugin's table hyphenation, each run between its blanks given to `put`
static void member_loaded(const char *name, unsigned int name_length,
                          void (*put)(const char *text, unsigned int length))
{
    unsigned long long bytes = 0ULL;
    LatexLinesCfg read = {
        .table = "hyphenation", .name = name, .name_length = name_length, .out = NULL, .bytes_out = &bytes};
    if (!latex_lines_read(&read) || (bytes == 0ULL))
    {
        return;
    }
    char *const text = g_platform_guard->temporary_buf_alloc(bytes, g_preview_owner);
    if (text == NULL)
    {
        return;
    }
    read.out = text;
    read.capacity = bytes;
    if (latex_lines_read(&read))
    {
        words_put(text, bytes, put);
    }
    g_platform_guard->buf_release(text, g_preview_owner);
}

void latex_hyphens_loaded(void)
{
    s_pattern_count = 0u;
    s_exception_count = 0u;
    member_loaded("patterns", 8u, pattern_put);
    member_loaded("exceptions", 10u, exception_put);
    s_exceptions_loaded = s_exception_count;
    s_exceptions_sorted = 0;
    int sorted = 1;
    for (unsigned int at = 1u; sorted && (at < s_pattern_count); at += 1u)
    {
        sorted = pattern_order(&s_patterns[at - 1u], &s_patterns[at]) <= 0;
    }
    if (!sorted)
    {
        EMBED_CALL(cli_sort, CliSortCfg, .base = s_patterns, .count = s_pattern_count, .size = sizeof(s_patterns[0]),
                   .order = pattern_order);
    }
}

void latex_hyphens_begun(void)
{
    // the exceptions of the text go. Where a search sorted them among the plugin's, the plugin gives its own again
    if (s_exception_count == s_exceptions_loaded)
    {
        return;
    }
    s_exception_count = 0u;
    member_loaded("exceptions", 10u, exception_put);
    s_exceptions_loaded = s_exception_count;
    s_exceptions_sorted = 0;
}

void latex_hyphens_put(const char *text, unsigned int length)
{
    words_put(text, length, exception_put);
}

// The first pattern from `low` to before `high` whose letter `place` is `letter` or past it. The patterns there share
// the letters before that place, and are in the order of the letter there
static unsigned int pattern_from(unsigned int low, unsigned int high, unsigned int place, unsigned int letter)
{
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if ((unsigned char)s_patterns[middle].letters[place] < letter)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return low;
}

// the exception of the `length` letters `word`, or NULL
static const HyphenException *exception_of(const char *word, unsigned int length)
{
    if (!s_exceptions_sorted)
    {
        EMBED_CALL(cli_sort, CliSortCfg, .base = s_exceptions, .count = s_exception_count,
                   .size = sizeof(s_exceptions[0]), .order = exception_order);
        s_exceptions_sorted = 1;
    }
    HyphenException asked = {{0}, 0ULL};
    memor.cpy(&(MemoriaCfg){.dst = asked.letters, .src = word, .bytes = length});
    unsigned int low = 0u;
    unsigned int high = s_exception_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = exception_order(&s_exceptions[middle], &asked);
        if (order == 0)
        {
            return &s_exceptions[middle];
        }
        low = (order < 0) ? middle + 1u : low;
        high = (order < 0) ? high : middle;
    }
    return NULL;
}

unsigned long long latex_hyphens_of(const char *word, unsigned int length)
{
    if ((length < HYPHEN_LEFT + HYPHEN_RIGHT) || (length > LATEX_HYPHEN_LETTERS))
    {
        return 0ULL;
    }
    // the places with HYPHEN_LEFT letters before them and HYPHEN_RIGHT after them
    const unsigned long long inside = ((1ULL << (length - HYPHEN_RIGHT + 1u)) - 1ULL) & ~((1ULL << HYPHEN_LEFT) - 1ULL);
    const HyphenException *const exception = exception_of(word, length);
    if (exception != NULL)
    {
        return exception->hyphens & inside;
    }
    // the word between two periods, and the level before each byte of it
    char dotted[LATEX_HYPHEN_LETTERS + 2u];
    unsigned char level[LATEX_HYPHEN_LETTERS + 3u] = {0u};
    dotted[0] = '.';
    memor.cpy(&(MemoriaCfg){.dst = dotted + 1u, .src = word, .bytes = length});
    dotted[length + 1u] = '.';
    const unsigned int whole = length + 2u;
    for (unsigned int start = 0u; start < whole; start += 1u)
    {
        // each letter narrows the patterns to those that hold it. The shortest of them comes first
        unsigned int low = 0u;
        unsigned int high = s_pattern_count;
        for (unsigned int place = 0u; (place < HYPHEN_PATTERN_LETTERS) && (start + place < whole); place += 1u)
        {
            const unsigned int letter = (unsigned char)dotted[start + place];
            low = pattern_from(low, high, place, letter);
            high = pattern_from(low, high, place, letter + 1u);
            if (low == high)
            {
                break;
            }
            const HyphenPattern *const held = &s_patterns[low];
            if ((place + 1u < HYPHEN_PATTERN_LETTERS) && (held->letters[place + 1u] != '\0'))
            {
                continue;
            }
            for (unsigned int at = 0u; at <= place + 1u; at += 1u)
            {
                level[start + at] = (held->level[at] > level[start + at]) ? held->level[at] : level[start + at];
            }
        }
    }
    unsigned long long hyphens = 0ULL;
    for (unsigned int letters = HYPHEN_LEFT; letters + HYPHEN_RIGHT <= length; letters += 1u)
    {
        // the period moves each place of the word one past its count of letters
        hyphens |= ((level[letters + 1u] & 1u) != 0u) ? (1ULL << letters) : 0ULL;
    }
    return hyphens & inside;
}

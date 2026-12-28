// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// unicode_form.c: the canonical forms, by binary searches of three tables and by the rule of the syllables of Hangul
#include "unicode_form.h"
#include "embed_types.h"
#include "unicode_form_tables.h"

// A syllable of Hangul is a lead, a vowel and a tail that can be absent. Its number counts through them in that order
#define HANGUL_SYLLABLE 0xAC00u
#define HANGUL_LEAD 0x1100u
#define HANGUL_VOWEL 0x1161u
#define HANGUL_TAIL 0x11A7u
#define HANGUL_LEADS 19u
#define HANGUL_VOWELS 21u
#define HANGUL_TAILS 28u
#define HANGUL_SYLLABLES (HANGUL_LEADS * HANGUL_VOWELS * HANGUL_TAILS)

// the class of a mark, which orders it among the marks of a letter, or 0 for a letter
static unsigned int unicode_form_order(unsigned int point)
{
    unsigned int low = 0u;
    unsigned int high = UNICODE_FORM_RUN_COUNT;
    while ((low + 1u) < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int past = s_unicode_form_runs[middle].first > point;
        high = past ? middle : high;
        low = past ? low : middle;
    }
    const UnicodeFormRun *const run = &s_unicode_form_runs[low];
    return ((point >= run->first) && (point <= run->last)) ? run->order : 0u;
}

// the row of a code point in the parts, or EMBED_NULL
static const UnicodeFormPart *unicode_form_part(unsigned int point)
{
    unsigned int low = 0u;
    unsigned int high = UNICODE_FORM_PART_COUNT;
    while ((low + 1u) < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int past = s_unicode_form_parts[middle].point > point;
        high = past ? middle : high;
        low = past ? low : middle;
    }
    return (s_unicode_form_parts[low].point == point) ? &s_unicode_form_parts[low] : EMBED_NULL;
}

unsigned int unicode_form_parts(unsigned int point, unsigned int parts[UNICODE_FORM_PARTS])
{
    if ((point >= HANGUL_SYLLABLE) && (point < (HANGUL_SYLLABLE + HANGUL_SYLLABLES)))
    {
        const unsigned int number = point - HANGUL_SYLLABLE;
        parts[0] = HANGUL_LEAD + (number / (HANGUL_VOWELS * HANGUL_TAILS));
        parts[1] = HANGUL_VOWEL + ((number / HANGUL_TAILS) % HANGUL_VOWELS);
        parts[2] = HANGUL_TAIL + (number % HANGUL_TAILS);
        return ((number % HANGUL_TAILS) != 0u) ? 3u : 2u;
    }
    // Only the first of two parts decomposes again. The second ones come from the last to the first
    unsigned int tail[UNICODE_FORM_PARTS];
    unsigned int tails = 0u;
    parts[0] = point;
    const UnicodeFormPart *part = unicode_form_part(point);
    while (part != EMBED_NULL)
    {
        parts[0] = part->first;
        if (part->second != 0u)
        {
            tail[tails] = part->second;
            tails += 1u;
        }
        part = unicode_form_part(part->first);
    }
    for (unsigned int at = 0u; at < tails; at += 1u)
    {
        parts[at + 1u] = tail[tails - 1u - at];
    }
    return tails + 1u;
}

unsigned int unicode_form_decomposed(const unsigned int *symbols, unsigned int count, unsigned int *form)
{
    unsigned int held = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        unsigned int parts[UNICODE_FORM_PARTS];
        const unsigned int part_count = unicode_form_parts(symbols[at], parts);
        for (unsigned int part = 0u; (form != EMBED_NULL) && (part < part_count); part += 1u)
        {
            // A mark goes before each mark of a higher class that comes just before it. The marks of one letter are few
            const unsigned int order = unicode_form_order(parts[part]);
            unsigned int to = held + part;
            while ((order != 0u) && (to > 0u) && (unicode_form_order(form[to - 1u]) > order))
            {
                form[to] = form[to - 1u];
                to -= 1u;
            }
            form[to] = parts[part];
        }
        held += part_count;
    }
    return held;
}

// what two code points compose to, or 0 where they do not
static unsigned int unicode_form_pair(unsigned int first, unsigned int second)
{
    if ((first >= HANGUL_LEAD) && (first < (HANGUL_LEAD + HANGUL_LEADS)) && (second >= HANGUL_VOWEL) &&
        (second < (HANGUL_VOWEL + HANGUL_VOWELS)))
    {
        return HANGUL_SYLLABLE + ((((first - HANGUL_LEAD) * HANGUL_VOWELS) + (second - HANGUL_VOWEL)) * HANGUL_TAILS);
    }
    if ((first >= HANGUL_SYLLABLE) && (first < (HANGUL_SYLLABLE + HANGUL_SYLLABLES)) &&
        (((first - HANGUL_SYLLABLE) % HANGUL_TAILS) == 0u) && (second > HANGUL_TAIL) &&
        (second < (HANGUL_TAIL + HANGUL_TAILS)))
    {
        return first + (second - HANGUL_TAIL);
    }
    unsigned int low = 0u;
    unsigned int high = UNICODE_FORM_PAIR_COUNT;
    while ((low + 1u) < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const UnicodeFormPair *const pair = &s_unicode_form_pairs[middle];
        const int past = (pair->first > first) || ((pair->first == first) && (pair->second > second));
        high = past ? middle : high;
        low = past ? low : middle;
    }
    const UnicodeFormPair *const found = &s_unicode_form_pairs[low];
    return ((found->first == first) && (found->second == second)) ? found->point : 0u;
}

unsigned int unicode_form_composed(unsigned int *symbols, unsigned int count)
{
    unsigned int held = 0u;
    // the place of the last letter that stays, and `count` before there is one
    unsigned int letter = count;
    // the class of the last code point that stays after that letter
    unsigned int before = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int point = symbols[at];
        const unsigned int order = unicode_form_order(point);
        // A mark reaches its letter where no mark of its class or a higher one stands between them
        const int next = (letter != count) && ((held == (letter + 1u)) || ((before != 0u) && (before < order)));
        const unsigned int whole = next ? unicode_form_pair(symbols[letter], point) : 0u;
        if (whole != 0u)
        {
            symbols[letter] = whole;
            continue;
        }
        letter = (order == 0u) ? held : letter;
        before = order;
        symbols[held] = point;
        held += 1u;
    }
    return held;
}

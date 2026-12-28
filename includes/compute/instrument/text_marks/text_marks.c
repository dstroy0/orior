// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// text_marks.c: the text in form D, and one walk that drops the marks
#include "text_marks.h"
#include "../unicode_class/unicode_class.h"
#include "../unicode_form/unicode_form.h"
#include "platform/platform.h"

const unsigned int text_marks_tones[TEXT_MARKS_TONES] = {0x0301u, 0x0300u, 0x0309u, 0x0303u, 0x0323u};

static int text_marks_named(const TextMarksCfg *args, unsigned int point)
{
    if (args->marks == EMBED_NULL)
    {
        return unicode_class(point).type == UNICODE_TYPE_NONSPACING_MARK;
    }
    int named = 0;
    for (unsigned int at = 0u; at < args->mark_count; at += 1u)
    {
        named = named || (args->marks[at] == point);
    }
    return named;
}

int text_marks_off(const TextMarksCfg *args)
{
    const unsigned int size = unicode_form_decomposed(args->symbols, args->count, EMBED_NULL);
    // The caller keeps the form past this call: the persistent tier
    unsigned int *const form = (unsigned int *)platform_cell_taken(
        ((unsigned long long)size + 1ULL) * EMBED_SIZEOF(unsigned int), args->place, PLATFORM_TIER_PERSISTENT);
    *args->form = form;
    *args->form_count = 0u;
    *args->carried = 0u;
    if (form == EMBED_NULL)
    {
        return 0;
    }
    (void)unicode_form_decomposed(args->symbols, args->count, form);
    unsigned int held = 0u;
    for (unsigned int at = 0u; at < size; at += 1u)
    {
        const unsigned int point = form[at];
        if (!text_marks_named(args, point))
        {
            form[held] = point;
            held += 1u;
        }
    }
    *args->form_count = held;
    *args->carried = size - held;
    return 1;
}

unsigned int text_marks_bare(const unsigned int *symbols, unsigned int count, unsigned int *bare)
{
    unsigned int held = 0u;
    int spaced = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // The second code point of a lower case is a mark, and so it drops. A letter of the twenty-six is a first part
        unsigned int lower[2];
        unsigned int parts[UNICODE_FORM_PARTS];
        (void)unicode_lower(symbols[at], lower);
        (void)unicode_form_parts(lower[0], parts);
        if ((parts[0] >= 'a') && (parts[0] <= 'z'))
        {
            if (spaced && (held != 0u))
            {
                bare[held] = ' ';
                held += 1u;
            }
            spaced = 0;
            bare[held] = parts[0];
            held += 1u;
            continue;
        }
        spaced = spaced || unicode_space(parts[0]);
    }
    return held;
}

double text_marks_latin_share(const unsigned int *symbols, unsigned int count)
{
    unsigned int letters = 0u;
    unsigned int latin = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        unsigned int parts[UNICODE_FORM_PARTS];
        unsigned int lower[2];
        (void)unicode_form_parts(symbols[at], parts);
        (void)unicode_lower(parts[0], lower);
        letters += (unicode_class(symbols[at]).type == UNICODE_TYPE_LETTER) ? 1u : 0u;
        latin += ((lower[0] >= 'a') && (lower[0] <= 'z')) ? 1u : 0u;
    }
    return (letters != 0u) ? ((double)latin / (double)letters) : 0.0;
}

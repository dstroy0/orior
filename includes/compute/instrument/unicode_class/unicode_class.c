// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// unicode_class.c: the class of a code point, by a binary search of the runs
#include "unicode_class.h"
#include "embed_types.h"
#include "unicode_class_tables.h"

#define UNICODE_DOTTED_CAPITAL 0x0130u
#define UNICODE_DOT_ABOVE 0x0307u

UnicodeClass unicode_class(unsigned int point)
{
    unsigned int low = 0u;
    unsigned int high = UNICODE_CLASS_RUNS;
    if (point > 0x10FFFFu)
    {
        return (UnicodeClass){.script = UNICODE_SCRIPT_NONE, .type = UNICODE_TYPE_OTHER};
    }
    while ((low + 1u) < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int past = s_unicode_class_runs[middle].first > point;
        high = past ? middle : high;
        low = past ? low : middle;
    }
    // The generator writes only the numbers of the two enums, and so each cast names a member
    return (UnicodeClass){.script = (UnicodeScript)s_unicode_class_runs[low].script,
                          .type = (UnicodeType)s_unicode_class_runs[low].type};
}

int unicode_space(unsigned int point)
{
    return ((point >= 0x09u) && (point <= 0x0Du)) || ((point >= 0x1Cu) && (point <= 0x20u)) || (point == 0x85u) ||
           (point == 0xA0u) || (point == 0x1680u) || ((point >= 0x2000u) && (point <= 0x200Au)) || (point == 0x2028u) ||
           (point == 0x2029u) || (point == 0x202Fu) || (point == 0x205Fu) || (point == 0x3000u);
}

int unicode_printable(unsigned int point)
{
    unsigned int low = 0u;
    unsigned int high = UNICODE_HIDDEN_RUNS;
    while ((low + 1u) < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int past = s_unicode_hidden_runs[middle].first > point;
        high = past ? middle : high;
        low = past ? low : middle;
    }
    return (point <= 0x10FFFFu) && (point > s_unicode_hidden_runs[low].last);
}

unsigned int unicode_lower(unsigned int point, unsigned int lower[2])
{
    lower[0] = point;
    if (point == UNICODE_DOTTED_CAPITAL)
    {
        lower[0] = 'i';
        lower[1] = UNICODE_DOT_ABOVE;
        return 2u;
    }
    unsigned int low = 0u;
    unsigned int high = UNICODE_LOWER_RUNS;
    while ((low + 1u) < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int past = s_unicode_lower_runs[middle].first > point;
        high = past ? middle : high;
        low = past ? low : middle;
    }
    const UnicodeLowerRun *const run = &s_unicode_lower_runs[low];
    if ((point >= run->first) && (point <= run->last) && (((point - run->first) % run->step) == 0u))
    {
        // Explicit casts: a code point and a delta both fit an int, and their sum is a code point
        lower[0] = (unsigned int)((int)point + run->delta);
    }
    return 1u;
}

unsigned int unicode_encoded(unsigned int point, char bytes[4])
{
    // the marker of a first byte by the count of the bytes after it, which hold six bits each
    static const unsigned int markers[4] = {0x00u, 0xC0u, 0xE0u, 0xF0u};
    const unsigned int follows = (point < 0x80u) ? 0u : ((point < 0x800u) ? 1u : ((point < 0x10000u) ? 2u : 3u));
    // Explicit casts keep the low byte of each value, and no value has a bit past it
    bytes[0] = (char)(unsigned char)(markers[follows] | (point >> (6u * follows)));
    for (unsigned int at = 1u; at <= follows; at += 1u)
    {
        bytes[at] = (char)(unsigned char)(0x80u | ((point >> (6u * (follows - at))) & 0x3Fu));
    }
    return follows + 1u;
}

// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// unicode_class.c: the class of a code point, by a binary search of the runs
#include "unicode_class.h"
#include "embed_types.h"
#include "unicode_class_tables.h"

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
           (point == 0xA0u) || (point == 0x1680u) || ((point >= 0x2000u) && (point <= 0x200Au)) ||
           (point == 0x2028u) || (point == 0x2029u) || (point == 0x202Fu) || (point == 0x205Fu) || (point == 0x3000u);
}

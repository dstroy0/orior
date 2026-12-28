// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// word_length.c: one walk counts the words of each length, and the mean and the deviation come from those counts
#include "word_length.h"
#include "../unicode_class/unicode_class.h"
#include "base/arith/arith.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "platform/platform.h"

#define WORD_LENGTH_UNMARKED 6u

static const char *const s_unmarked[WORD_LENGTH_UNMARKED] = {"chinese", "japanese", "thai", "burmese", "khmer", "lao"};

int word_length_marked(const char *language)
{
    int marked = 1;
    for (unsigned int at = 0u; at < WORD_LENGTH_UNMARKED; at += 1u)
    {
        marked = marked && !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = language, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                       .other = s_unmarked[at], .other_cap = PLATFORM_TEXT_TO_TERMINATOR);
    }
    return marked;
}

int word_length_read(const unsigned int *symbols, unsigned int count, unsigned int least, WordLength *lengths)
{
    unsigned int found[WORD_LENGTH_SHARES] = {0u};
    unsigned int words = 0u;
    unsigned int length = 0u;
    // the end of the text ends a word as a space does
    for (unsigned int at = 0u; at <= count; at += 1u)
    {
        if ((at < count) && !unicode_space(symbols[at]))
        {
            length += (length < WORD_LENGTH_LONGEST) ? 1u : 0u;
            continue;
        }
        found[length] += (length != 0u) ? 1u : 0u;
        words += (length != 0u) ? 1u : 0u;
        length = 0u;
    }
    if ((words == 0u) || (words < least))
    {
        return 0;
    }
    unsigned long long sum = 0ULL;
    for (unsigned int at = 0u; at < WORD_LENGTH_SHARES; at += 1u)
    {
        sum += (unsigned long long)found[at] * at;
        lengths->shares[at] = (double)found[at] / (double)words;
    }
    const double mean = (double)sum / (double)words;
    double squares = 0.0;
    for (unsigned int at = 0u; at < WORD_LENGTH_SHARES; at += 1u)
    {
        const double apart = (double)at - mean;
        squares += (double)found[at] * apart * apart;
    }
    lengths->mean_and_deviation[0] = mean;
    lengths->mean_and_deviation[1] = arith_root(squares / (double)words);
    return 1;
}

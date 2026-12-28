// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// indic_text.c: the offsets of the Indic blocks, and the clusters of a text. One sort by the symbols puts equal
// clusters together, and a second by the text gives them their numbers
#include "indic_text.h"
#include "../unicode_class/unicode_class.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

// Ten blocks from Devanagari to Sinhala follow each other: Devanagari, Bengali, Gurmukhi, Gujarati, Oriya, Tamil,
// Telugu, Kannada, Malayalam and Sinhala
#define INDIC_TEXT_FIRST 0x0900u
#define INDIC_TEXT_PAST 0x0E00u
#define INDIC_TEXT_BLOCK 0x80u
#define INDIC_TEXT_CONSONANT 0x15u
#define INDIC_TEXT_ROW 5u
#define INDIC_TEXT_CONSONANTS (INDIC_TEXT_ROW * INDIC_TEXT_ROW)
// the offset of the virama in every block, which binds two consonants into one unit
#define INDIC_TEXT_VIRAMA 0x4Du

// a cluster by its symbols, its place in the text, and the place of the first cluster equal to it
typedef struct
{
    const unsigned int *symbols;
    unsigned int length;
    unsigned int at;
    unsigned int first;
} IndicTextCluster;

static int indic_text_inside(unsigned int symbol)
{
    return (symbol >= INDIC_TEXT_FIRST) && (symbol < INDIC_TEXT_PAST);
}

void indic_text_aligned(const unsigned int *symbols, unsigned int count, int folded, unsigned int *aligned)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int symbol = symbols[at];
        if (!indic_text_inside(symbol))
        {
            aligned[at] = symbol;
            continue;
        }
        unsigned int offset = symbol % INDIC_TEXT_BLOCK;
        if (folded && (offset >= INDIC_TEXT_CONSONANT) && (offset < (INDIC_TEXT_CONSONANT + INDIC_TEXT_CONSONANTS)))
        {
            // the last of a row is the nasal, a sound of its own
            const unsigned int column = (offset - INDIC_TEXT_CONSONANT) % INDIC_TEXT_ROW;
            offset -= (column != (INDIC_TEXT_ROW - 1u)) ? column : 0u;
        }
        aligned[at] = INDIC_TEXT_SEAT + offset;
    }
}

static int indic_text_unsigned_order(unsigned int left, unsigned int right)
{
    return (left == right) ? 0 : ((left < right) ? -1 : 1);
}

// The shorter cluster first, then the bytes of the symbols. Any order that puts equal clusters together serves
static int indic_text_symbols_order(const void *left, const void *right)
{
    const IndicTextCluster *const one = (const IndicTextCluster *)left;
    const IndicTextCluster *const other = (const IndicTextCluster *)right;
    if (one->length != other->length)
    {
        return indic_text_unsigned_order(one->length, other->length);
    }
    const embed_iword differs = EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->symbols, .other = other->symbols,
                                           .bytes = (embed_word)one->length * EMBED_SIZEOF(unsigned int));
    return (differs == 0) ? 0 : ((differs < 0) ? -1 : 1);
}

static int indic_text_place_order(const void *left, const void *right)
{
    return indic_text_unsigned_order(((const IndicTextCluster *)left)->at, ((const IndicTextCluster *)right)->at);
}

// the clusters of the text in its order, and their count
static unsigned int indic_text_cut(const IndicTextClustersCfg *args, IndicTextCluster *cut)
{
    unsigned int clusters = 0u;
    int joined = 0;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const unsigned int symbol = args->symbols[at];
        const UnicodeType type = unicode_class(symbol).type;
        const int mark = (type == UNICODE_TYPE_NONSPACING_MARK) || (type == UNICODE_TYPE_OTHER_MARK);
        if ((clusters == 0u) || (!mark && !joined))
        {
            cut[clusters] = (IndicTextCluster){.symbols = &args->symbols[at], .at = clusters};
            clusters += 1u;
        }
        cut[clusters - 1u].length += 1u;
        joined = indic_text_inside(symbol) && ((symbol % INDIC_TEXT_BLOCK) == INDIC_TEXT_VIRAMA);
    }
    return clusters;
}

int indic_text_clusters(const IndicTextClustersCfg *args)
{
    *args->cluster_count = 0u;
    *args->distinct = 0u;
    if (args->count == 0u)
    {
        return 1;
    }
    IndicTextCluster *const cut = (IndicTextCluster *)platform_cell_cleared(
        (unsigned long long)args->count * 2ULL, EMBED_SIZEOF(IndicTextCluster), args->place, PLATFORM_TIER_TEMPORARY);
    if (cut == EMBED_NULL)
    {
        return 0;
    }
    const unsigned int clusters = indic_text_cut(args, cut);
    // The sort keeps the order of equal clusters. The first of a run of them is then the first in the text
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = cut, .bytes = EMBED_SIZEOF(IndicTextCluster),
                     .scratch = &cut[args->count], .count = (embed_word)clusters, .order = indic_text_symbols_order);
    unsigned int first = 0u;
    for (unsigned int at = 0u; at < clusters; at += 1u)
    {
        first = ((at == 0u) || (indic_text_symbols_order(&cut[at - 1u], &cut[at]) != 0)) ? cut[at].at : first;
        cut[at].first = first;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = cut, .bytes = EMBED_SIZEOF(IndicTextCluster),
                     .scratch = &cut[args->count], .count = (embed_word)clusters, .order = indic_text_place_order);
    unsigned int distinct = 0u;
    for (unsigned int at = 0u; at < clusters; at += 1u)
    {
        // a cluster is its own first, or it takes the number of the first, which comes before it
        args->clusters[at] = (cut[at].first == at) ? distinct : args->clusters[cut[at].first];
        distinct += (cut[at].first == at) ? 1u : 0u;
    }
    *args->cluster_count = clusters;
    *args->distinct = distinct;
    platform_cell_released(cut, args->place);
    return 1;
}

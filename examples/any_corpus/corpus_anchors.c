// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// corpus_anchors.c: the drawn needles, the four rules, and the places of each symbol
#include "corpus_anchors.h"
#include "memoria_operor/memoria_operor.h"

// the offsets of a cell of the needle, as each anchor has one
#define CORPUS_ANCHORS_CELL (CORPUS_ANCHORS_NEEDLE / CORPUS_ANCHORS)

static const char *const s_rules[CORPUS_ANCHORS_RULES] = {"rarest", "spread", "jittered", "cell_rarest"};

const char *corpus_anchors_rule_name(CorpusAnchorsRule rule)
{
    return s_rules[rule];
}

void corpus_anchors_needles(const ByteCorpus *corpus, int independent, CorpusNeedle needles[CORPUS_ANCHORS_TRIALS])
{
    unsigned int alphabet[BYTE_CORPUS_WIDTH];
    unsigned int size = 0u;
    ZetaTwister twister;
    for (unsigned int symbol = 0u; symbol < BYTE_CORPUS_WIDTH; symbol += 1u)
    {
        alphabet[size] = symbol;
        size += (corpus->counts[symbol] != 0u) ? 1u : 0u;
    }
    twister_seed(&twister, CORPUS_ANCHORS_SEED);
    for (unsigned int trial = 0u; trial < CORPUS_ANCHORS_TRIALS; trial += 1u)
    {
        CorpusNeedle *const needle = &needles[trial];
        // both sources draw a start, as one of them then draws the symbols too
        const unsigned int start = twister_below(&twister, corpus->count - CORPUS_ANCHORS_NEEDLE);
        needle->start = independent ? CORPUS_ANCHORS_UNPLANTED : start;
        for (unsigned int at = 0u; at < CORPUS_ANCHORS_NEEDLE; at += 1u)
        {
            needle->symbols[at] = independent ? alphabet[twister_below(&twister, size)] : corpus->symbols[start + at];
        }
    }
}

// the first offset from `low` to below `high` with the rarest symbol, of those that `taken` does not have
static unsigned int corpus_anchors_rarest(const ByteCorpus *corpus, const CorpusNeedle *needle, unsigned int low,
                                          unsigned int high, const int taken[CORPUS_ANCHORS_NEEDLE])
{
    unsigned int best = CORPUS_ANCHORS_NEEDLE;
    for (unsigned int at = low; at < high; at += 1u)
    {
        if (!taken[at] && ((best == CORPUS_ANCHORS_NEEDLE) ||
                           (corpus->counts[needle->symbols[at]] < corpus->counts[needle->symbols[best]])))
        {
            best = at;
        }
    }
    return best;
}

void corpus_anchors_offsets(const ByteCorpus *corpus, const CorpusNeedle *needle, CorpusAnchorsRule rule,
                            unsigned int offsets[CORPUS_ANCHORS])
{
    // the even steps over 23 offsets, where a half goes to the even number: 0, 11.5 and 23
    static const unsigned int even[CORPUS_ANCHORS] = {0u, 12u, CORPUS_ANCHORS_NEEDLE - 1u};
    int taken[CORPUS_ANCHORS_NEEDLE] = {0};
    ZetaTwister twister;
    // each needle has the drawn offsets of one seed
    twister_seed(&twister, CORPUS_ANCHORS_SEED);
    for (unsigned int anchor = 0u; anchor < CORPUS_ANCHORS; anchor += 1u)
    {
        const unsigned int low = anchor * CORPUS_ANCHORS_CELL;
        switch (rule)
        {
        case CORPUS_ANCHORS_RAREST:
            offsets[anchor] = corpus_anchors_rarest(corpus, needle, 0u, CORPUS_ANCHORS_NEEDLE, taken);
            break;
        case CORPUS_ANCHORS_CELL_RAREST:
            offsets[anchor] = corpus_anchors_rarest(corpus, needle, low, low + CORPUS_ANCHORS_CELL, taken);
            break;
        case CORPUS_ANCHORS_JITTERED:
            offsets[anchor] = low + twister_below(&twister, CORPUS_ANCHORS_CELL);
            break;
        case CORPUS_ANCHORS_SPREAD:
        case CORPUS_ANCHORS_RULES:
        default:
            offsets[anchor] = even[anchor];
            break;
        }
        taken[offsets[anchor]] = 1;
    }
}

double corpus_anchors_predicted(const ByteCorpus *corpus, const CorpusNeedle *needle,
                                const unsigned int offsets[CORPUS_ANCHORS])
{
    double predicted = (double)corpus->count - (double)CORPUS_ANCHORS_NEEDLE;
    for (unsigned int anchor = 0u; anchor < CORPUS_ANCHORS; anchor += 1u)
    {
        predicted *= (double)corpus->counts[needle->symbols[offsets[anchor]]] / (double)corpus->count;
    }
    return predicted;
}

int corpus_anchors_places(const ByteCorpus *corpus, unsigned int place, CorpusPlaces *places)
{
    unsigned int next[BYTE_CORPUS_WIDTH];
    places->firsts[0] = 0u;
    for (unsigned int symbol = 0u; symbol < BYTE_CORPUS_WIDTH; symbol += 1u)
    {
        next[symbol] = places->firsts[symbol];
        places->firsts[symbol + 1u] = places->firsts[symbol] + corpus->counts[symbol];
    }
    // The caller keeps the places past this call: the persistent tier
    places->places = (unsigned int *)platform_cell_taken((unsigned long long)corpus->count * EMBED_SIZEOF(unsigned int),
                                                         place, PLATFORM_TIER_PERSISTENT);
    for (unsigned int at = 0u; (places->places != EMBED_NULL) && (at < corpus->count); at += 1u)
    {
        places->places[next[corpus->symbols[at]]] = at;
        next[corpus->symbols[at]] += 1u;
    }
    return places->places != EMBED_NULL;
}

static int corpus_anchors_value_order(const void *left, const void *right)
{
    const double one = *(const double *)left;
    const double other = *(const double *)right;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

double corpus_anchors_median(double *values, double *spare, unsigned int count)
{
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = values, .bytes = EMBED_SIZEOF(double), .scratch = spare,
                     .count = (embed_word)count, .order = corpus_anchors_value_order);
    return ((count % 2u) != 0u) ? values[count / 2u] : ((values[(count / 2u) - 1u] + values[count / 2u]) / 2.0);
}

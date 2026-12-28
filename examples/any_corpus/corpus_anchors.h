// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// corpus_anchors.h: needles for a corpus, and four rules that choose which symbols of a needle to look for first.
//
// An anchor is a condition from the needle itself. A place with the whole needle meets every anchor, whatever chose
// them. Thus a rule cannot lose a true place. It changes how many false ones pass, and that is a cost
#ifndef CORPUS_ANCHORS_H
#define CORPUS_ANCHORS_H
#include "byte_corpus.h"

// the symbols of a needle, the anchors of a rule, the needles of a source, and the seed that draws them
#define CORPUS_ANCHORS_NEEDLE 24u
#define CORPUS_ANCHORS 3u
#define CORPUS_ANCHORS_TRIALS 200u
#define CORPUS_ANCHORS_SEED 0xA9C40u
// the fewest symbols of a corpus that the needles are fair to
#define CORPUS_ANCHORS_FLOOR 50000u

// Rarity over the whole needle, even steps, one place in each of three cells, and rarity inside each cell
typedef enum
{
    CORPUS_ANCHORS_RAREST = 0,
    CORPUS_ANCHORS_SPREAD,
    CORPUS_ANCHORS_JITTERED,
    CORPUS_ANCHORS_CELL_RAREST,
    CORPUS_ANCHORS_RULES
} CorpusAnchorsRule;

const char *corpus_anchors_rule_name(CorpusAnchorsRule rule);

// A needle, and where the corpus has it. The value CORPUS_ANCHORS_UNPLANTED is for a needle from the alphabet alone
#define CORPUS_ANCHORS_UNPLANTED 0xFFFFFFFFu
typedef struct
{
    unsigned int symbols[CORPUS_ANCHORS_NEEDLE];
    unsigned int start;
} CorpusNeedle;

// The needles of one source: with `independent`, drawn over the alphabet, and else cut from the corpus. A needle from
// the corpus always has one true place, and a pattern that no one knows almost never has one
void corpus_anchors_needles(const ByteCorpus *corpus, int independent, CorpusNeedle needles[CORPUS_ANCHORS_TRIALS]);

// the anchors of a needle by a rule, as offsets in it
void corpus_anchors_offsets(const ByteCorpus *corpus, const CorpusNeedle *needle, CorpusAnchorsRule rule,
                            unsigned int offsets[CORPUS_ANCHORS]);

// how many places pass where the anchors are independent: the product of the rates of their symbols
double corpus_anchors_predicted(const ByteCorpus *corpus, const CorpusNeedle *needle,
                                const unsigned int offsets[CORPUS_ANCHORS]);

// The places of each symbol in order, those of one symbol after those of the one before it. `firsts` has where each
// symbol starts, and one more. The places are a cell of the owner at `place` that the caller gives back
typedef struct
{
    unsigned int *places;
    unsigned int firsts[BYTE_CORPUS_WIDTH + 1u];
} CorpusPlaces;

// 1, or 0 where the pool cannot meet the cell
int corpus_anchors_places(const ByteCorpus *corpus, unsigned int place, CorpusPlaces *places);

// the middle value, or the mean of the two in the middle. `spare` holds as many values, and the sort writes over both
double corpus_anchors_median(double *values, double *spare, unsigned int count);

#endif

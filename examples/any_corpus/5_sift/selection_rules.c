// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: ANY-5-001
//
// Four rules of selection on the same needles, and the two columns that answer different questions.
//
//   Usage:  examples/any_corpus/build_any_corpus.sh selection_rules corpus.sym [more.sym ...]
//
// An anchor is a condition from the needle. A place with the needle in it meets every anchor, whatever chose them. Thus
// the rule cannot change what is correct. It changes how many false places pass, and that is a cost. The program prints
// both, and only one of them can move.
//
// The column of the size error is the other half. The product of the rates is right where the anchors refute apart from
// each other. Rarity chooses the symbols that are the least likely to do that, as the rare half of the symbols comes in
// passages. A cascade of rare anchors then lets more places pass than the product predicts.
//
// The source of the needle changes the answer, and the program takes two. A needle from the corpus has one true place,
// and that one is no false place. A real pattern has any width and no one knows it, and it almost never comes in the
// corpus. A needle drawn over the same alphabet is that question.
#include "platform/platform.h"

#include "../corpus_anchors.h"

#define RULES_PLACE platform_place_g_program_owner

// a corpus at 4 bytes a symbol, and the places of its symbols
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

// How many places meet every anchor of a needle. `found` takes 1 where its own place is one of them
static unsigned int rules_survivors(const ByteCorpus *corpus, const CorpusPlaces *places, const CorpusNeedle *needle,
                                    const unsigned int offsets[CORPUS_ANCHORS], int *found)
{
    unsigned int count = 0u;
    const unsigned int first = needle->symbols[offsets[0]];
    *found = 0;
    for (unsigned int at = places->firsts[first]; at < places->firsts[first + 1u]; at += 1u)
    {
        // The start can be before the corpus or run past its end, as an anchor reads its own symbol alone
        const long long start = (long long)places->places[at] - (long long)offsets[0];
        int held = 1;
        for (unsigned int anchor = 1u; held && (anchor < CORPUS_ANCHORS); anchor += 1u)
        {
            const long long there = start + (long long)offsets[anchor];
            held = (there >= 0LL) && (there < (long long)corpus->count) &&
                   (corpus->symbols[there] == needle->symbols[offsets[anchor]]);
        }
        count += held ? 1u : 0u;
        *found = *found || (held && (start == (long long)needle->start));
    }
    return count;
}

// the row of one rule on the needles of one source
static void rules_row_put(VerbaLinea *line, const ByteCorpus *corpus, const CorpusPlaces *places,
                          const CorpusNeedle *needles, CorpusAnchorsRule rule, const char *source)
{
    double errors[CORPUS_ANCHORS_TRIALS];
    double spare[CORPUS_ANCHORS_TRIALS];
    unsigned int error_count = 0u;
    unsigned int lost = 0u;
    double passed = 0.0;
    for (unsigned int trial = 0u; trial < CORPUS_ANCHORS_TRIALS; trial += 1u)
    {
        const CorpusNeedle *const needle = &needles[trial];
        const int planted = needle->start != CORPUS_ANCHORS_UNPLANTED;
        unsigned int offsets[CORPUS_ANCHORS];
        int found = 0;
        corpus_anchors_offsets(corpus, needle, rule, offsets);
        const unsigned int survivors = rules_survivors(corpus, places, needle, offsets, &found);
        const double predicted = corpus_anchors_predicted(corpus, needle, offsets);
        // the needle's own place is not a false one
        const unsigned int excess = (planted && (survivors != 0u)) ? (survivors - 1u) : survivors;
        passed += (double)excess;
        errors[error_count] = (double)excess / predicted;
        error_count += (predicted > 0.0) ? 1u : 0u;
        lost += (planted && !found) ? 1u : 0u;
    }
    mmgr_line_put(line, "  ");
    byte_corpus_name_put(line, corpus_anchors_rule_name(rule), 14u);
    byte_corpus_name_put(line, source, 13u);
    byte_corpus_number_put(line, passed / (double)CORPUS_ANCHORS_TRIALS, 1u, 13u);
    byte_corpus_number_put(line, corpus_anchors_median(errors, spare, error_count), 2u, 13u);
    if (lost == 0u)
    {
        mmgr_line_put(line, "NONE\n");
        return;
    }
    mmgr_line_decimal(line, lost, 1u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, CORPUS_ANCHORS_TRIALS, 1u);
    mmgr_line_ch(line, '\n');
}

// The table of one corpus. 1, or 0 where the pool cannot meet the places
static int rules_corpus_put(VerbaLinea *line, const char *path, const ByteCorpus *corpus)
{
    CorpusNeedle needles[CORPUS_ANCHORS_TRIALS];
    CorpusPlaces places;
    char name[BYTE_CORPUS_NAME];
    if (!corpus_anchors_places(corpus, RULES_PLACE, &places))
    {
        return 0;
    }
    byte_corpus_name(path, 1, name);
    mmgr_line_put(line, name);
    mmgr_line_put(line, ", ");
    mmgr_line_decimal(line, corpus->count, 1u);
    mmgr_line_put(line, " symbols over ");
    mmgr_line_decimal(line, corpus->distinct, 1u);
    mmgr_line_put(line, "\n  ");
    byte_corpus_name_put(line, "rule", 14u);
    byte_corpus_name_put(line, "needle", 13u);
    byte_corpus_name_put(line, "passed", 13u);
    byte_corpus_name_put(line, "sizing error", 13u);
    mmgr_line_put(line, "lost a true hit\n");
    for (int independent = 0; independent < 2; independent += 1)
    {
        corpus_anchors_needles(corpus, independent, needles);
        for (unsigned int rule = 0u; rule < (unsigned int)CORPUS_ANCHORS_RULES; rule += 1u)
        {
            // Explicit cast of a number below the count of the rules
            rules_row_put(line, corpus, &places, needles, (CorpusAnchorsRule)rule,
                          independent ? "independent" : "from corpus");
        }
    }
    mmgr_line_ch(line, '\n');
    platform_cell_released(places.places, RULES_PLACE);
    return 1;
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    if (argc < 2)
    {
        mmgr_line_put(line, "usage: selection_rules corpus.sym [more.sym ...]\n");
        return 1;
    }
    for (int at = 1; at < argc; at += 1)
    {
        ByteCorpus corpus;
        const ByteCorpusAnswer answer = byte_corpus_read(argv[at], 0u, RULES_PLACE, &corpus);
        const int ok = (answer != BYTE_CORPUS_NO_ROOM) &&
                       ((corpus.count < CORPUS_ANCHORS_FLOOR) || rules_corpus_put(line, argv[at], &corpus));
        byte_corpus_released(&corpus);
        if (!ok)
        {
            mmgr_line_put(line, "  the pool cannot hold the corpus\n");
            return 1;
        }
    }
    mmgr_line_put(line, "  passed and sizing error are cost and are expected to move with the rule.\n"
                        "  the last column is correctness and has one acceptable value.\n");
    return 0;
}

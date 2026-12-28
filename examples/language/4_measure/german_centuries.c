// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-4-017
//
// How do texts move over three centuries, with dates that no one here chose? For Section 4.13 of
// theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh german_centuries [corpora]
//
// Fourteen cookery books could not answer that question. Their dates were the first number of four digits in each, and
// a book of 1919 came out at 1600. By the lives of their authors they covered 1588 to 1858, with most of them inside
// one century. The two periods met at 1810, as that put five books on one side.
//
// This archive has none of those faults. It is one language at one standard, and each text carries its year in its
// name. The archive divides the centuries. Its texts are the printed record of German from 1600 to 1899.
//
// There are two questions, and the second is the real one. The first is whether one century is apart from another, a
// yes or a no. The second is whether the distance between two texts grows with the years between them. That is a shape,
// and a shape is hard to meet by accident. It must hold across two hundred years, inside a century and across two.
//
// The other results predict that the years come out strong. The measurement follows the surface of a script, and German
// moved its letters, its capitals and its type over this span.
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

#include "../german_texts.h"
#include "../language_report.h"

#include "base/arith/arith.h"

#define CENTURIES_PLACE platform_place_g_program_owner
#define CENTURIES_TEXTS 70u
#define CENTURIES_MOST (GERMAN_CENTURIES * CENTURIES_TEXTS)
#define CENTURIES_LEAST 30u
#define CENTURIES_BANDS 6u
#define CENTURIES_PAIRS_LEAST 20u

// the years between two texts, from the first bound to below the second
static const unsigned int s_bands[CENTURIES_BANDS][2] = {{0u, 25u},    {25u, 50u},   {50u, 100u},
                                                         {100u, 150u}, {150u, 200u}, {200u, 400u}};

// a pair of texts by one of its two numbers, and its place among the pairs
typedef struct
{
    double value;
    unsigned int pair;
} CenturiesRank;

// the squares of the texts, and the bytes of the largest member with its packed copy
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 27u;
}

static int centuries_rank_order(const void *left, const void *right)
{
    const double one = ((const CenturiesRank *)left)->value;
    const double other = ((const CenturiesRank *)right)->value;
    return (one == other) ? 0 : ((one < other) ? -1 : 1);
}

// the rank of each value among the others into `ranks`, with two equal values in the order of the pairs
static void centuries_ranked(const double *values, unsigned int count, CenturiesRank *room, unsigned int *ranks)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        room[at] = (CenturiesRank){.value = values[at], .pair = at};
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = room, .bytes = EMBED_SIZEOF(CenturiesRank),
                     .scratch = &room[count], .count = (embed_word)count, .order = centuries_rank_order);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        ranks[room[at].pair] = at;
    }
}

// The correlation of two orders of 0 to count - 1. Both have one mean and one variance, and so only the sum of their
// products is new
static double centuries_correlation(const unsigned int *left, const unsigned int *right, unsigned int count)
{
    const double mean = ((double)count - 1.0) / 2.0;
    double products = 0.0;
    double squares = 0.0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        products += ((double)left[at] - mean) * ((double)right[at] - mean);
        squares += ((double)left[at] - mean) * ((double)left[at] - mean);
    }
    return products / squares;
}

// The years between two texts against their distance. 1, or 0 where the pool cannot meet a cell
static int centuries_years_put(VerbaLinea *line, const GermanText *texts, unsigned int count)
{
    const unsigned int pairs = (count * (count - 1u)) / 2u;
    // the cells go back at the end of this call: the temporary tier
    double *const values = (double *)platform_cell_cleared(2ULL * pairs, EMBED_SIZEOF(double), CENTURIES_PLACE,
                                                           PLATFORM_TIER_TEMPORARY);
    CenturiesRank *const room = (CenturiesRank *)platform_cell_cleared(2ULL * pairs, EMBED_SIZEOF(CenturiesRank),
                                                                       CENTURIES_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned int *const ranks = (unsigned int *)platform_cell_cleared(2ULL * pairs, EMBED_SIZEOF(unsigned int),
                                                                      CENTURIES_PLACE, PLATFORM_TIER_TEMPORARY);
    const int ok = (values != EMBED_NULL) && (room != EMBED_NULL) && (ranks != EMBED_NULL);
    unsigned int pair = 0u;
    for (unsigned int one = 0u; ok && (one < count); one += 1u)
    {
        for (unsigned int other = one + 1u; other < count; other += 1u)
        {
            values[pair] = arith_abs((double)texts[one].year - (double)texts[other].year);
            values[pairs + pair] = symbol_web_distance(texts[one].web, texts[other].web, GERMAN_WIDTH);
            pair += 1u;
        }
    }
    if (ok)
    {
        centuries_ranked(values, pairs, room, ranks);
        centuries_ranked(&values[pairs], pairs, room, &ranks[pairs]);
        mmgr_line_put(line, "\n  years between two texts against how far apart they read: rho ");
        mmgr_line_fixed(line, centuries_correlation(ranks, &ranks[pairs], pairs), 3u, 0u, EMBED_FALSE);
        mmgr_line_put(line, " over ");
        mmgr_line_decimal(line, pairs, 1u);
        mmgr_line_put(line, " pairs\n  ");
        language_report_name(line, "years between", 18u);
        language_report_name(line, "pairs", 11u);
        mmgr_line_put(line, "how far apart\n");
    }
    for (unsigned int band = 0u; ok && (band < CENTURIES_BANDS); band += 1u)
    {
        double sum = 0.0;
        unsigned int inside = 0u;
        for (unsigned int at = 0u; at < pairs; at += 1u)
        {
            const int here = (values[at] >= (double)s_bands[band][0]) && (values[at] < (double)s_bands[band][1]);
            sum += here ? values[pairs + at] : 0.0;
            inside += here ? 1u : 0u;
        }
        if (inside < CENTURIES_PAIRS_LEAST)
        {
            continue;
        }
        char label[32];
        VerbaLinea words = mmgr_line_over(label, EMBED_SIZEOF(label));
        mmgr_line_decimal(&words, s_bands[band][0], 1u);
        mmgr_line_put(&words, " to ");
        mmgr_line_decimal(&words, s_bands[band][1], 1u);
        (void)mmgr_line_finish(&words);
        mmgr_line_put(line, "  ");
        language_report_name(line, label, 18u);
        language_report_count(line, inside, 11u);
        mmgr_line_fixed(line, sum / (double)inside, 4u, 0u, EMBED_FALSE);
        mmgr_line_ch(line, '\n');
    }
    platform_cell_released(ranks, CENTURIES_PLACE);
    platform_cell_released(room, CENTURIES_PLACE);
    platform_cell_released(values, CENTURIES_PLACE);
    return ok;
}

// Each text against the centuries of the others. 1, or 0 where the pool cannot meet a cell
static int centuries_own_put(VerbaLinea *line, const GermanText *texts, unsigned int count, unsigned int centuries)
{
    SymbolWebRow rows[CENTURIES_MOST];
    unsigned int found[CENTURIES_MOST];
    unsigned int correct = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        rows[at] = (SymbolWebRow){.values = texts[at].web, .label = texts[at].century};
    }
    if (!symbol_web_leave_one_out(&(SymbolWebLeaveCfg){.rows = rows,
                                                       .row_count = count,
                                                       .label_count = GERMAN_CENTURIES,
                                                       .width = GERMAN_WIDTH,
                                                       .found = found,
                                                       .place = CENTURIES_PLACE}))
    {
        return 0;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        correct += (found[at] == texts[at].century) ? 1u : 0u;
    }
    mmgr_line_put(line, "  a text lands in its own century ");
    mmgr_line_decimal(line, correct, 1u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, count, 1u);
    mmgr_line_put(line, ", guessing gets ");
    mmgr_line_fixed(line, 100.0 / (double)centuries, 1u, 0u, EMBED_FALSE);
    mmgr_line_put(line, " percent\n");
    return 1;
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    // The squares last to the end of the program, past the cells of each archive: the persistent tier
    double *const webs = (double *)platform_cell_cleared((unsigned long long)CENTURIES_MOST * GERMAN_WIDTH,
                                                         EMBED_SIZEOF(double), CENTURIES_PLACE,
                                                         PLATFORM_TIER_PERSISTENT);
    GermanText texts[CENTURIES_MOST];
    unsigned int count = 0u;
    unsigned int centuries = 0u;
    int ok = webs != EMBED_NULL;
    for (unsigned int century = 0u; ok && (century < GERMAN_CENTURIES); century += 1u)
    {
        const int read = german_texts_read(&(GermanTextsCfg){.folder = folder,
                                                             .century = century,
                                                             .drawn = 1,
                                                             .most = CENTURIES_TEXTS,
                                                             .place = CENTURIES_PLACE,
                                                             .texts = &texts[count],
                                                             .webs = &webs[(unsigned long long)count * GERMAN_WIDTH]});
        ok = read >= 0;
        if (!ok)
        {
            continue;
        }
        // Explicit cast of a count that is not negative here
        const unsigned int here = (unsigned int)read;
        unsigned int first = (here != 0u) ? texts[count].year : 0u;
        unsigned int last = first;
        for (unsigned int at = 0u; at < here; at += 1u)
        {
            const unsigned int year = texts[count + at].year;
            first = (year < first) ? year : first;
            last = (year > last) ? year : last;
        }
        mmgr_line_put(line, "  ");
        mmgr_line_put(line, german_century(century));
        mmgr_line_put(line, ": ");
        mmgr_line_decimal(line, here, 1u);
        mmgr_line_put(line, " texts long enough, years ");
        if (here != 0u)
        {
            mmgr_line_decimal(line, first, 1u);
            mmgr_line_put(line, " to ");
            mmgr_line_decimal(line, last, 1u);
        }
        mmgr_line_put(line, (here != 0u) ? "\n" : "none\n");
        centuries += (here != 0u) ? 1u : 0u;
        count += here;
    }
    if (!ok)
    {
        mmgr_line_put(line, "  an archive did not read, or the pool cannot hold the measurement\n");
        return 1;
    }
    if (count < CENTURIES_LEAST)
    {
        mmgr_line_put(line, "\n  only ");
        mmgr_line_decimal(line, count, 1u);
        mmgr_line_put(line, " texts, too few\n");
        return 0;
    }
    mmgr_line_put(line, "\n  ");
    mmgr_line_decimal(line, count, 1u);
    mmgr_line_put(line, " texts in all, each read from ");
    mmgr_line_decimal(line, GERMAN_LENGTH, 1u);
    mmgr_line_put(line, " characters\n");
    if (!centuries_own_put(line, texts, count, centuries) || !centuries_years_put(line, texts, count))
    {
        mmgr_line_put(line, "  the pool cannot hold the measurement\n");
        return 1;
    }
    return 0;
}

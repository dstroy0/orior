// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: ANY-4-008
//
// Is a summary a dense representation, or only a description?
//
//   Usage:  examples/any_corpus/build_any_corpus.sh what_a_summary_returns corpus.sym [more.sym ...]
//
// Every quantity of this work takes a set to a few numbers. It is a representation if the set comes back from them.
// That question has an answer, and needs no opinion.
//
// The frequencies of a set have an amount and an angle each. One number gives nothing back. Every amount with no angle
// gives nothing back. Every angle with flat amounts gives much of the set. Both of them are the whole set and cost
// everything, and nothing here is between the two.
//
// That is the first proposition of this work as a measurement. A cheap invariant is a necessary condition. It can
// refuse fast, and it can never rebuild. A summary that did both would refute the propositions under all of this.
//
// Text fails in another way, and that decides which number counts. A picture that comes back at a correlation of 0.97
// is the picture, as no one sees a level or two. A character one code point off is another character. Only the share
// of symbols that come back exactly says anything of a text, and it is far below the correlation.
//
// The numbers of the symbols change too, as a share that moves with them is no property of the corpus. The Iliad gives
// back the least, 0.056, as its Greek needs 141 code points over a wide range.
#include "base/arith/arith.h"
#include "compute/instrument/fourier/fourier.h"
#include "platform/platform.h"

#include "../byte_corpus.h"

#define SUMMARY_PLACE platform_place_g_program_owner
#define SUMMARY_CAP 262144u
#define SUMMARY_LEAST 65536u
#define SUMMARY_BITS 6u
// the bits of an angle in the comparison of the two numberings
#define SUMMARY_COMPARED 3u
#define SUMMARY_PI 3.14159265358979323846
#define SUMMARY_LEVEL_MOST 255.0

static const unsigned int s_bits[SUMMARY_BITS] = {1u, 2u, 3u, 4u, 6u, 8u};

// one corpus, its symbols in their tightest numbers, its transform and what comes back
typedef struct
{
    ByteCorpus corpus;
    FourierPlan plan;
    unsigned int *seated;
    FourierValue *line;
    double *rebuilt;
} SummaryCells;

// how much of a corpus came back: the correlation, and the share of the symbols that are exact
typedef struct
{
    double agreement;
    double exact;
} SummaryReturn;

// a corpus with its copies, and the tables of a transform of any length
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 27u;
}

// the angle of a value, from -pi to pi
static double summary_angle(FourierValue value)
{
    if (value.real == 0.0)
    {
        return (value.imaginary == 0.0) ? 0.0 : arith_copysign(SUMMARY_PI / 2.0, value.imaginary);
    }
    const double angle = arith_atan(value.imaginary / value.real);
    return (value.real > 0.0) ? angle : (angle + arith_copysign(SUMMARY_PI, value.imaginary));
}

// the mean of the symbols as numbers, and their deviation into `deviation`
static double summary_mean(const unsigned int *symbols, unsigned int count, double *deviation)
{
    unsigned long long sum = 0ULL;
    unsigned long long squares = 0ULL;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        sum += symbols[at];
        squares += (unsigned long long)symbols[at] * symbols[at];
    }
    const double mean = (double)sum / (double)count;
    *deviation = arith_root(arith_max(((double)squares / (double)count) - (mean * mean), 0.0));
    return mean;
}

// The symbols with each angle at one of 2 to the `bits` steps of the circle and each amount as it is
static SummaryReturn summary_rebuilt(const SummaryCells *cells, const unsigned int *symbols, unsigned int bits)
{
    const unsigned int count = cells->corpus.count;
    const double steps = (double)(1u << bits);
    double deviation = 0.0;
    const double middle = summary_mean(symbols, count, &deviation);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        cells->line[at] = (FourierValue){.real = (double)symbols[at] - middle};
    }
    fourier_line(&cells->plan, cells->line, 0);
    for (unsigned int at = 0u; at <= (count / 2u); at += 1u)
    {
        const FourierValue value = cells->line[at];
        const double amount = arith_hypot(value.real, value.imaginary);
        const double turned = arith_round_even((summary_angle(value) / (2.0 * SUMMARY_PI)) * steps);
        const double angle = turned * ((2.0 * SUMMARY_PI) / steps);
        // The first value and the middle one of an even length are real, as each one is its own conjugate
        const int alone = (at == 0u) || ((2u * at) == count);
        const FourierValue held = {.real = amount * arith_cos(angle),
                                   .imaginary = alone ? 0.0 : (amount * arith_sin(angle))};
        cells->line[at] = held;
        if (!alone)
        {
            cells->line[count - at] = (FourierValue){.real = held.real, .imaginary = -held.imaginary};
        }
    }
    fourier_line(&cells->plan, cells->line, 1);
    double sum = 0.0;
    unsigned int exact = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        cells->rebuilt[at] = cells->line[at].real + middle;
        sum += cells->rebuilt[at];
        exact += (arith_clamp(arith_round_even(cells->rebuilt[at]), 0.0, SUMMARY_LEVEL_MOST) == (double)symbols[at])
                     ? 1u
                     : 0u;
    }
    const double mean = sum / (double)count;
    double products = 0.0;
    double squares = 0.0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        products += ((double)symbols[at] - middle) * (cells->rebuilt[at] - mean);
        squares += (cells->rebuilt[at] - mean) * (cells->rebuilt[at] - mean);
    }
    const double spread = deviation * arith_root(squares / (double)count);
    return (SummaryReturn){.agreement = (spread > 0.0) ? ((products / (double)count) / spread) : 0.0,
                           .exact = (double)exact / (double)count};
}

// The corpus in the numbers that spread the least. The most common symbol takes the middle number, and each next one
// the nearest number that is free, above first. Two symbols of one count keep the order of their numbers
static void summary_seated(const SummaryCells *cells)
{
    unsigned int seats[BYTE_CORPUS_WIDTH] = {0u};
    unsigned int places[BYTE_CORPUS_WIDTH + 1u];
    int taken[BYTE_CORPUS_WIDTH] = {0};
    const unsigned int size = cells->corpus.distinct;
    const unsigned int middle = size / 2u;
    unsigned int placed = 1u;
    places[0] = middle;
    for (unsigned int step = 1u; placed < size; step += 1u)
    {
        places[placed] = middle + step;
        placed += ((middle + step) < size) ? 1u : 0u;
        places[placed] = middle - step;
        placed += (step <= middle) ? 1u : 0u;
    }
    for (unsigned int put = 0u; put < size; put += 1u)
    {
        unsigned int best = BYTE_CORPUS_WIDTH;
        for (unsigned int symbol = 0u; symbol < BYTE_CORPUS_WIDTH; symbol += 1u)
        {
            const unsigned int here = cells->corpus.counts[symbol];
            best =
                ((here != 0u) && !taken[symbol] && ((best == BYTE_CORPUS_WIDTH) || (here > cells->corpus.counts[best])))
                    ? symbol
                    : best;
        }
        taken[best] = 1;
        seats[best] = places[put];
    }
    for (unsigned int at = 0u; at < cells->corpus.count; at += 1u)
    {
        cells->seated[at] = seats[cells->corpus.symbols[at]];
    }
}

// The cells of a corpus. 1, 0 where the file is absent or too short, or -1 where the pool cannot meet a cell
static int summary_begun(const char *path, SummaryCells *cells)
{
    *cells = (SummaryCells){0};
    const ByteCorpusAnswer answer = byte_corpus_read(path, SUMMARY_CAP, SUMMARY_PLACE, &cells->corpus);
    if ((answer != BYTE_CORPUS_READ) || (cells->corpus.count < SUMMARY_LEAST))
    {
        return (answer == BYTE_CORPUS_NO_ROOM) ? -1 : 0;
    }
    // Each cell lasts as long as the row of the corpus, past this call: the persistent tier
    const unsigned long long count = cells->corpus.count;
    cells->seated = (unsigned int *)platform_cell_cleared(count, EMBED_SIZEOF(unsigned int), SUMMARY_PLACE,
                                                          PLATFORM_TIER_PERSISTENT);
    cells->line = (FourierValue *)platform_cell_cleared(count, EMBED_SIZEOF(FourierValue), SUMMARY_PLACE,
                                                        PLATFORM_TIER_PERSISTENT);
    cells->rebuilt =
        (double *)platform_cell_cleared(count, EMBED_SIZEOF(double), SUMMARY_PLACE, PLATFORM_TIER_PERSISTENT);
    const int ok = fourier_planned(cells->corpus.count, SUMMARY_PLACE, &cells->plan) && (cells->seated != EMBED_NULL) &&
                   (cells->line != EMBED_NULL) && (cells->rebuilt != EMBED_NULL);
    return ok ? 1 : -1;
}

static void summary_released(SummaryCells *cells)
{
    fourier_released(&cells->plan);
    platform_cell_released(cells->rebuilt, SUMMARY_PLACE);
    platform_cell_released(cells->line, SUMMARY_PLACE);
    platform_cell_released(cells->seated, SUMMARY_PLACE);
    byte_corpus_released(&cells->corpus);
}

// the row of a corpus at every count of bits
static void summary_bits_put(VerbaLinea *line, const char *name, const SummaryCells *cells)
{
    double deviation = 0.0;
    (void)summary_mean(cells->corpus.symbols, cells->corpus.count, &deviation);
    mmgr_line_put(line, "  ");
    byte_corpus_name_put(line, name, 24u);
    byte_corpus_number_put(line, deviation, 2u, 9u);
    for (unsigned int at = 0u; at < SUMMARY_BITS; at += 1u)
    {
        const SummaryReturn back = summary_rebuilt(cells, cells->corpus.symbols, s_bits[at]);
        char cell[48];
        VerbaLinea words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
        mmgr_line_fixed(&words, back.agreement, 3u, 0u, EMBED_FALSE);
        mmgr_line_put(&words, ", ");
        mmgr_line_fixed(&words, back.exact, 3u, 0u, EMBED_FALSE);
        (void)mmgr_line_finish(&words);
        mmgr_line_put(line, (at == 0u) ? "" : "  ");
        mmgr_line_put_right(line, cell, 13u);
    }
    mmgr_line_ch(line, '\n');
}

// the row of a corpus in its own numbers and in its tightest ones
static void summary_seats_put(VerbaLinea *line, const char *name, const SummaryCells *cells)
{
    double as_is = 0.0;
    double tightest = 0.0;
    summary_seated(cells);
    (void)summary_mean(cells->corpus.symbols, cells->corpus.count, &as_is);
    (void)summary_mean(cells->seated, cells->corpus.count, &tightest);
    mmgr_line_put(line, "  ");
    byte_corpus_name_put(line, name, 24u);
    byte_corpus_number_put(line, as_is, 2u, 11u);
    byte_corpus_number_put(line, tightest, 2u, 11u);
    byte_corpus_number_put(line, summary_rebuilt(cells, cells->corpus.symbols, SUMMARY_COMPARED).exact, 3u, 11u);
    mmgr_line_fixed(line, summary_rebuilt(cells, cells->seated, SUMMARY_COMPARED).exact, 3u, 0u, EMBED_FALSE);
    mmgr_line_ch(line, '\n');
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    unsigned int gathered = 0u;
    if (argc < 2)
    {
        mmgr_line_put(line, "usage: what_a_summary_returns corpus.sym [more.sym ...]\n");
        return 1;
    }
    mmgr_line_put(line, "  each cell is the correlation, then the share of symbols returned exactly\n"
                        "  angles quantized to a few steps around the circle, every amount retained\n\n  ");
    byte_corpus_name_put(line, "corpus", 24u);
    byte_corpus_name_put(line, "spread", 9u);
    for (unsigned int at = 0u; at < SUMMARY_BITS; at += 1u)
    {
        char cell[16];
        VerbaLinea words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
        mmgr_line_decimal(&words, s_bits[at], 1u);
        mmgr_line_put(&words, " bit");
        (void)mmgr_line_finish(&words);
        mmgr_line_put(line, (at == 0u) ? "" : "  ");
        mmgr_line_put_right(line, cell, 13u);
    }
    mmgr_line_ch(line, '\n');
    // the first walk of the corpora gives the bits, and the second one the numberings
    for (unsigned int walk = 0u; walk < 2u; walk += 1u)
    {
        if ((walk != 0u) && (gathered == 0u))
        {
            return 0;
        }
        if (walk != 0u)
        {
            mmgr_line_put(line, "\n  the same under the numbering the corpus converges to, the value a\n"
                                "  reading has to be taken at before it belongs to the corpus and not the file\n  ");
            byte_corpus_name_put(line, "corpus", 24u);
            byte_corpus_name_put(line, "spread as is", 11u);
            byte_corpus_name_put(line, "tightest", 11u);
            byte_corpus_name_put(line, "returned as is", 11u);
            mmgr_line_put(line, "returned tightest\n");
        }
        for (int at = 1; at < argc; at += 1)
        {
            SummaryCells cells;
            char name[BYTE_CORPUS_NAME];
            const int begun = summary_begun(argv[at], &cells);
            byte_corpus_name(argv[at], 1, name);
            if (begun > 0)
            {
                gathered += 1u;
                if (walk == 0u)
                {
                    summary_bits_put(line, name, &cells);
                }
                else
                {
                    summary_seats_put(line, name, &cells);
                }
            }
            summary_released(&cells);
            if (begun < 0)
            {
                mmgr_line_put(line, "  the pool cannot hold the corpus\n");
                return 1;
            }
        }
    }
    mmgr_line_put(line, "\n  the correlation is worthless for text and the exact share is not. A sample\n"
                        "  landing two levels off cannot be seen; a character landing one code point off\n"
                        "  is a different character\n");
    return 0;
}

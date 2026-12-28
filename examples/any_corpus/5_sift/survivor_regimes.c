// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: ANY-5-002
//
// Which rule of anchors is the better one, when a survivor has one fate?
//
//   Usage:  examples/any_corpus/build_any_corpus.sh survivor_regimes corpus.sym [more.sym ...]
//
// The workbook does not choose between rarity and separation, and it names what the choice waits on. A survivor either
// meets one check and drops, or it goes into a store for the next stage. A descent that starts from the survivors of a
// parent, by the resume field of OriorSteerDescent, is the second case. The child reads only what the parent stored.
//
// A survivor that drops costs one check. The cost is then the count of survivors. A wrong estimate of that count costs
// nothing, as no store has its size from it.
//
// A store has its size from the prediction of the product rule. It loses a survivor past its end. Where that one is a
// true place, the next stage misses what the construction promises, and the result is wrong.
//
// No one chooses a factor of room. A store holds whole entries, ceil(h x predicted) of them. It holds n survivors just
// where h is above (n - 1) / predicted. What each rule needs is that bound over every needle. The table then takes the
// store through powers of two up to the largest need.
//
// There are three controls. A store of no entries must lose every planted place, and that shows that the count of the
// lost can move. The regime of one check must lose none.
//
// The program also finds each list of survivors two times. One
// route intersects the places of the anchors. The other walks the places of one symbol in the corpus and compares the
// rest there. They share no code, and one difference fails the run.
//
// The null is the same corpus with its bytes in a drawn order. It has every count and no arrangement. The needles are
// those of selection_rules.c, and the two programs compare row by row.
#include "base/arith/arith.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

#include "../corpus_anchors.h"

#define REGIMES_PLACE platform_place_g_program_owner
#define REGIMES_SOURCES 2u
// a planted place that no survivor is at
#define REGIMES_NO_RANK 0xFFFFFFFFu
#define REGIMES_COLUMN 22u

static const char *const s_sources[REGIMES_SOURCES] = {"from corpus", "independent"};

// One needle under one rule: how many survived, the rank of its own place among them, and the predicted count
typedef struct
{
    unsigned int survivors;
    unsigned int rank;
    int planted;
    double predicted;
} RegimeRow;

typedef struct
{
    RegimeRow rows[CORPUS_ANCHORS_RULES][REGIMES_SOURCES][CORPUS_ANCHORS_TRIALS];
} RegimeTable;

typedef struct
{
    unsigned int disagreements;
    unsigned int discard_dropped;
    int zero_store_failed;
} RegimeControls;

// The cells of one corpus: its bytes for the second route, the places of its symbols, and room for one list
typedef struct
{
    const ByteCorpus *corpus;
    CorpusPlaces places;
    unsigned char *bytes;
    unsigned int *starts;
} RegimeCells;

// a corpus and its drawn order at 4 bytes a symbol, with the places, a list and the bytes
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

// Route one: the places of the three anchors, each less its offset, walked together. The starts at which the needle
// fits go into `starts` in order, and their count is the answer
static unsigned int regimes_intersected(const RegimeCells *cells, const CorpusNeedle *needle,
                                        const unsigned int offsets[CORPUS_ANCHORS])
{
    const unsigned int *walk[CORPUS_ANCHORS];
    const unsigned int *end[CORPUS_ANCHORS];
    for (unsigned int anchor = 0u; anchor < CORPUS_ANCHORS; anchor += 1u)
    {
        const unsigned int symbol = needle->symbols[offsets[anchor]];
        walk[anchor] = &cells->places.places[cells->places.firsts[symbol]];
        end[anchor] = &cells->places.places[cells->places.firsts[symbol + 1u]];
    }
    const long long last = (long long)cells->corpus->count - (long long)CORPUS_ANCHORS_NEEDLE;
    unsigned int count = 0u;
    while ((walk[0] < end[0]) && (walk[1] < end[1]) && (walk[2] < end[2]))
    {
        long long starts[CORPUS_ANCHORS];
        long long most = -(long long)CORPUS_ANCHORS_NEEDLE;
        for (unsigned int anchor = 0u; anchor < CORPUS_ANCHORS; anchor += 1u)
        {
            starts[anchor] = (long long)*walk[anchor] - (long long)offsets[anchor];
            most = (starts[anchor] > most) ? starts[anchor] : most;
        }
        const int same = (starts[0] == most) && (starts[1] == most) && (starts[2] == most);
        if (same && (most >= 0LL) && (most <= last))
        {
            // Explicit cast of a start inside the corpus
            cells->starts[count] = (unsigned int)most;
            count += 1u;
        }
        for (unsigned int anchor = 0u; anchor < CORPUS_ANCHORS; anchor += 1u)
        {
            walk[anchor] += (same || (starts[anchor] < most)) ? 1 : 0;
        }
    }
    return count;
}

// Route two: each place of the least common anchor in the bytes, with the other anchors compared there. 1 where it
// gives the `count` starts of route one in their order
static int regimes_scanned_same(const RegimeCells *cells, const CorpusNeedle *needle,
                                const unsigned int offsets[CORPUS_ANCHORS], unsigned int count)
{
    unsigned int pivot = offsets[0];
    for (unsigned int anchor = 1u; anchor < CORPUS_ANCHORS; anchor += 1u)
    {
        const int rarer =
            cells->corpus->counts[needle->symbols[offsets[anchor]]] < cells->corpus->counts[needle->symbols[pivot]];
        pivot = rarer ? offsets[anchor] : pivot;
    }
    // Explicit cast of a symbol of a byte
    const unsigned char symbol = (unsigned char)needle->symbols[pivot];
    const unsigned char *const end = &cells->bytes[cells->corpus->count];
    const unsigned char *walk = cells->bytes;
    unsigned int found = 0u;
    int same = 1;
    while (same && (walk < end))
    {
        const unsigned char *const here = (const unsigned char *)EMBED_CALL(
            memor.chr, MemoriaCfg, .src = walk, .bytes = (embed_word)(end - walk), .val = symbol);
        if (here == EMBED_NULL)
        {
            break;
        }
        walk = here + 1;
        const long long start = (long long)(here - cells->bytes) - (long long)pivot;
        int held = (start >= 0LL) && (start <= ((long long)cells->corpus->count - (long long)CORPUS_ANCHORS_NEEDLE));
        for (unsigned int anchor = 0u; held && (anchor < CORPUS_ANCHORS); anchor += 1u)
        {
            held = cells->bytes[start + (long long)offsets[anchor]] == needle->symbols[offsets[anchor]];
        }
        if (held)
        {
            same = (found < count) && ((long long)cells->starts[found] == start);
            found += 1u;
        }
    }
    return same && (found == count);
}

static void regimes_measured(const RegimeCells *cells, RegimeTable *table, RegimeControls *controls)
{
    CorpusNeedle needles[CORPUS_ANCHORS_TRIALS];
    for (unsigned int source = 0u; source < REGIMES_SOURCES; source += 1u)
    {
        corpus_anchors_needles(cells->corpus, source != 0u, needles);
        for (unsigned int rule = 0u; rule < (unsigned int)CORPUS_ANCHORS_RULES; rule += 1u)
        {
            for (unsigned int trial = 0u; trial < CORPUS_ANCHORS_TRIALS; trial += 1u)
            {
                const CorpusNeedle *const needle = &needles[trial];
                RegimeRow *const row = &table->rows[rule][source][trial];
                unsigned int offsets[CORPUS_ANCHORS];
                // Explicit cast of a number below the count of the rules
                corpus_anchors_offsets(cells->corpus, needle, (CorpusAnchorsRule)rule, offsets);
                const unsigned int count = regimes_intersected(cells, needle, offsets);
                controls->disagreements += regimes_scanned_same(cells, needle, offsets, count) ? 0u : 1u;
                *row = (RegimeRow){.survivors = count,
                                   .rank = REGIMES_NO_RANK,
                                   .planted = needle->start != CORPUS_ANCHORS_UNPLANTED,
                                   .predicted = corpus_anchors_predicted(cells->corpus, needle, offsets)};
                for (unsigned int at = 0u; row->planted && (at < count); at += 1u)
                {
                    row->rank = (cells->starts[at] == needle->start) ? at : row->rank;
                }
            }
        }
    }
}

// the entries of a store of `multiple` times the prediction
static double regimes_capacity(double multiple, const RegimeRow *row)
{
    return arith_ceil(multiple * row->predicted);
}

// how many planted places come past the end of the store
static unsigned int regimes_dropped(const RegimeRow rows[CORPUS_ANCHORS_TRIALS], double multiple)
{
    unsigned int dropped = 0u;
    for (unsigned int trial = 0u; trial < CORPUS_ANCHORS_TRIALS; trial += 1u)
    {
        dropped += ((rows[trial].rank != REGIMES_NO_RANK) &&
                    ((double)rows[trial].rank >= regimes_capacity(multiple, &rows[trial])))
                       ? 1u
                       : 0u;
    }
    return dropped;
}

// the regime of one check: the mean of the false survivors, the error of their prediction, and the true places lost
static void regimes_discarded_put(VerbaLinea *line, const RegimeTable *table, RegimeControls *controls)
{
    mmgr_line_put(line, "  discarded: a survivor is verified once and dropped\n    ");
    byte_corpus_name_put(line, "rule", 12u);
    byte_corpus_name_put(line, "needle", 12u);
    byte_corpus_name_put(line, "survivors", 10u);
    byte_corpus_name_put(line, "sizing error", 13u);
    mmgr_line_put(line, "real occurrences dropped\n");
    for (unsigned int rule = 0u; rule < (unsigned int)CORPUS_ANCHORS_RULES; rule += 1u)
    {
        for (unsigned int source = 0u; source < REGIMES_SOURCES; source += 1u)
        {
            double errors[CORPUS_ANCHORS_TRIALS];
            double spare[CORPUS_ANCHORS_TRIALS];
            unsigned int error_count = 0u;
            unsigned int dropped = 0u;
            double sum = 0.0;
            for (unsigned int trial = 0u; trial < CORPUS_ANCHORS_TRIALS; trial += 1u)
            {
                const RegimeRow *const row = &table->rows[rule][source][trial];
                const double excess = (double)row->survivors - ((row->rank != REGIMES_NO_RANK) ? 1.0 : 0.0);
                sum += excess;
                errors[error_count] = excess / row->predicted;
                error_count += (row->predicted > 0.0) ? 1u : 0u;
                dropped += (row->planted && (row->rank == REGIMES_NO_RANK)) ? 1u : 0u;
            }
            controls->discard_dropped += dropped;
            mmgr_line_put(line, "    ");
            byte_corpus_name_put(line, corpus_anchors_rule_name((CorpusAnchorsRule)rule), 12u);
            byte_corpus_name_put(line, s_sources[source], 12u);
            byte_corpus_number_put(line, sum / (double)CORPUS_ANCHORS_TRIALS, 1u, 10u);
            byte_corpus_number_put(line, corpus_anchors_median(errors, spare, error_count), 2u, 13u);
            mmgr_line_decimal(line, dropped, 1u);
            mmgr_line_ch(line, '\n');
        }
    }
}

// The regime of a store: what each rule needs to lose nothing, into `needed`, and the table of the powers of two
static void regimes_buffered_put(VerbaLinea *line, const RegimeTable *table, RegimeControls *controls,
                                 double needed[CORPUS_ANCHORS_RULES])
{
    double most = 0.0;
    mmgr_line_put(line, "  buffered: survivors are stored in ceil(h * predicted) entries before the next stage\n    ");
    byte_corpus_name_put(line, "rule", 12u);
    mmgr_line_put(line, "store multiple h needed to drop nothing\n");
    for (unsigned int rule = 0u; rule < (unsigned int)CORPUS_ANCHORS_RULES; rule += 1u)
    {
        needed[rule] = 0.0;
        for (unsigned int at = 0u; at < (REGIMES_SOURCES * CORPUS_ANCHORS_TRIALS); at += 1u)
        {
            const RegimeRow *const row = &table->rows[rule][at / CORPUS_ANCHORS_TRIALS][at % CORPUS_ANCHORS_TRIALS];
            needed[rule] = (row->survivors > 1u)
                               ? arith_max(needed[rule], ((double)row->survivors - 1.0) / row->predicted)
                               : needed[rule];
        }
        most = arith_max(most, needed[rule]);
        mmgr_line_put(line, "    ");
        byte_corpus_name_put(line, corpus_anchors_rule_name((CorpusAnchorsRule)rule), 12u);
        mmgr_line_fixed(line, needed[rule], 2u, 0u, EMBED_FALSE);
        mmgr_line_ch(line, '\n');
    }
    mmgr_line_put(line, "    store h    ");
    for (unsigned int rule = 0u; rule < (unsigned int)CORPUS_ANCHORS_RULES; rule += 1u)
    {
        mmgr_line_put_columns(line, corpus_anchors_rule_name((CorpusAnchorsRule)rule), REGIMES_COLUMN);
    }
    mmgr_line_put(line, "\n               ");
    for (unsigned int rule = 0u; rule < (unsigned int)CORPUS_ANCHORS_RULES; rule += 1u)
    {
        mmgr_line_put_columns(line, "overflow / real dropped", REGIMES_COLUMN);
    }
    mmgr_line_ch(line, '\n');
    // Explicit cast of a small whole number, the least power of two that no rule passes
    const unsigned int top = (most > 1.0) ? (unsigned int)arith_ceil(arith_log2(most)) : 0u;
    for (unsigned int exponent = 0u; exponent < (top + 2u); exponent += 1u)
    {
        const double multiple = (double)(1ULL << exponent);
        mmgr_line_put(line, "    2^");
        byte_corpus_count_put(line, exponent, 8u);
        for (unsigned int rule = 0u; rule < (unsigned int)CORPUS_ANCHORS_RULES; rule += 1u)
        {
            unsigned int over = 0u;
            for (unsigned int at = 0u; at < (REGIMES_SOURCES * CORPUS_ANCHORS_TRIALS); at += 1u)
            {
                const RegimeRow *const row = &table->rows[rule][at / CORPUS_ANCHORS_TRIALS][at % CORPUS_ANCHORS_TRIALS];
                over += ((double)row->survivors > regimes_capacity(multiple, row)) ? 1u : 0u;
            }
            char cell[64];
            VerbaLinea words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
            mmgr_line_decimal(&words, over, 1u);
            mmgr_line_put(&words, " / ");
            mmgr_line_decimal(&words, regimes_dropped(table->rows[rule][0], multiple), 1u);
            (void)mmgr_line_finish(&words);
            mmgr_line_put_columns(line, cell, REGIMES_COLUMN);
        }
        mmgr_line_ch(line, '\n');
    }
    // The same count at a store of no entries, where every planted place must come past the end
    for (unsigned int rule = 0u; rule < (unsigned int)CORPUS_ANCHORS_RULES; rule += 1u)
    {
        unsigned int planted = 0u;
        for (unsigned int trial = 0u; trial < CORPUS_ANCHORS_TRIALS; trial += 1u)
        {
            planted += (table->rows[rule][0][trial].rank != REGIMES_NO_RANK) ? 1u : 0u;
        }
        controls->zero_store_failed =
            controls->zero_store_failed || (regimes_dropped(table->rows[rule][0], 0.0) != planted);
    }
}

// the rarest symbols against the even steps, in each regime
static void regimes_verdict_put(VerbaLinea *line, const RegimeTable *table, const double needed[CORPUS_ANCHORS_RULES])
{
    mmgr_line_put(line, "  verdict, rarest against spread\n");
    for (unsigned int source = 0u; source < REGIMES_SOURCES; source += 1u)
    {
        double means[2] = {0.0, 0.0};
        for (unsigned int trial = 0u; trial < CORPUS_ANCHORS_TRIALS; trial += 1u)
        {
            means[0] += (double)table->rows[CORPUS_ANCHORS_RAREST][source][trial].survivors;
            means[1] += (double)table->rows[CORPUS_ANCHORS_SPREAD][source][trial].survivors;
        }
        mmgr_line_put(line, "    discarded, ");
        mmgr_line_put(line, s_sources[source]);
        mmgr_line_put(line, ": ");
        mmgr_line_put(line, (means[0] < means[1]) ? "rarest, " : "spread, ");
        mmgr_line_fixed(line, arith_min(means[0], means[1]) / (double)CORPUS_ANCHORS_TRIALS, 2u, 0u, EMBED_FALSE);
        mmgr_line_put(line, " survivors to verify against ");
        mmgr_line_fixed(line, arith_max(means[0], means[1]) / (double)CORPUS_ANCHORS_TRIALS, 2u, 0u, EMBED_FALSE);
        mmgr_line_ch(line, '\n');
    }
    const double rarest = needed[CORPUS_ANCHORS_RAREST];
    const double spread = needed[CORPUS_ANCHORS_SPREAD];
    mmgr_line_put(line, "    buffered:  ");
    mmgr_line_put(line, (rarest < spread) ? "rarest, a store of " : "spread, a store of ");
    mmgr_line_fixed(line, arith_min(rarest, spread), 2u, 0u, EMBED_FALSE);
    mmgr_line_put(line, " times its prediction against ");
    mmgr_line_fixed(line, arith_max(rarest, spread), 2u, 0u, EMBED_FALSE);
    mmgr_line_put(line, "\n\n");
}

// The report on one corpus, or on its drawn order. 1, or 0 where the pool cannot meet a cell
static int regimes_put(VerbaLinea *line, const char *label, const ByteCorpus *corpus, RegimeControls *controls)
{
    RegimeCells cells = {.corpus = corpus};
    double needed[CORPUS_ANCHORS_RULES];
    // The three cells go back at the end of this call: the temporary tier
    RegimeTable *const table =
        (RegimeTable *)platform_cell_cleared(1ULL, EMBED_SIZEOF(RegimeTable), REGIMES_PLACE, PLATFORM_TIER_TEMPORARY);
    cells.bytes = (unsigned char *)platform_cell_taken(corpus->count, REGIMES_PLACE, PLATFORM_TIER_TEMPORARY);
    cells.starts = (unsigned int *)platform_cell_taken((unsigned long long)corpus->count * EMBED_SIZEOF(unsigned int),
                                                       REGIMES_PLACE, PLATFORM_TIER_TEMPORARY);
    const int ok = (table != EMBED_NULL) && (cells.bytes != EMBED_NULL) && (cells.starts != EMBED_NULL) &&
                   corpus_anchors_places(corpus, REGIMES_PLACE, &cells.places);
    if (ok)
    {
        for (unsigned int at = 0u; at < corpus->count; at += 1u)
        {
            // Explicit cast of a symbol of a byte
            cells.bytes[at] = (unsigned char)corpus->symbols[at];
        }
        regimes_measured(&cells, table, controls);
        mmgr_line_put(line, label);
        mmgr_line_put(line, ", ");
        mmgr_line_decimal(line, corpus->count, 1u);
        mmgr_line_put(line, " symbols over ");
        mmgr_line_decimal(line, corpus->distinct, 1u);
        mmgr_line_ch(line, '\n');
        regimes_discarded_put(line, table, controls);
        regimes_buffered_put(line, table, controls, needed);
        regimes_verdict_put(line, table, needed);
        platform_cell_released(cells.places.places, REGIMES_PLACE);
    }
    platform_cell_released(cells.starts, REGIMES_PLACE);
    platform_cell_released(cells.bytes, REGIMES_PLACE);
    platform_cell_released(table, REGIMES_PLACE);
    return ok;
}

// The report on the corpus at `path` and on its null. 1, 0 where it is absent or too short, or -1 with no room
static int regimes_path_put(VerbaLinea *line, const char *path, RegimeControls *controls)
{
    ByteCorpus corpus;
    char label[BYTE_CORPUS_NAME + 32u];
    char name[BYTE_CORPUS_NAME];
    const ByteCorpusAnswer answer = byte_corpus_read(path, 0u, REGIMES_PLACE, &corpus);
    if (answer != BYTE_CORPUS_READ)
    {
        return (answer == BYTE_CORPUS_NO_ROOM) ? -1 : 0;
    }
    const int enough = corpus.count >= CORPUS_ANCHORS_FLOOR;
    byte_corpus_name(path, 1, name);
    int ok = !enough || regimes_put(line, name, &corpus, controls);
    if (ok && enough)
    {
        ZetaTwister twister;
        twister_seed(&twister, CORPUS_ANCHORS_SEED);
        byte_corpus_shuffled(&twister, corpus.symbols, corpus.count);
        VerbaLinea words = mmgr_line_over(label, EMBED_SIZEOF(label));
        mmgr_line_put(&words, name);
        mmgr_line_put(&words, " shuffled (the null)");
        (void)mmgr_line_finish(&words);
        ok = regimes_put(line, label, &corpus, controls);
    }
    byte_corpus_released(&corpus);
    return ok ? enough : -1;
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    RegimeControls controls = {0};
    unsigned int read = 0u;
    if (argc < 2)
    {
        mmgr_line_put(line, "usage: survivor_regimes corpus.sym [more.sym ...]\n");
        return 1;
    }
    for (int at = 1; at < argc; at += 1)
    {
        const int answer = regimes_path_put(line, argv[at], &controls);
        if (answer < 0)
        {
            mmgr_line_put(line, "  the pool cannot hold the corpus\n");
            return 1;
        }
        // the corpora of the report go first in the arguments, in their order
        const int next = 1 + (int)read;
        char *const path = argv[at];
        argv[at] = (answer != 0) ? argv[next] : argv[at];
        argv[next] = (answer != 0) ? path : argv[next];
        read += (answer != 0) ? 1u : 0u;
    }
    mmgr_line_put(line, "read:\n");
    for (unsigned int at = 1u; at <= read; at += 1u)
    {
        mmgr_line_put(line, "  ");
        mmgr_line_put(line, argv[at]);
        mmgr_line_ch(line, '\n');
    }
    if (read == 0u)
    {
        mmgr_line_put(line, "  nothing: no corpus of ");
        mmgr_line_decimal(line, CORPUS_ANCHORS_FLOOR, 1u);
        mmgr_line_put(line, " symbols or more was given, and no row above is a result\n");
        return 2;
    }
    mmgr_line_put(line, "controls:\n  routes disagree on ");
    mmgr_line_decimal(line, controls.disagreements, 1u);
    mmgr_line_put(line, " needles (must be 0)\n  real occurrences dropped when discarded: ");
    mmgr_line_decimal(line, controls.discard_dropped, 1u);
    mmgr_line_put(line, " (must be 0)\n  a zero entry store dropped every planted occurrence: ");
    mmgr_line_put(line, controls.zero_store_failed ? "no\n" : "yes\n");
    return ((controls.disagreements != 0u) || (controls.discard_dropped != 0u) || controls.zero_store_failed) ? 1 : 0;
}

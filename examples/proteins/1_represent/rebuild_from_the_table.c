// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: PRO-1-003
//
// Every model of the corpus from a table of lengths and the cell of each residue, and how far that is from the model.
//
//   Usage:  examples/proteins/build_proteins.sh rebuild_from_the_table [limit]
//
// A backbone is its lengths and its turns, and where the molecule is has no part in it. The way back is the test of
// that (protein_shape.h). With the terms of a run itself, the way back must give the run to the last digit of the file.
// That is the positive control, and the report has it first.
//
// Then the two torsions of the fold go to the centers of a grid of two degrees, the grid of the published rules. The
// lengths, the angles and the peptide torsion stay as they are. The report has the distance from the model over the
// whole run. It has it by the atom of the backbone too, and by the published resolution of the model.
//
// Every run of every chain goes in. A torsion needs four points, and that is the only bound.
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#include "base/arith/arith.h"

#include "../protein_corpus.h"
#include "../protein_record.h"

// the most runs of a corpus
#define REBUILD_RUNS 262144u
#define REBUILD_NEAR 1.0
#define REBUILD_FAR 2.0

static const char *const s_atoms[PROTEIN_BACKBONE] = {"N", "CA", "C"};

// a run with the band of its model, and the root of the mean square of its distances
typedef struct
{
    double band;
    double apart;
} RebuildRun;

typedef struct
{
    RebuildRun *runs;
    unsigned int count;
    unsigned int models;
    double worst;
    double sums[PROTEIN_BACKBONE];
    unsigned long long counts[PROTEIN_BACKBONE];
} RebuildTally;

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

// One run into the tally. `terms` and `built` have room for its points
static void rebuild_run(const ProteinPoint *run, unsigned int count, double band, ProteinTerms *terms,
                        ProteinPoint *built, RebuildTally *tally)
{
    double squares = 0.0;
    protein_terms(run, count, terms);
    protein_built(run, terms, count, built);
    protein_superposed(built, run, count);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const double apart = protein_apart(&built[at], &run[at]);
        tally->worst = (apart > tally->worst) ? apart : tally->worst;
    }
    protein_folded(run, count, terms, built);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const double apart = protein_apart(&built[at], &run[at]);
        squares += apart * apart;
        tally->sums[at % PROTEIN_BACKBONE] += apart;
        tally->counts[at % PROTEIN_BACKBONE] += 1ULL;
    }
    tally->runs[tally->count] = (RebuildRun){.band = band, .apart = arith_root(squares / (double)count)};
    tally->count += 1u;
}

// Every run of one model. 1, or 0 where the pool or the table has no room
static int rebuild_model(VerbaLinea *line, const char *code, RebuildTally *tally)
{
    ProteinText model;
    ProteinRecord record;
    ProteinRuns walk = {0};
    if (!protein_model_read(line, code, &model))
    {
        return 1;
    }
    (void)protein_record_read(code, &record);
    const unsigned long long room = (unsigned long long)model.atoms + 1ULL;
    // the terms and the points of a run go back at the end of this call: the temporary tier
    ProteinTerms *const terms =
        (ProteinTerms *)platform_cell_taken(room * EMBED_SIZEOF(ProteinTerms), PROTEIN_PLACE, PLATFORM_TIER_TEMPORARY);
    ProteinPoint *const built =
        (ProteinPoint *)platform_cell_taken(room * EMBED_SIZEOF(ProteinPoint), PROTEIN_PLACE, PLATFORM_TIER_TEMPORARY);
    int ok = (terms != EMBED_NULL) && (built != EMBED_NULL) && protein_runs_taken(&model, &walk);
    if (ok)
    {
        tally->models += 1u;
        protein_walk(model.text, model.size, PROTEIN_SHAPE_LEAST, &walk);
        for (unsigned int run = 0u; (run < walk.run_count) && ok; run += 1u)
        {
            ok = tally->count < REBUILD_RUNS;
            if (ok)
            {
                rebuild_run(&walk.points[walk.runs[run].first], walk.runs[run].count, protein_band(&record), terms,
                            built, tally);
            }
        }
    }
    protein_runs_released(&walk);
    platform_cell_released(built, PROTEIN_PLACE);
    platform_cell_released(terms, PROTEIN_PLACE);
    protein_text_released(&model);
    return ok;
}

static int rebuild_apart_order(const void *left, const void *right)
{
    const double one = ((const RebuildRun *)left)->apart;
    const double other = ((const RebuildRun *)right)->apart;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

static int rebuild_band_order(const void *left, const void *right)
{
    const int order = protein_band_order(((const RebuildRun *)left)->band, ((const RebuildRun *)right)->band);
    return (order != 0) ? order : rebuild_apart_order(left, right);
}

// The value at a part of the way through sorted runs, on the line between the two next to it
static double rebuild_quantile(const RebuildRun *runs, unsigned int count, double part)
{
    const double at = part * (double)(count - 1u);
    // Explicit cast of a place in the runs
    const unsigned int below = (unsigned int)at;
    const unsigned int above = ((below + 1u) < count) ? (below + 1u) : below;
    return runs[below].apart + ((runs[above].apart - runs[below].apart) * (at - (double)below));
}

static double rebuild_part_below(const RebuildRun *runs, unsigned int count, double bound)
{
    unsigned int below = 0u;
    while ((below < count) && (runs[below].apart < bound))
    {
        below += 1u;
    }
    return (100.0 * (double)below) / (double)count;
}

static void rebuild_whole_put(VerbaLinea *line, const RebuildTally *tally)
{
    mmgr_line_put(line, "  positive control: the walk passed a run's own terms rebuilds it to within\n  ");
    mmgr_line_exponent(line, tally->worst, 2u, 0u, EMBED_FALSE);
    mmgr_line_put(line, " A over ");
    mmgr_line_decimal(line, tally->models, 1u);
    mmgr_line_put(line, " proteins, ");
    mmgr_line_decimal(line, tally->count, 1u);
    mmgr_line_put(line, " runs. The transform loses nothing.\n\n"
                        "  magnitude table + 2-degree cell, RMSD per run against the deposit:\n    median ");
    mmgr_line_fixed(line, rebuild_quantile(tally->runs, tally->count, 0.5), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(line, " A   Q1 ");
    mmgr_line_fixed(line, rebuild_quantile(tally->runs, tally->count, 0.25), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(line, "   Q3 ");
    mmgr_line_fixed(line, rebuild_quantile(tally->runs, tally->count, 0.75), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(line, "   under 1 A ");
    mmgr_line_fixed(line, rebuild_part_below(tally->runs, tally->count, REBUILD_NEAR), 1u, 0u, EMBED_FALSE);
    mmgr_line_put(line, "%   under 2 A ");
    mmgr_line_fixed(line, rebuild_part_below(tally->runs, tally->count, REBUILD_FAR), 1u, 0u, EMBED_FALSE);
    mmgr_line_put(line, "%\n\n  disagreement by constituent (mean gap per backbone atom, A):\n");
    for (unsigned int atom = 0u; atom < PROTEIN_BACKBONE; atom += 1u)
    {
        mmgr_line_put(line, "    ");
        mmgr_line_put_columns(line, s_atoms[atom], 4u);
        mmgr_line_fixed(line, tally->sums[atom] / (double)tally->counts[atom], 3u, 0u, EMBED_FALSE);
        mmgr_line_ch(line, '\n');
    }
}

static void rebuild_bands_put(VerbaLinea *line, const RebuildTally *tally)
{
    unsigned int first = 0u;
    mmgr_line_put(line, "\n  disagreement by resolution band (median RMSD, count):\n");
    while (first < tally->count)
    {
        unsigned int count = 1u;
        while (((first + count) < tally->count) && (tally->runs[first + count].band == tally->runs[first].band))
        {
            count += 1u;
        }
        mmgr_line_put(line, "    ");
        protein_band_put(line, tally->runs[first].band, 9u);
        mmgr_line_put(line, " median ");
        mmgr_line_fixed(line, rebuild_quantile(&tally->runs[first], count, 0.5), 3u, 0u, EMBED_FALSE);
        mmgr_line_put(line, " A   ");
        mmgr_line_decimal(line, count, 1u);
        mmgr_line_put(line, " runs\n");
        first += count;
    }
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    ProteinCorpus corpus;
    RebuildTally tally = {0};
    if (!protein_corpus_listed(line, &corpus))
    {
        return 1;
    }
    // Explicit cast of a count of models
    const unsigned int limit =
        (argc > 1) ? (unsigned int)EMBED_CALL(cellul.to_ulong, TransfiguroCfg, .src = argv[1], .end = EMBED_NULL) : 0u;
    // the runs with the room of a sort after them, to the end of the program: the persistent tier
    tally.runs = (RebuildRun *)platform_cell_taken(2ULL * REBUILD_RUNS * EMBED_SIZEOF(RebuildRun), PROTEIN_PLACE,
                                                   PLATFORM_TIER_PERSISTENT);
    int ok = tally.runs != EMBED_NULL;
    mmgr_line_put(line, "  The magnitude table is the bond lengths and angles; the direction is phi and psi,\n"
                        "  each quantized to the Richardson 2-degree grid. omega retains its measured value.\n\n");
    for (unsigned int at = 0u; (at < corpus.count) && ((limit == 0u) || (at < limit)) && ok; at += 1u)
    {
        ok = rebuild_model(line, corpus.codes[at].code, &tally);
    }
    if (!ok)
    {
        mmgr_line_put(line, "  the pool or the table has no room for the runs of the corpus\n");
    }
    else if (tally.count == 0u)
    {
        mmgr_line_put(line, "  no reconstructable run in the corpus.\n");
        ok = 0;
    }
    else
    {
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = tally.runs, .bytes = EMBED_SIZEOF(RebuildRun),
                         .scratch = &tally.runs[REBUILD_RUNS], .count = tally.count, .order = rebuild_apart_order);
        rebuild_whole_put(line, &tally);
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = tally.runs, .bytes = EMBED_SIZEOF(RebuildRun),
                         .scratch = &tally.runs[REBUILD_RUNS], .count = tally.count, .order = rebuild_band_order);
        rebuild_bands_put(line, &tally);
    }
    platform_cell_released(tally.runs, PROTEIN_PLACE);
    protein_corpus_released(&corpus);
    return ok ? 0 : 1;
}

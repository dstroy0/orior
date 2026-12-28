// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: PRO-6-001
//
// The outlier rate from the torsions against the rate that wwPDB published, over proteins from a draw.
//
//   Usage:  examples/proteins/build_proteins.sh published_outlier_rate [how many proteins]
//
// This is the positive control of the subject. Both halves of it are the work of others. The contours are those of the
// Richardson laboratory. The pipeline of wwPDB has the outlier percentage of each entry.
//
// The proteins come from a draw over every X-ray entry of the archive (fetch_proteins.py). The best models almost all
// have a rate of 0, and an instrument that always gave 0 would pass on them. The draw has the whole range of
// resolution, and its rates go from 0 to several percent.
//
// A residue near a cutoff can be on one side here and on the other there, as the rules are on a grid.
// The report has three counts for that reason: the same rate, a rate within one residue, and a miss. It has the misses
// by resolution too.
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#include "../protein_record.h"
#include "../ramachandran_rules.h"

#define ORACLE_TARGET 1000u
#define ORACLE_DRAW PROTEIN_RULES "/draw.txt"
// how close two percentages are where they are the same, and what goes on top of one residue
#define ORACLE_SAME 0.05
#define ORACLE_SLACK 0.01
#define ORACLE_BANDS 128u

typedef struct
{
    double band;
    unsigned int seen;
    unsigned int agreed;
} OracleBand;

typedef struct
{
    unsigned int graded;
    unsigned int exact;
    unsigned int within;
    unsigned int misses;
    unsigned int over;
    OracleBand bands[ORACLE_BANDS];
    unsigned int band_count;
} OracleTally;

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 27u;
}

// the band into the tally, a new one where it is not there yet
static void oracle_banded(OracleTally *tally, double band, int agreed)
{
    unsigned int at = 0u;
    while ((at < tally->band_count) && (tally->bands[at].band != band))
    {
        at += 1u;
    }
    if (at == ORACLE_BANDS)
    {
        return;
    }
    if (at == tally->band_count)
    {
        tally->bands[at] = (OracleBand){.band = band};
        tally->band_count += 1u;
    }
    tally->bands[at].seen += 1u;
    tally->bands[at].agreed += agreed ? 1u : 0u;
}

static void oracle_row_put(VerbaLinea *line, const char *code, const ProteinRecord *record, unsigned int outliers,
                           unsigned int count, OracleTally *tally)
{
    const double recovered = (100.0 * (double)outliers) / (double)count;
    const double apart = recovered - record->rate;
    const double size = (apart < 0.0) ? -apart : apart;
    const int agreed = size <= ((100.0 / (double)count) + ORACLE_SLACK);
    const int same = size < ORACLE_SAME;
    tally->graded += 1u;
    tally->exact += same ? 1u : 0u;
    tally->within += (!same && agreed) ? 1u : 0u;
    tally->misses += (!same && !agreed) ? 1u : 0u;
    tally->over += (!same && !agreed && (apart > 0.0)) ? 1u : 0u;
    oracle_banded(tally, protein_band(record), agreed);
    char cell[PROTEIN_CELL];
    VerbaLinea words = mmgr_line_over(cell, PROTEIN_CELL);
    mmgr_line_put(&words, (apart >= 0.0) ? "+" : "");
    mmgr_line_fixed(&words, apart, 2u, 0u, EMBED_FALSE);
    (void)mmgr_line_finish(&words);
    mmgr_line_put(line, "  ");
    mmgr_line_put_columns(line, code, 7u);
    mmgr_line_fixed(line, recovered, 2u, 7u, EMBED_FALSE);
    mmgr_line_ch(line, ' ');
    mmgr_line_fixed(line, record->rate, 2u, 7u, EMBED_FALSE);
    mmgr_line_ch(line, ' ');
    mmgr_line_put_right(line, cell, 8u);
    mmgr_line_ch(line, ' ');
    if (record->has_resolution)
    {
        protein_number_put(line, record->resolution, 2u, 7u);
    }
    else
    {
        mmgr_line_put_columns(line, "?", 7u);
    }
    protein_count_put(line, count, 7u);
    mmgr_line_put(line, same ? "exact\n" : (agreed ? "within one residue\n" : "MISS\n"));
}

// One protein of the draw into the tally. 1, or 0 where the pool has no room
static int oracle_graded(VerbaLinea *line, const char *code, const ProteinRecord *record, const Rules *rules,
                         OracleTally *tally)
{
    ProteinText model;
    // an entry with no file in the format of PDB is not in the count
    if (!protein_model_read(EMBED_NULL, code, &model))
    {
        return 1;
    }
    // the residues go back at the end of this call: the temporary tier
    ProteinResidue *const residues =
        (ProteinResidue *)platform_cell_taken(((unsigned long long)model.atoms + 1ULL) * EMBED_SIZEOF(ProteinResidue),
                                              PROTEIN_PLACE, PLATFORM_TIER_TEMPORARY);
    const long long count =
        (residues != EMBED_NULL) ? protein_residues(model.text, model.size, PROTEIN_PLACE, residues) : -1LL;
    unsigned int outliers = 0u;
    for (long long at = 0LL; at < count; at += 1LL)
    {
        outliers += rules_scored(rules, &residues[at]).outlier ? 1u : 0u;
    }
    if (count > 0LL)
    {
        // Explicit cast of a count above 0
        oracle_row_put(line, code, record, outliers, (unsigned int)count, tally);
    }
    platform_cell_released(residues, PROTEIN_PLACE);
    protein_text_released(&model);
    return count >= 0LL;
}

// Each code of the draw until enough of them have a grade, or until one has no record here. 1, or 0 where the pool has
// no room
static int oracle_drawn(VerbaLinea *line, const ProteinText *draw, const Rules *rules, unsigned int target,
                        OracleTally *tally)
{
    unsigned long long at = 0ULL;
    int ok = 1;
    int more = 1;
    while ((at < draw->size) && (tally->graded < target) && ok && more)
    {
        char code[PROTEIN_CODE] = {0};
        ProteinRecord record;
        // Explicit cast of a run inside the file
        const embed_word run = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &draw->text[at],
                                          .cap = (embed_word)(draw->size - at), .other = "\r\n", .other_cap = 3u);
        if ((run != 0u) && (run < PROTEIN_CODE))
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = code, .src = &draw->text[at], .bytes = run);
            more = protein_record_read(code, &record);
            if (more && record.has_rate)
            {
                ok = oracle_graded(line, code, &record, rules, tally);
            }
        }
        at += (unsigned long long)run + 1ULL;
    }
    return ok;
}

static int oracle_band_order(const void *left, const void *right)
{
    return protein_band_order(((const OracleBand *)left)->band, ((const OracleBand *)right)->band);
}

static void oracle_part_put(VerbaLinea *line, unsigned int count, unsigned int of)
{
    mmgr_line_fixed(line, (100.0 * (double)count) / (double)of, 1u, 0u, EMBED_FALSE);
}

static void oracle_put(VerbaLinea *line, OracleTally *tally)
{
    OracleBand spare[ORACLE_BANDS];
    mmgr_line_put(line, "\n  ");
    mmgr_line_decimal(line, tally->graded, 1u);
    mmgr_line_put(line, " proteins graded\n  ");
    mmgr_line_decimal(line, tally->exact, 1u);
    mmgr_line_put(line, " on the published rate exactly (");
    oracle_part_put(line, tally->exact, tally->graded);
    mmgr_line_put(line, " percent)\n  ");
    mmgr_line_decimal(line, tally->within, 1u);
    mmgr_line_put(line, " more within a single residue (");
    oracle_part_put(line, tally->exact + tally->within, tally->graded);
    mmgr_line_put(line, " percent cumulative)\n  ");
    mmgr_line_decimal(line, tally->misses, 1u);
    mmgr_line_put(line, " clear misses (");
    oracle_part_put(line, tally->misses, tally->graded);
    mmgr_line_put(line, " percent)\n");
    if (tally->misses != 0u)
    {
        mmgr_line_put(line, "\n  ");
        mmgr_line_decimal(line, tally->over, 1u);
        mmgr_line_put(line, " of ");
        mmgr_line_decimal(line, tally->misses, 1u);
        mmgr_line_put(line, " misses count MORE outliers than wwPDB, not fewer\n");
    }
    mmgr_line_put(line, "\n  agreement within one residue, by resolution band\n");
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = tally->bands, .bytes = EMBED_SIZEOF(OracleBand), .scratch = spare,
                     .count = tally->band_count, .order = oracle_band_order);
    for (unsigned int at = 0u; at < tally->band_count; at += 1u)
    {
        const OracleBand *const band = &tally->bands[at];
        mmgr_line_put(line, "    ");
        protein_band_put(line, band->band, 8u);
        mmgr_line_ch(line, ' ');
        mmgr_line_decimal_columns(line, band->agreed, 4u);
        mmgr_line_put(line, " of ");
        mmgr_line_decimal_columns(line, band->seen, 4u);
        mmgr_line_put(line, "  (");
        oracle_part_put(line, band->agreed, band->seen);
        mmgr_line_put(line, " percent)\n");
    }
    mmgr_line_put(line, "\n  The angle is exact; the residual is which residues each side scores, which is a\n"
                        "  counting convention and not the geometry.\n");
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    // Explicit cast of a count of proteins
    const unsigned int target =
        (argc > 1) ? (unsigned int)EMBED_CALL(cellul.to_ulong, TransfiguroCfg, .src = argv[1], .end = EMBED_NULL)
                   : ORACLE_TARGET;
    Rules rules;
    ProteinText draw;
    OracleTally tally = {0};
    if (!rules_read(line, &rules))
    {
        return 1;
    }
    mmgr_line_put(line, "  Predicted: the recovered outlier rate lands on the published one, exactly or\n"
                        "  within a single residue, on nearly every protein, from the torsions alone.\n"
                        "  The corpus is ");
    mmgr_line_decimal(line, target, 1u);
    mmgr_line_put(line, " proteins drawn at random from every X-ray entry in the PDB.\n\n"
                        "  code   recov %  pub %    delta     res    n      agreement\n");
    int ok = protein_text_read(ORACLE_DRAW, &draw);
    if (ok)
    {
        ok = oracle_drawn(line, &draw, &rules, target, &tally);
        protein_text_released(&draw);
    }
    if (ok && (tally.graded != 0u))
    {
        oracle_put(line, &tally);
    }
    else
    {
        mmgr_line_put(line, "\n  nothing graded. " PROTEIN_FETCH);
        ok = 0;
    }
    rules_released(&rules);
    return ok ? 0 : 1;
}

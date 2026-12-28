// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: PRO-x-003
//
// The families that the proteins of the corpus fall into, by where their residues are on the plane of phi and psi.
//
//   Usage:  examples/proteins/build_proteins.sh derive_family_rules [--write]
//
// A family here is no name of a fold and no function. It is a group by the part of the residues in each cell of a grid.
// Three controls hold it.
//
// A null gives the width of the cells. A protein of some hundred residues cannot fill the 32400 cells of two degrees.
// There its cells are noise, and a draw of as many residues from the whole corpus is as far from the corpus as it is.
// The report has that distance for five widths.
//
// The gap statistic gives the count of the families (protein_families.h).
//
// The last control is a corpus with known families. The same steps must find the four that this program puts in. Where
// they do not, the program writes nothing.
//
// The corpus shows one range and no separate kinds. The gap grows with the count, and only its first step back is an
// answer. The cells of a family are where it has more than the whole corpus. With --write they go into
// family_rules_table.h.
#include "base/arith/arith.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#include "../family_rules.h"
#include "../protein_corpus.h"
#include "../protein_families.h"

#define DERIVE_TABLE "examples/proteins/family_rules_table.h"
#define DERIVE_SEED 20260916u
#define DERIVE_COUNTS_MOST 14u
// the fewest residues of a protein with a place in the corpus, and the most proteins of the widths
#define DERIVE_RESIDUES_LEAST 20u
#define DERIVE_WIDTH_PROTEINS 1500u
#define DERIVE_WIDTHS 5u
// the known families: how many, the proteins and the residues of each, and how far the residues are from their center
#define DERIVE_KNOWN 4u
#define DERIVE_KNOWN_PROTEINS 100u
#define DERIVE_KNOWN_RESIDUES 300u
#define DERIVE_KNOWN_DEVIATION 15.0
#define DERIVE_KNOWN_SEED 42u
#define DERIVE_PURITY 0.98
#define DERIVE_SHOWN 3u
#define DERIVE_HALF_TURN 180.0
#define DERIVE_PI 3.14159265358979323846
// the largest grid: two degrees over a whole turn
#define DERIVE_CELLS_MOST 32400u

static const double s_widths[DERIVE_WIDTHS] = {2.0, 4.0, 10.0, 20.0, 45.0};
static const double s_known[DERIVE_KNOWN][2] = {{-63.0, -43.0}, {-120.0, 130.0}, {-75.0, 145.0}, {60.0, 45.0}};

// the two torsions of a residue in degrees
typedef struct
{
    double phi;
    double psi;
} DeriveAngles;

// The residues of every model, and where those of each model start. Entry `count` of `starts` is their end
typedef struct
{
    DeriveAngles *angles;
    unsigned long long *starts;
    unsigned int count;
} DeriveCorpus;

// The rooms of a grid: the counts of one protein, those of a drawn one, and the parts of the whole corpus
typedef struct
{
    unsigned int *counts;
    unsigned int *drawn;
    double *whole;
    double *live;
    double *null;
} DeriveRoom;

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 31u;
}

static int derive_number_order(const void *left, const void *right)
{
    const double one = *(const double *)left;
    const double other = *(const double *)right;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// The residues of a walk: psi puts the nitrogen after a residue, and phi puts its carbon
static unsigned long long derive_angles(const ProteinRuns *walk, ProteinTerms *terms, DeriveAngles *angles)
{
    unsigned long long count = 0ULL;
    for (unsigned int run = 0u; run < walk->run_count; run += 1u)
    {
        const unsigned int length = walk->runs[run].count;
        protein_terms(&walk->points[walk->runs[run].first], length, terms);
        for (unsigned int psi = PROTEIN_BACKBONE; (psi + 2u) < length; psi += PROTEIN_BACKBONE)
        {
            angles[count] = (DeriveAngles){.phi = terms[psi + 2u].torsion * (DERIVE_HALF_TURN / DERIVE_PI),
                                           .psi = terms[psi].torsion * (DERIVE_HALF_TURN / DERIVE_PI)};
            count += 1ULL;
        }
    }
    return count;
}

// The residues of one model after those of the others. 1, or 0 where the pool has no room
static int derive_model(VerbaLinea *line, const char *code, DeriveCorpus *corpus)
{
    ProteinText model;
    ProteinRuns walk = {0};
    unsigned long long *const start = &corpus->starts[corpus->count];
    int ok = 1;
    start[1] = start[0];
    corpus->count += 1u;
    if (!protein_model_read(line, code, &model))
    {
        return 1;
    }
    // the terms of a run go back at the end of this call: the temporary tier
    ProteinTerms *const terms = (ProteinTerms *)platform_cell_taken(
        ((unsigned long long)model.atoms + 1ULL) * EMBED_SIZEOF(ProteinTerms), PROTEIN_PLACE, PLATFORM_TIER_TEMPORARY);
    ok = (terms != EMBED_NULL) && protein_runs_taken(&model, &walk);
    if (ok)
    {
        protein_walk(model.text, model.size, PROTEIN_SHAPE_LEAST, &walk);
        start[1] = start[0] + derive_angles(&walk, terms, &corpus->angles[start[0]]);
    }
    protein_runs_released(&walk);
    platform_cell_released(terms, PROTEIN_PLACE);
    protein_text_released(&model);
    return ok;
}

// The residues of every model of the corpus. A first pass counts the atoms, and the cell has room for a third of them.
// 1, or 0 where the pool has no room
static int derive_corpus(VerbaLinea *line, const ProteinCorpus *codes, DeriveCorpus *corpus)
{
    unsigned long long atoms = 0ULL;
    for (unsigned int at = 0u; at < codes->count; at += 1u)
    {
        ProteinText model;
        if (protein_model_read(EMBED_NULL, codes->codes[at].code, &model))
        {
            atoms += model.atoms;
            protein_text_released(&model);
        }
    }
    // the program keeps the residues to its end: the persistent tier
    *corpus = (DeriveCorpus){0};
    corpus->angles = (DeriveAngles *)platform_cell_taken(
        ((atoms / PROTEIN_BACKBONE) + 1ULL) * EMBED_SIZEOF(DeriveAngles), PROTEIN_PLACE, PLATFORM_TIER_PERSISTENT);
    corpus->starts = (unsigned long long *)platform_cell_cleared((unsigned long long)codes->count + 1ULL,
                                                                 EMBED_SIZEOF(unsigned long long), PROTEIN_PLACE,
                                                                 PLATFORM_TIER_PERSISTENT);
    int ok = (corpus->angles != EMBED_NULL) && (corpus->starts != EMBED_NULL);
    for (unsigned int at = 0u; (at < codes->count) && ok; at += 1u)
    {
        ok = derive_model(line, codes->codes[at].code, corpus);
    }
    return ok;
}

// The residues of one protein in each cell of a grid. The answer is their count
static unsigned int derive_signature(const DeriveCorpus *corpus, unsigned int protein, double degrees,
                                     unsigned int side, unsigned int *counts)
{
    for (unsigned int cell = 0u; cell < (side * side); cell += 1u)
    {
        counts[cell] = 0u;
    }
    for (unsigned long long at = corpus->starts[protein]; at < corpus->starts[protein + 1u]; at += 1ULL)
    {
        counts[family_cell(corpus->angles[at].phi, corpus->angles[at].psi, degrees, side)] += 1u;
    }
    // Explicit cast: the residues of one protein are far fewer than a count can say
    return (unsigned int)(corpus->starts[protein + 1u] - corpus->starts[protein]);
}

// The part of the residues of the first `proteins` in each cell of a grid
static void derive_whole(const DeriveCorpus *corpus, unsigned int proteins, double degrees, unsigned int side,
                         double *whole)
{
    double total = 0.0;
    for (unsigned int cell = 0u; cell < (side * side); cell += 1u)
    {
        whole[cell] = 0.0;
    }
    for (unsigned int protein = 0u; protein < proteins; protein += 1u)
    {
        const unsigned long long from = corpus->starts[protein];
        const unsigned long long to = corpus->starts[protein + 1u];
        for (unsigned long long at = from; (at < to) && ((to - from) >= DERIVE_RESIDUES_LEAST); at += 1ULL)
        {
            whole[family_cell(corpus->angles[at].phi, corpus->angles[at].psi, degrees, side)] += 1.0;
            total += 1.0;
        }
    }
    for (unsigned int cell = 0u; cell < (side * side); cell += 1u)
    {
        whole[cell] /= total;
    }
}

// The distance of Jensen and Shannon between the counts of a protein and the parts of the corpus, in bits
static double derive_distance(const unsigned int *counts, unsigned int total, const double *whole, unsigned int cells)
{
    double one = 0.0;
    double other = 0.0;
    for (unsigned int cell = 0u; cell < cells; cell += 1u)
    {
        const double part = (double)counts[cell] / (double)total;
        const double middle = 0.5 * (part + whole[cell]);
        one += (part > 0.0) ? (part * arith_log2(part / middle)) : 0.0;
        other += (whole[cell] > 0.0) ? (whole[cell] * arith_log2(whole[cell] / middle)) : 0.0;
    }
    return (0.5 * one) + (0.5 * other);
}

static double derive_median(double *values, unsigned int count, double *spare)
{
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = values, .bytes = EMBED_SIZEOF(double), .scratch = spare,
                     .count = count, .order = derive_number_order);
    return ((count % 2u) != 0u) ? values[count / 2u] : ((values[(count / 2u) - 1u] + values[count / 2u]) / 2.0);
}

// The distance of the proteins from the corpus at each width, and that of a draw of as many residues
static void derive_widths_put(VerbaLinea *line, const DeriveCorpus *corpus, DeriveRoom *room, Pcg64 *draw)
{
    const unsigned int proteins = (corpus->count < DERIVE_WIDTH_PROTEINS) ? corpus->count : DERIVE_WIDTH_PROTEINS;
    mmgr_line_put(line, "  resolution sweep (live vs residue-count-matched marginal null, Jensen-Shannon):\n");
    for (unsigned int width = 0u; width < DERIVE_WIDTHS; width += 1u)
    {
        // Explicit cast of a count of cells
        const unsigned int side = (unsigned int)((2.0 * DERIVE_HALF_TURN) / s_widths[width]);
        unsigned int used = 0u;
        derive_whole(corpus, proteins, s_widths[width], side, room->whole);
        for (unsigned int protein = 0u; protein < proteins; protein += 1u)
        {
            const unsigned int total = derive_signature(corpus, protein, s_widths[width], side, room->counts);
            if (total >= DERIVE_RESIDUES_LEAST)
            {
                room->live[used] = derive_distance(room->counts, total, room->whole, side * side);
                pcg64_multinomial(draw, total, room->whole, side * side, room->drawn);
                room->null[used] = derive_distance(room->drawn, total, room->whole, side * side);
                used += 1u;
            }
        }
        const double live = derive_median(room->live, used, &room->live[DERIVE_WIDTH_PROTEINS]);
        const double null = derive_median(room->null, used, &room->null[DERIVE_WIDTH_PROTEINS]);
        mmgr_line_put(line, "    ");
        mmgr_line_fixed(line, s_widths[width], 1u, 5u, EMBED_FALSE);
        mmgr_line_put(line, " deg  live med=");
        mmgr_line_fixed(line, live, 4u, 0u, EMBED_FALSE);
        mmgr_line_put(line, "  null med=");
        mmgr_line_fixed(line, null, 4u, 0u, EMBED_FALSE);
        mmgr_line_put(line, "  gap=");
        mmgr_line_fixed(line, live - null, 4u, 0u, EMBED_FALSE);
        mmgr_line_ch(line, '\n');
    }
}

// the root of the part of the residues in each cell. The distance of two such rows is that of Hellinger
static void derive_row(const unsigned int *counts, unsigned int total, double *row)
{
    for (unsigned int cell = 0u; cell < FAMILY_CELLS; cell += 1u)
    {
        row[cell] = arith_root((double)counts[cell] / (double)total);
    }
}

// Rows from the known families. Each protein takes all of its phi first and then all of its psi
static void derive_known_rows(Pcg64 *draw, unsigned int *counts, double *rows)
{
    for (unsigned int protein = 0u; protein < (DERIVE_KNOWN * DERIVE_KNOWN_PROTEINS); protein += 1u)
    {
        const double *const center = s_known[protein / DERIVE_KNOWN_PROTEINS];
        double phi[DERIVE_KNOWN_RESIDUES];
        for (unsigned int cell = 0u; cell < FAMILY_CELLS; cell += 1u)
        {
            counts[cell] = 0u;
        }
        for (unsigned int residue = 0u; residue < DERIVE_KNOWN_RESIDUES; residue += 1u)
        {
            phi[residue] = center[0] + (DERIVE_KNOWN_DEVIATION * pcg64_normal(draw));
        }
        for (unsigned int residue = 0u; residue < DERIVE_KNOWN_RESIDUES; residue += 1u)
        {
            const double psi = center[1] + (DERIVE_KNOWN_DEVIATION * pcg64_normal(draw));
            counts[family_cell(phi[residue], psi, FAMILY_DEGREES, FAMILY_SIDE)] += 1u;
        }
        derive_row(counts, DERIVE_KNOWN_RESIDUES, &rows[(unsigned long long)protein * FAMILY_CELLS]);
    }
}

// The part of the rows whose group has their own family as its most common one
static double derive_purity(const FamiliesData *data)
{
    unsigned int members[DERIVE_KNOWN][DERIVE_KNOWN] = {{0u}};
    unsigned int pure = 0u;
    for (unsigned int row = 0u; row < data->rows; row += 1u)
    {
        members[data->labels[row]][row / DERIVE_KNOWN_PROTEINS] += 1u;
    }
    for (unsigned int group = 0u; group < DERIVE_KNOWN; group += 1u)
    {
        unsigned int most = 0u;
        for (unsigned int family = 0u; family < DERIVE_KNOWN; family += 1u)
        {
            most = (members[group][family] > most) ? members[group][family] : most;
        }
        pure += most;
    }
    return (double)pure / (double)data->rows;
}

// The control with known families. 1 where the steps find them, 0 where they do not, and -1 where the pool has no room
static int derive_control_put(VerbaLinea *line, unsigned int *counts, Pcg64 *draw)
{
    const unsigned int rows = DERIVE_KNOWN * DERIVE_KNOWN_PROTEINS;
    FamiliesGap gaps[FAMILIES_MOST + 1u];
    FamiliesData data = {0};
    // the rows go back at the end of this call: the temporary tier
    double *const values = (double *)platform_cell_taken((unsigned long long)rows * FAMILY_CELLS * EMBED_SIZEOF(double),
                                                         PROTEIN_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned int found = 0u;
    double purity = 0.0;
    if (values != EMBED_NULL)
    {
        derive_known_rows(draw, counts, values);
        found = families_taken(&data, values, rows, FAMILY_CELLS, PROTEIN_PLACE)
                    ? families_counted(&data, DERIVE_KNOWN + 4u, draw, PROTEIN_PLACE, gaps)
                    : 0u;
    }
    if (found != 0u)
    {
        families_grouped(&data, DERIVE_KNOWN, DERIVE_KNOWN_SEED);
        purity = derive_purity(&data);
        mmgr_line_put(line, "  positive control: planted K=");
        mmgr_line_decimal(line, DERIVE_KNOWN, 1u);
        mmgr_line_put(line, ", recovered k*=");
        mmgr_line_decimal(line, found, 1u);
        mmgr_line_put(line, ", purity=");
        mmgr_line_fixed(line, purity, 3u, 0u, EMBED_FALSE);
        mmgr_line_ch(line, '\n');
    }
    families_released(&data, PROTEIN_PLACE);
    platform_cell_released(values, PROTEIN_PLACE);
    return (found == 0u) ? -1 : (((found == DERIVE_KNOWN) && (purity > DERIVE_PURITY)) ? 1 : 0);
}

// a cell with how much more of a family is in it than of the corpus
typedef struct
{
    double excess;
    unsigned int cell;
} DeriveExcess;

static int derive_excess_order(const void *left, const void *right)
{
    const DeriveExcess *const one = (const DeriveExcess *)left;
    const DeriveExcess *const other = (const DeriveExcess *)right;
    if (one->excess != other->excess)
    {
        return (one->excess > other->excess) ? -1 : 1;
    }
    return (one->cell > other->cell) ? -1 : ((one->cell < other->cell) ? 1 : 0);
}

// a part to four places, as the table has it
static double derive_rounded(double part)
{
    return arith_round_even(part * 10000.0) / 10000.0;
}

// One family: the mean of the parts of its proteins in each cell, and the cells with the most over the corpus
static ProteinFamily derive_family(const FamiliesData *data, unsigned int group, const double *whole)
{
    static double s_mean[FAMILY_CELLS];
    static DeriveExcess s_excess[2u * FAMILY_CELLS];
    ProteinFamily family = {0};
    for (unsigned int cell = 0u; cell < FAMILY_CELLS; cell += 1u)
    {
        s_mean[cell] = 0.0;
    }
    for (unsigned int row = 0u; row < data->rows; row += 1u)
    {
        const double *const value = &data->values[(unsigned long long)row * FAMILY_CELLS];
        for (unsigned int cell = 0u; (cell < FAMILY_CELLS) && (data->labels[row] == group); cell += 1u)
        {
            // a row has the root of each part
            s_mean[cell] += value[cell] * value[cell];
        }
        family.members += (data->labels[row] == group) ? 1u : 0u;
    }
    for (unsigned int cell = 0u; cell < FAMILY_CELLS; cell += 1u)
    {
        s_mean[cell] /= (family.members != 0u) ? (double)family.members : 1.0;
        s_excess[cell] = (DeriveExcess){.excess = s_mean[cell] - whole[cell], .cell = cell};
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = s_excess, .bytes = EMBED_SIZEOF(DeriveExcess),
                     .scratch = &s_excess[FAMILY_CELLS], .count = FAMILY_CELLS, .order = derive_excess_order);
    for (unsigned int at = 0u; (at < FAMILY_QUIRKS) && (s_excess[at].excess > 0.0); at += 1u)
    {
        const unsigned int cell = s_excess[at].cell;
        family.quirks[at] = (FamilyQuirk){.cell = cell,
                                          .family = derive_rounded(s_mean[cell]),
                                          .corpus = derive_rounded(whole[cell]),
                                          .excess = derive_rounded(s_excess[at].excess)};
    }
    return family;
}

// the center of a cell along an axis in whole degrees, with its sign
static void derive_center_put(VerbaLinea *line, unsigned int along)
{
    const double center = -DERIVE_HALF_TURN + (FAMILY_DEGREES * (double)along) + (FAMILY_DEGREES / 2.0);
    mmgr_line_put(line, (center >= 0.0) ? "+" : "");
    mmgr_line_fixed(line, center, 0u, 0u, EMBED_FALSE);
}

static void derive_family_put(VerbaLinea *line, unsigned int number, const ProteinFamily *family)
{
    mmgr_line_put(line, "    family ");
    mmgr_line_decimal(line, number, 1u);
    mmgr_line_put(line, ": ");
    mmgr_line_decimal_columns(line, family->members, 4u);
    mmgr_line_put(line, " proteins  quirk basins: ");
    for (unsigned int at = 0u; (at < DERIVE_SHOWN) && (family->quirks[at].family > 0.0); at += 1u)
    {
        mmgr_line_put(line, (at != 0u) ? ", phi" : "phi");
        derive_center_put(line, family->quirks[at].cell / FAMILY_SIDE);
        mmgr_line_put(line, "/psi");
        derive_center_put(line, family->quirks[at].cell % FAMILY_SIDE);
        mmgr_line_put(line, " +");
        mmgr_line_fixed(line, 100.0 * family->quirks[at].excess, 1u, 0u, EMBED_FALSE);
        mmgr_line_ch(line, '%');
    }
    mmgr_line_ch(line, '\n');
}

// The table of the families as a file of C. 1, or 0 where it does not write
static int derive_written(const FamiliesData *data, unsigned int count, unsigned int deposits, const double *whole)
{
    PlatformFile *const file = platform_file_open(DERIVE_TABLE, "wb");
    if (file == EMBED_NULL)
    {
        return 0;
    }
    VerbaLinea *const table = platform_file_line(file);
    mmgr_line_put(table,
                  "// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>\n"
                  "// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational\n"
                  "// family_rules_table.h: the families of ");
    mmgr_line_decimal(table, deposits, 1u);
    mmgr_line_put(table, " models, ");
    mmgr_line_decimal(table, data->rows, 1u);
    mmgr_line_put(table, " of them with enough residues. derive_family_rules.c writes\n"
                         "// this file with --write. Do not change it by hand\n"
                         "#ifndef FAMILY_RULES_TABLE_H\n#define FAMILY_RULES_TABLE_H\n#include \"family_rules.h\"\n\n"
                         "const ProteinFamily family_rules[] = {\n");
    for (unsigned int group = 0u; group < count; group += 1u)
    {
        const ProteinFamily family = derive_family(data, group, whole);
        mmgr_line_put(table, "    {");
        mmgr_line_decimal(table, family.members, 1u);
        mmgr_line_put(table, "u,\n     {");
        for (unsigned int at = 0u; at < FAMILY_QUIRKS; at += 1u)
        {
            mmgr_line_put(table, (at != 0u) ? "      {" : "{");
            mmgr_line_decimal(table, family.quirks[at].cell, 1u);
            mmgr_line_put(table, "u, ");
            mmgr_line_fixed(table, family.quirks[at].family, 4u, 0u, EMBED_FALSE);
            mmgr_line_put(table, ", ");
            mmgr_line_fixed(table, family.quirks[at].corpus, 4u, 0u, EMBED_FALSE);
            mmgr_line_put(table, ", ");
            mmgr_line_fixed(table, family.quirks[at].excess, 4u, 0u, EMBED_FALSE);
            mmgr_line_put(table, (at < (FAMILY_QUIRKS - 1u)) ? "},\n" : "}}},\n");
        }
    }
    mmgr_line_put(table, "};\n\n#endif\n");
    return platform_file_close(file) == 0;
}

// The families of the corpus. 1, or 0 where the pool has no room or the table does not write
static int derive_families_put(VerbaLinea *line, const DeriveCorpus *corpus, DeriveRoom *room, Pcg64 *draw, int write)
{
    FamiliesGap gaps[FAMILIES_MOST + 1u];
    FamiliesData data = {0};
    unsigned int used = 0u;
    // the rows go back at the end of this call: the temporary tier
    double *const values =
        (double *)platform_cell_taken((unsigned long long)corpus->count * FAMILY_CELLS * EMBED_SIZEOF(double),
                                      PROTEIN_PLACE, PLATFORM_TIER_TEMPORARY);
    for (unsigned int protein = 0u; (protein < corpus->count) && (values != EMBED_NULL); protein += 1u)
    {
        const unsigned int total = derive_signature(corpus, protein, FAMILY_DEGREES, FAMILY_SIDE, room->counts);
        if (total >= DERIVE_RESIDUES_LEAST)
        {
            derive_row(room->counts, total, &values[(unsigned long long)used * FAMILY_CELLS]);
            used += 1u;
        }
    }
    derive_whole(corpus, corpus->count, FAMILY_DEGREES, FAMILY_SIDE, room->whole);
    mmgr_line_put(line, "\n  gap statistic over the corpus:\n");
    platform_line_out_ended();
    const unsigned int found =
        ((used != 0u) && (values != EMBED_NULL) && families_taken(&data, values, used, FAMILY_CELLS, PROTEIN_PLACE))
            ? families_counted(&data, DERIVE_COUNTS_MOST, draw, PROTEIN_PLACE, gaps)
            : 0u;
    int ok = found != 0u;
    for (unsigned int count = 1u; (count <= DERIVE_COUNTS_MOST) && ok; count += 1u)
    {
        mmgr_line_put(line, "    k=");
        mmgr_line_decimal_columns(line, count, 2u);
        mmgr_line_put(line, "  gap=");
        mmgr_line_fixed(line, gaps[count].gap, 4u, 0u, EMBED_FALSE);
        mmgr_line_put(line, "  sd=");
        mmgr_line_fixed(line, gaps[count].deviation, 4u, 0u, EMBED_FALSE);
        mmgr_line_ch(line, '\n');
    }
    if (ok)
    {
        mmgr_line_put(line, "\n  emergent families: k* = ");
        mmgr_line_decimal(line, found, 1u);
        mmgr_line_put(line, " (soft partitions of a continuum)\n");
        for (unsigned int group = 0u; group < found; group += 1u)
        {
            const ProteinFamily family = derive_family(&data, group, room->whole);
            derive_family_put(line, group, &family);
        }
        ok = !write || derive_written(&data, found, corpus->count, room->whole);
        mmgr_line_put(line, write ? (ok ? "\n  wrote " : "\n  no write of ") : "\n  add --write to emit ");
        mmgr_line_put(line, DERIVE_TABLE "\n");
    }
    families_released(&data, PROTEIN_PLACE);
    platform_cell_released(values, PROTEIN_PLACE);
    return ok;
}

// every step over the corpus, in rooms that the program has. The answer is the exit code
static int derive_steps(VerbaLinea *line, const DeriveCorpus *corpus, DeriveRoom *room, int write)
{
    Pcg64 draw;
    pcg64_seeded(&draw, DERIVE_SEED);
    mmgr_line_put(line, "  corpus: ");
    mmgr_line_decimal(line, corpus->count, 1u);
    mmgr_line_put(line, " deposits\n\n");
    derive_widths_put(line, corpus, room, &draw);
    mmgr_line_ch(line, '\n');
    const int control = derive_control_put(line, room->counts, &draw);
    if (control == 0)
    {
        mmgr_line_put(line, "\n  the positive control did not recover its planted split. It errors and writes no\n"
                            "  ruleset: a grouping found by a method that cannot find a known one means nothing.\n");
        return 1;
    }
    if ((control < 0) || !derive_families_put(line, corpus, room, &draw, write))
    {
        mmgr_line_put(line, "  the pool has no room for the rows, or the table did not write\n");
        return 1;
    }
    return 0;
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    const int write =
        (argc > 1) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                 .other = "--write", .other_cap = PLATFORM_TEXT_TO_TERMINATOR);
    ProteinCorpus codes;
    DeriveCorpus corpus = {0};
    DeriveRoom room = {0};
    int answer = 1;
    if (!protein_corpus_listed(line, &codes))
    {
        return 1;
    }
    // every step uses these cells in turn: the persistent tier
    room.whole = (double *)platform_cell_taken(
        ((unsigned long long)DERIVE_CELLS_MOST + (4ULL * DERIVE_WIDTH_PROTEINS)) * EMBED_SIZEOF(double), PROTEIN_PLACE,
        PLATFORM_TIER_PERSISTENT);
    room.counts = (unsigned int *)platform_cell_taken(2ULL * DERIVE_CELLS_MOST * EMBED_SIZEOF(unsigned int),
                                                      PROTEIN_PLACE, PLATFORM_TIER_PERSISTENT);
    if ((room.whole != EMBED_NULL) && (room.counts != EMBED_NULL) && derive_corpus(line, &codes, &corpus))
    {
        room.drawn = &room.counts[DERIVE_CELLS_MOST];
        room.live = &room.whole[DERIVE_CELLS_MOST];
        room.null = &room.live[2u * DERIVE_WIDTH_PROTEINS];
        answer = derive_steps(line, &corpus, &room, write);
    }
    else
    {
        mmgr_line_put(line, "  the pool has no room for the residues of the corpus\n");
    }
    platform_cell_released(corpus.starts, PROTEIN_PLACE);
    platform_cell_released(corpus.angles, PROTEIN_PLACE);
    platform_cell_released(room.counts, PROTEIN_PLACE);
    platform_cell_released(room.whole, PROTEIN_PLACE);
    protein_corpus_released(&codes);
    return answer;
}

// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// protein_test.c: a helix from its known terms, and the same helix through the lines of a PDB file. The model has a
// gap, a second place and two chains. Then the levels of a line and its period
#include "compute/instrument/protein_model/protein_model.h"
#include "compute/instrument/protein_shape/protein_shape.h"
#include "compute/instrument/sequence_period/sequence_period.h"
#include "compute/instrument/value_levels/value_levels.h"
#include "platform/platform.h"

#define TEST_PLACE platform_place_g_program_owner
#define TEST_RESIDUES 24u
#define TEST_ATOMS (TEST_RESIDUES * PROTEIN_BACKBONE)
#define TEST_TEXT 16384u
#define TEST_DEGREE (3.14159265358979323846 / 180.0)
#define TEST_PHI (-63.0)
#define TEST_PSI (-43.0)
#define TEST_VALUES 96u

static struct
{
    unsigned int checks;
    unsigned int failed;
} s_test;

static ProteinPoint s_helix[TEST_ATOMS];
static char s_text[TEST_TEXT];

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 22u;
}

static void test_check(int holds, const char *label)
{
    VerbaLinea *const line = platform_line_out();
    mmgr_line_put(line, holds ? "  ok   " : "  FAIL ");
    mmgr_line_put(line, label);
    mmgr_line_ch(line, '\n');
    s_test.checks += 1u;
    s_test.failed += holds ? 0u : 1u;
}

static int test_near(double value, double wanted, double most)
{
    const double apart = value - wanted;
    return (apart < most) && (apart > -most);
}

// The largest distance along an axis between two runs
static double test_apart(const ProteinPoint *one, const ProteinPoint *other, unsigned int count)
{
    double worst = 0.0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        for (unsigned int axis = 0u; axis < PROTEIN_AXES; axis += 1u)
        {
            const double apart = one[at].along[axis] - other[at].along[axis];
            worst = (apart > worst) ? apart : ((-apart > worst) ? -apart : worst);
        }
    }
    return worst;
}

// A helix of the usual lengths and angles. The torsion of a nitrogen is psi, that of an alpha carbon is the peptide
// bond, and that of a carbon is phi
static void test_helix_made(void)
{
    static const double lengths[PROTEIN_BACKBONE] = {1.33, 1.46, 1.52};
    static const double angles[PROTEIN_BACKBONE] = {116.0, 122.0, 111.0};
    static const double torsions[PROTEIN_BACKBONE] = {TEST_PSI, 180.0, TEST_PHI};
    static const ProteinPoint seed[PROTEIN_SEED] = {{{0.0, 0.0, 0.0}}, {{1.46, 0.0, 0.0}}, {{2.0, 1.42, 0.0}}};
    ProteinTerms terms[TEST_ATOMS];
    for (unsigned int at = 0u; at < TEST_ATOMS; at += 1u)
    {
        const unsigned int atom = at % PROTEIN_BACKBONE;
        terms[at] = (ProteinTerms){
            .length = lengths[atom], .angle = angles[atom] * TEST_DEGREE, .torsion = torsions[atom] * TEST_DEGREE};
    }
    protein_built(seed, terms, TEST_ATOMS, s_helix);
}

static void test_shape(void)
{
    ProteinTerms terms[TEST_ATOMS];
    ProteinPoint built[TEST_ATOMS];
    ProteinPoint moved[TEST_ATOMS];
    protein_terms(s_helix, TEST_ATOMS, terms);
    test_check(test_near(terms[30].torsion, TEST_PSI * TEST_DEGREE, 1e-12) &&
                   test_near(terms[32].torsion, TEST_PHI * TEST_DEGREE, 1e-12) &&
                   test_near(terms[30].length, 1.33, 1e-12) && test_near(terms[32].angle, 111.0 * TEST_DEGREE, 1e-12),
               "the terms of a run are those that made it");
    protein_built(s_helix, terms, TEST_ATOMS, built);
    test_check(test_apart(built, s_helix, TEST_ATOMS) < 1e-10, "the terms give the run back");
    for (unsigned int at = 0u; at < TEST_ATOMS; at += 1u)
    {
        // a quarter of a turn about one axis, and a step
        moved[at] =
            (ProteinPoint){{5.0 - s_helix[at].along[1], s_helix[at].along[0] - 7.0, s_helix[at].along[2] + 11.0}};
    }
    protein_superposed(moved, s_helix, TEST_ATOMS);
    test_check(test_apart(moved, s_helix, TEST_ATOMS) < 1e-10, "a turned run goes back onto the first");
    for (unsigned int at = 0u; at < TEST_ATOMS; at += 1u)
    {
        moved[at] = (ProteinPoint){{s_helix[at].along[0], s_helix[at].along[1], -s_helix[at].along[2]}};
    }
    protein_superposed(moved, s_helix, TEST_ATOMS);
    test_check(test_apart(moved, s_helix, TEST_ATOMS) > 1.0, "a mirror image does not");
    test_check(test_near(protein_angle_binned(-63.4 * TEST_DEGREE, 2.0), -63.0 * TEST_DEGREE, 1e-12) &&
                   test_near(protein_angle_binned(180.0 * TEST_DEGREE, 2.0), -179.0 * TEST_DEGREE, 1e-12),
               "the center of the cell of an angle");
}

// One ATOM line with its columns
static void test_atom_put(VerbaLinea *text, const char *atom, char mark, const char *residue, char chain,
                          unsigned int number, const ProteinPoint *point)
{
    mmgr_line_put(text, "ATOM      1  ");
    mmgr_line_put_columns(text, atom, 3u);
    mmgr_line_ch(text, mark);
    mmgr_line_put(text, residue);
    mmgr_line_ch(text, ' ');
    mmgr_line_ch(text, chain);
    mmgr_line_decimal_columns(text, number, 4u);
    mmgr_line_put(text, "    ");
    for (unsigned int axis = 0u; axis < PROTEIN_AXES; axis += 1u)
    {
        mmgr_line_fixed(text, point->along[axis], 3u, 8u, EMBED_FALSE);
    }
    mmgr_line_put(text, "  1.00\n");
}

// The helix as a model of two chains. Residue 5 of the first has its alpha carbon at a second place too, and residue 9
// has no nitrogen
static unsigned long long test_model_made(void)
{
    static const char *const atoms[PROTEIN_BACKBONE] = {"N", "CA", "C"};
    VerbaLinea text = mmgr_line_over(s_text, TEST_TEXT);
    mmgr_line_put(&text, "HEADER    A MODEL\nATOM      1  N\n");
    for (unsigned int at = 0u; at < TEST_ATOMS; at += 1u)
    {
        const unsigned int residue = at / PROTEIN_BACKBONE;
        const unsigned int atom = at % PROTEIN_BACKBONE;
        const char chain = (residue < 14u) ? 'A' : 'B';
        const char *const name = (residue == 11u) ? "PRO" : "ALA";
        if ((residue != 9u) || (atom != 0u))
        {
            test_atom_put(&text, atoms[atom], ((residue == 5u) && (atom == 1u)) ? 'A' : ' ', name, chain, residue,
                          &s_helix[at]);
        }
        if ((residue == 5u) && (atom == 1u))
        {
            test_atom_put(&text, atoms[atom], 'B', name, chain, residue, &s_helix[at + 6u]);
        }
    }
    mmgr_line_put(&text, "TER\n");
    return mmgr_line_finish(&text);
}

static void test_model(void)
{
    static ProteinPoint points[TEST_ATOMS + 4u];
    static ProteinPoint others[TEST_ATOMS + 4u];
    ProteinRun runs[8];
    ProteinRun other_runs[8];
    ProteinResidue residues[TEST_ATOMS + 4u];
    const unsigned long long size = test_model_made();
    ProteinRuns walk = {.points = points, .runs = runs};
    ProteinRuns pieces = {.points = others, .runs = other_runs};
    test_check((protein_atom_count(s_text, size) == TEST_ATOMS) &&
                   (protein_atoms(s_text, size, points) == TEST_ATOMS) && test_near(points[0].along[0], 0.0, 1e-12),
               "the atoms of a model, with no line that ends early");
    protein_walk(s_text, size, 1u, &walk);
    test_check((walk.run_count == 3u) && (walk.runs[0].count == 27u) && (walk.runs[1].count == 12u) &&
                   (walk.runs[2].count == 30u) && (walk.point_count == 69u),
               "a run ends on a missing atom and on a new chain");
    test_check(test_near(walk.points[16].along[0], s_helix[16].along[0], 6e-4), "the first place of an atom counts");
    protein_bonds(&walk, 1u, &pieces);
    test_check((pieces.run_count == 3u) && (pieces.point_count == 66u) && (pieces.runs[0].phase == 0u) &&
                   test_near(protein_length(&pieces.points[0]), 1.46, 2e-3) &&
                   test_near(protein_length(&pieces.points[2]), 1.33, 2e-3),
               "the bonds of the runs");
    walk.points[10].along[0] += 9.0;
    protein_bonds(&walk, 5u, &pieces);
    test_check((pieces.run_count == 4u) && (pieces.runs[0].count == 9u) && (pieces.runs[1].count == 15u) &&
                   (pieces.runs[1].phase == 2u),
               "a gap cuts a run, and the next piece knows its place in the residue");
    protein_alphas(s_text, size, 11u, &walk);
    protein_steps(&walk, &pieces);
    test_check((walk.run_count == 1u) && (walk.runs[0].count == 14u) && (pieces.point_count == 13u) &&
                   test_near(protein_length(&pieces.points[0]), 3.8, 0.1),
               "the alpha carbons of the longer chain, and their steps");
    const long long count = protein_residues(s_text, size, TEST_PLACE, residues);
    test_check((count == 19LL) && test_near(residues[2].phi, TEST_PHI, 0.2) &&
                   test_near(residues[2].psi, TEST_PSI, 0.2) && !residues[2].cis,
               "the torsions of a residue with both neighbors");
    test_check((residues[8].next[0] == 'P') && (residues[9].name[0] == 'P') && (residues[9].name[3] == '\0'),
               "the names of a residue and of the next one");
}

static void test_line(void)
{
    double values[TEST_VALUES];
    double mean = 0.0;
    double deviation = 0.0;
    double score = 0.0;
    unsigned int period = 0u;
    static const double lengths[PROTEIN_BACKBONE] = {1.46, 1.52, 1.33};
    for (unsigned int at = 0u; at < TEST_VALUES; at += 1u)
    {
        values[at] = lengths[at % PROTEIN_BACKBONE];
    }
    value_levels_spread(values, TEST_VALUES, &mean, &deviation);
    test_check(test_near(mean, 4.31 / 3.0, 1e-15) && test_near(deviation, 0.07930251502246881, 1e-15),
               "the mean and the deviation of a line");
    test_check(sequence_period(values, TEST_VALUES, SEQUENCE_PERIOD_LAGS, &period, &score) && (period == 3u) &&
                   (score > 1.4),
               "a line of three lengths has the period three");
    test_check(value_levels(values, TEST_VALUES) && (values[0] == 140.0) && (values[1] == 172.0) && (values[2] == 72.0),
               "the levels of a byte");
    for (unsigned int at = 0u; at < TEST_VALUES; at += 1u)
    {
        values[at] = 2.0;
    }
    test_check(!value_levels(values, TEST_VALUES) &&
                   !sequence_period(values, TEST_VALUES, SEQUENCE_PERIOD_LAGS, &period, &score) &&
                   !sequence_period(values, 63u, SEQUENCE_PERIOD_LAGS, &period, &score),
               "a line that does not change has no levels and no period");
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    test_helix_made();
    test_shape();
    test_model();
    test_line();
    VerbaLinea *const line = platform_line_out();
    mmgr_line_put(line, "  protein: ");
    mmgr_line_decimal(line, s_test.checks, 1u);
    mmgr_line_put(line, " checks, ");
    mmgr_line_decimal(line, s_test.failed, 1u);
    mmgr_line_put(line, " failed\n");
    return (s_test.failed == 0u) ? 0 : 1;
}

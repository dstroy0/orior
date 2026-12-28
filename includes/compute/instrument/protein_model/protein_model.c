// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// protein_model.c: the columns of an ATOM line, the walk over them, and the torsions of the residues
#include "protein_model.h"
#include "base/arith/arith.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

#include "../exact_decimal/exact_decimal.h"

// The columns of a PDB line from 0. They are the name of the atom, its alternate mark, the residue, the chain, and the
// number of the residue with its insertion mark. After those come the three coordinates of eight columns each
#define MODEL_ATOM 12u
#define MODEL_ATOM_BYTES 4u
#define MODEL_ALTERNATE 16u
#define MODEL_RESIDUE 17u
#define MODEL_RESIDUE_BYTES 3u
#define MODEL_CHAIN 21u
#define MODEL_NUMBER 22u
#define MODEL_NUMBER_BYTES 5u
#define MODEL_ALONG 30u
#define MODEL_ALONG_BYTES 8u
#define MODEL_LINE (MODEL_ALONG + (PROTEIN_AXES * MODEL_ALONG_BYTES))
#define MODEL_THOUSANDTHS 1000.0
#define MODEL_HALF_TURN 180.0
#define MODEL_PI 3.14159265358979323846

// one ATOM line with its columns in place
typedef struct
{
    const char *text;
    ProteinPoint point;
    int placed;
} ModelAtom;

// A residue as its atoms come in: the columns of its name and its number, and the atoms of the backbone in thousandths
typedef struct
{
    const char *text;
    double atoms[PROTEIN_BACKBONE][PROTEIN_AXES];
    unsigned int found;
    unsigned int order;
    unsigned int chain;
} ModelResidue;

static const char *const s_backbone[PROTEIN_BACKBONE] = {"N", "CA", "C"};

// The three coordinates of a line. 1, or 0 where one of them is no number
static int model_point(const char *line, ProteinPoint *point)
{
    int reads = 1;
    for (unsigned int axis = 0u; (axis < PROTEIN_AXES) && reads; axis += 1u)
    {
        ExactDecimal value;
        reads = exact_decimal_read(&line[MODEL_ALONG + (axis * MODEL_ALONG_BYTES)], MODEL_ALONG_BYTES, &value) ==
                EXACT_DECIMAL_READ;
        point->along[axis] = reads ? exact_decimal_value(&value) : 0.0;
    }
    return reads;
}

// The next ATOM line from `*at` on. A line that ends before its coordinates has no position. 0 at the end of the text
static int model_next(const char *text, unsigned long long size, unsigned long long *at, ModelAtom *atom)
{
    while (*at < size)
    {
        const char *const line = &text[*at];
        const unsigned long long left = size - *at;
        const char *const end =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line, .cap = (embed_word)left, .byte = '\n');
        // Explicit cast of a distance inside the text
        const unsigned long long length = (end != EMBED_NULL) ? (unsigned long long)(end - line) : left;
        *at += length + 1ULL;
        if ((length >= MODEL_LINE) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = line, .other = "ATOM", .bytes = 4u) == 0))
        {
            *atom = (ModelAtom){.text = line};
            atom->placed = model_point(line, &atom->point);
            return 1;
        }
    }
    return 0;
}

// 1 where a column of `bytes` has `wanted` and white space around it alone
static int model_column(const char *column, embed_word bytes, const char *wanted)
{
    const embed_word before =
        EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = column, .cap = bytes, .other = " ", .other_cap = 2u);
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = wanted, .cap = bytes + 1u);
    if ((before + length) > bytes)
    {
        return 0;
    }
    const embed_word after = bytes - before - length;
    return (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &column[before], .other = wanted, .bytes = length) == 0) &&
           ((after == 0u) || (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &column[before + length], .cap = after,
                                         .other = " ", .other_cap = 2u) == after));
}

// the place of an atom in the backbone, or PROTEIN_BACKBONE for another atom or the second place of one
static unsigned int model_place(const ModelAtom *atom)
{
    const char mark = atom->text[MODEL_ALTERNATE];
    unsigned int place = 0u;
    while ((place < PROTEIN_BACKBONE) && !model_column(&atom->text[MODEL_ATOM], MODEL_ATOM_BYTES, s_backbone[place]))
    {
        place += 1u;
    }
    return ((mark == ' ') || (mark == 'A')) ? place : PROTEIN_BACKBONE;
}

unsigned int protein_atom_count(const char *text, unsigned long long size)
{
    unsigned long long at = 0ULL;
    unsigned int count = 0u;
    ModelAtom atom;
    while (model_next(text, size, &at, &atom))
    {
        count += 1u;
    }
    return count;
}

unsigned int protein_atoms(const char *text, unsigned long long size, ProteinPoint *points)
{
    unsigned long long at = 0ULL;
    unsigned int count = 0u;
    ModelAtom atom;
    while (model_next(text, size, &at, &atom))
    {
        if (atom.placed)
        {
            points[count] = atom.point;
            count += 1u;
        }
    }
    return count;
}

// The end of a run. A run shorter than `least` goes, and its points with it
static void model_ended(ProteinRuns *runs, unsigned int first, unsigned int least)
{
    const unsigned int count = runs->point_count - first;
    if ((count >= least) && (count != 0u))
    {
        runs->runs[runs->run_count] = (ProteinRun){.first = first, .count = count};
        runs->run_count += 1u;
    }
    else
    {
        runs->point_count = first;
    }
}

static void model_put(ProteinRuns *runs, const ProteinPoint *point)
{
    runs->points[runs->point_count] = *point;
    runs->point_count += 1u;
}

void protein_walk(const char *text, unsigned long long size, unsigned int least, ProteinRuns *walk)
{
    unsigned long long at = 0ULL;
    unsigned int first = 0u;
    unsigned int expected = 0u;
    char chain = '\0';
    ModelAtom atom;
    walk->point_count = 0u;
    walk->run_count = 0u;
    while (model_next(text, size, &at, &atom))
    {
        const unsigned int place = model_place(&atom);
        if ((place == PROTEIN_BACKBONE) || !atom.placed)
        {
            continue;
        }
        if ((place != expected) || ((chain != '\0') && (chain != atom.text[MODEL_CHAIN])))
        {
            model_ended(walk, first, least);
            first = walk->point_count;
            expected = 0u;
        }
        chain = atom.text[MODEL_CHAIN];
        // a run starts on a nitrogen alone
        if (place == expected)
        {
            model_put(walk, &atom.point);
            expected = (expected + 1u) % PROTEIN_BACKBONE;
        }
    }
    model_ended(walk, first, least);
}

void protein_alphas(const char *text, unsigned long long size, unsigned int least, ProteinRuns *alphas)
{
    unsigned long long at = 0ULL;
    unsigned int first = 0u;
    char chain = '\0';
    ModelAtom atom;
    alphas->point_count = 0u;
    alphas->run_count = 0u;
    while (model_next(text, size, &at, &atom))
    {
        if ((model_place(&atom) != 1u) || !atom.placed)
        {
            continue;
        }
        if ((chain != '\0') && (chain != atom.text[MODEL_CHAIN]))
        {
            model_ended(alphas, first, least);
            first = alphas->point_count;
        }
        chain = atom.text[MODEL_CHAIN];
        model_put(alphas, &atom.point);
    }
    model_ended(alphas, first, least);
}

double protein_length(const ProteinPoint *step)
{
    return arith_root((step->along[0] * step->along[0]) + (step->along[1] * step->along[1]) +
                      (step->along[2] * step->along[2]));
}

static ProteinPoint model_step(const ProteinPoint *from, const ProteinPoint *to)
{
    return (ProteinPoint){
        {to->along[0] - from->along[0], to->along[1] - from->along[1], to->along[2] - from->along[2]}};
}

void protein_bonds(const ProteinRuns *walk, unsigned int least, ProteinRuns *bonds)
{
    bonds->point_count = 0u;
    bonds->run_count = 0u;
    for (unsigned int run = 0u; run < walk->run_count; run += 1u)
    {
        const ProteinPoint *const points = &walk->points[walk->runs[run].first];
        unsigned int first = bonds->point_count;
        unsigned int start = 0u;
        int cut = 0;
        for (unsigned int at = 0u; (at + 1u) < walk->runs[run].count; at += 1u)
        {
            const ProteinPoint bond = model_step(&points[at], &points[at + 1u]);
            if (protein_length(&bond) > PROTEIN_BOND_MOST)
            {
                const unsigned int runs = bonds->run_count;
                cut = 1;
                model_ended(bonds, first, least);
                bonds->runs[runs].phase = start % PROTEIN_BACKBONE;
                first = bonds->point_count;
                start = at + 1u;
            }
            else
            {
                model_put(bonds, &bond);
            }
        }
        const unsigned int runs = bonds->run_count;
        // a run with no gap stays whatever its length is
        model_ended(bonds, first, cut ? least : 0u);
        bonds->runs[runs].phase = start % PROTEIN_BACKBONE;
    }
}

void protein_steps(const ProteinRuns *alphas, ProteinRuns *steps)
{
    steps->point_count = 0u;
    steps->run_count = 0u;
    for (unsigned int run = 0u; run < alphas->run_count; run += 1u)
    {
        const ProteinPoint *const points = &alphas->points[alphas->runs[run].first];
        const unsigned int first = steps->point_count;
        for (unsigned int at = 0u; (at + 1u) < alphas->runs[run].count; at += 1u)
        {
            const ProteinPoint step = model_step(&points[at], &points[at + 1u]);
            const double length = protein_length(&step);
            if ((length >= PROTEIN_STEP_LEAST) && (length <= PROTEIN_STEP_MOST))
            {
                model_put(steps, &step);
            }
        }
        model_ended(steps, first, 0u);
    }
}

static void model_cross(const double one[PROTEIN_AXES], const double other[PROTEIN_AXES], double cross[PROTEIN_AXES])
{
    cross[0] = (one[1] * other[2]) - (one[2] * other[1]);
    cross[1] = (one[2] * other[0]) - (one[0] * other[2]);
    cross[2] = (one[0] * other[1]) - (one[1] * other[0]);
}

static double model_dot(const double one[PROTEIN_AXES], const double other[PROTEIN_AXES])
{
    return (one[0] * other[0]) + (one[1] * other[1]) + (one[2] * other[2]);
}

// The torsion of four atoms over the bond in the middle, by the sign of IUPAC. The steps are whole thousandths, and a
// double has them and the first two products in full. The last products round at 1 part in 2^53, far below the two
// degrees of the rules. `*across` is the part of the angle that is above 0 for less than a quarter of a turn
static double model_torsion(const double *a, const double *b, const double *c, const double *d, double *across)
{
    double steps[3][PROTEIN_AXES];
    double first[PROTEIN_AXES];
    double second[PROTEIN_AXES];
    double turned[PROTEIN_AXES];
    for (unsigned int axis = 0u; axis < PROTEIN_AXES; axis += 1u)
    {
        steps[0][axis] = b[axis] - a[axis];
        steps[1][axis] = c[axis] - b[axis];
        steps[2][axis] = d[axis] - c[axis];
    }
    model_cross(steps[0], steps[1], first);
    model_cross(steps[1], steps[2], second);
    model_cross(first, steps[1], turned);
    const double down = -model_dot(turned, second);
    *across = model_dot(first, second) * arith_root(model_dot(steps[1], steps[1]));
    if (down == 0.0)
    {
        return (*across < 0.0) ? MODEL_HALF_TURN : 0.0;
    }
    return arith_atan2(down, *across) * (MODEL_HALF_TURN / MODEL_PI);
}

// the order of the residues by their chain and their number, and then by the order of the file
static int model_residue_order(const void *left, const void *right)
{
    const ModelResidue *const one = (const ModelResidue *)left;
    const ModelResidue *const other = (const ModelResidue *)right;
    const embed_iword order = EMBED_CALL(memor.cmp, MemoriaCfg, .src = &one->text[MODEL_CHAIN],
                                         .other = &other->text[MODEL_CHAIN], .bytes = 1u + MODEL_NUMBER_BYTES);
    return (order != 0) ? ((order < 0) ? -1 : 1)
                        : ((one->order < other->order) ? -1 : ((one->order > other->order) ? 1 : 0));
}

// the order of the chains by their first residue, and in a chain that of the file
static int model_chain_order(const void *left, const void *right)
{
    const ModelResidue *const one = (const ModelResidue *)left;
    const ModelResidue *const other = (const ModelResidue *)right;
    if (one->chain != other->chain)
    {
        return (one->chain < other->chain) ? -1 : 1;
    }
    return (one->order < other->order) ? -1 : ((one->order > other->order) ? 1 : 0);
}

// The atoms of the backbone with one record for each, in the order of the file
static unsigned int model_backbone(const char *text, unsigned long long size, ModelResidue *records)
{
    unsigned long long at = 0ULL;
    unsigned int count = 0u;
    ModelAtom atom;
    while (model_next(text, size, &at, &atom))
    {
        const unsigned int place = model_place(&atom);
        if ((place < PROTEIN_BACKBONE) && atom.placed)
        {
            records[count] = (ModelResidue){.text = atom.text, .found = 1u << place, .order = count};
            for (unsigned int axis = 0u; axis < PROTEIN_AXES; axis += 1u)
            {
                records[count].atoms[place][axis] = arith_round_even(atom.point.along[axis] * MODEL_THOUSANDTHS);
            }
            count += 1u;
        }
    }
    return count;
}

// The atoms of one residue put together in one record, the last atom of a place in it. The answer is the count of the
// residues with a whole backbone
static unsigned int model_gathered(ModelResidue *records, unsigned int count, ModelResidue *spare)
{
    unsigned int kept = 0u;
    unsigned int whole = 0u;
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = records, .bytes = EMBED_SIZEOF(ModelResidue), .scratch = spare,
                     .count = count, .order = model_residue_order);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const ModelResidue record = records[at];
        const int same =
            (kept != 0u) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &records[kept - 1u].text[MODEL_CHAIN],
                                        .other = &record.text[MODEL_CHAIN], .bytes = 1u + MODEL_NUMBER_BYTES) == 0);
        if (!same)
        {
            records[kept] = record;
            kept += 1u;
            continue;
        }
        ModelResidue *const residue = &records[kept - 1u];
        const unsigned int place = (record.found == 1u) ? 0u : ((record.found == 2u) ? 1u : 2u);
        residue->found |= record.found;
        for (unsigned int axis = 0u; axis < PROTEIN_AXES; axis += 1u)
        {
            residue->atoms[place][axis] = record.atoms[place][axis];
        }
    }
    for (unsigned int at = 0u; at < kept; at += 1u)
    {
        if (records[at].found == ((1u << PROTEIN_BACKBONE) - 1u))
        {
            records[whole] = records[at];
            whole += 1u;
        }
    }
    return whole;
}

// the residues chain by chain, the chain with the first whole residue of the file first
static void model_chained(ModelResidue *records, unsigned int count, ModelResidue *spare)
{
    unsigned int start = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (records[at].text[MODEL_CHAIN] != records[start].text[MODEL_CHAIN])
        {
            start = at;
        }
        records[start].chain =
            (at == start) ? records[at].order
                          : ((records[at].order < records[start].chain) ? records[at].order : records[start].chain);
    }
    for (unsigned int at = 1u; at < count; at += 1u)
    {
        if (records[at].text[MODEL_CHAIN] == records[at - 1u].text[MODEL_CHAIN])
        {
            records[at].chain = records[at - 1u].chain;
        }
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = records, .bytes = EMBED_SIZEOF(ModelResidue), .scratch = spare,
                     .count = count, .order = model_chain_order);
}

// the name of a residue with no white space around it
static void model_name(const char *line, char name[PROTEIN_NAME])
{
    const char *const column = &line[MODEL_RESIDUE];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = name, .bytes = PROTEIN_NAME, .val = 0u);
    const embed_word before = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = column, .cap = MODEL_RESIDUE_BYTES,
                                         .other = " ", .other_cap = 2u);
    const embed_word length = (before == MODEL_RESIDUE_BYTES)
                                  ? 0u
                                  : EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &column[before],
                                               .cap = MODEL_RESIDUE_BYTES - before, .other = " ", .other_cap = 2u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = name, .src = &column[before], .bytes = length);
}

long long protein_residues(const char *text, unsigned long long size, unsigned int place, ProteinResidue *residues)
{
    const unsigned int room = protein_atom_count(text, size);
    if (room == 0u)
    {
        return 0LL;
    }
    // the records go back at the end of this call: the temporary tier
    ModelResidue *const records =
        (ModelResidue *)platform_cell_taken(2ULL * room * EMBED_SIZEOF(ModelResidue), place, PLATFORM_TIER_TEMPORARY);
    if (records == EMBED_NULL)
    {
        return -1LL;
    }
    unsigned int count = model_backbone(text, size, records);
    count = model_gathered(records, count, &records[room]);
    model_chained(records, count, &records[room]);
    long long found = 0LL;
    for (unsigned int at = 1u; (at + 1u) < count; at += 1u)
    {
        const ModelResidue *const before = &records[at - 1u];
        const ModelResidue *const here = &records[at];
        const ModelResidue *const after = &records[at + 1u];
        if ((before->chain == here->chain) && (here->chain == after->chain))
        {
            ProteinResidue *const residue = &residues[found];
            double across = 0.0;
            model_name(here->text, residue->name);
            model_name(after->text, residue->next);
            residue->phi = model_torsion(before->atoms[2], here->atoms[0], here->atoms[1], here->atoms[2], &across);
            residue->psi = model_torsion(here->atoms[0], here->atoms[1], here->atoms[2], after->atoms[0], &across);
            (void)model_torsion(before->atoms[1], before->atoms[2], here->atoms[0], here->atoms[1], &across);
            residue->cis = across > 0.0;
            found += 1LL;
        }
    }
    platform_cell_released(records, place);
    return found;
}

// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// molecule_formula.h: the bonds of an atom from its outer shell, and a formula as counts of atoms. A test says if those
// atoms can make one molecule.
//
// An atom has v electrons in its outer shell, and the shell closes at c. The atom is v past an empty shell and c - v
// short of a full one. It makes the smaller of the two in bonds.
//
// Atoms can make one connected molecule only where three conditions hold on their bonds. The sum of them is even, as
// each bond has two ends. No atom has more of them than all of the others together. The sum is at least two times one
// less than the count of the atoms, as fewer bonds cannot join them. All three are necessary, and a formula that meets
// them can still be no molecule that exists
#ifndef MOLECULE_FORMULA_H
#define MOLECULE_FORMULA_H
#include "compute/instrument/element_ledger/element_ledger.h"
#include "platform/platform.h"

// the formulae of the first compounds of PubChem, which fetch_pubchem_formulae.py gets
#define FORMULA_WIDE_SET "build/pubchem/formulae.csv"
// the last atom that one count of bonds reads. A d electron comes after it, and then there is no single count
#define FORMULA_LAST 18u

// the electrons of the outer shell of an atom, and where the shell closes
typedef struct
{
    unsigned int valence;
    unsigned int closure;
} FormulaShell;

FormulaShell formula_shell(unsigned int number);
unsigned int formula_bonds(const FormulaShell *shell);

typedef enum
{
    FORMULA_LEGAL,
    FORMULA_NO_ATOMS,
    FORMULA_SINGLE,
    FORMULA_ODD,
    FORMULA_OVER,
    FORMULA_FEW,
    FORMULA_ANSWERS
} FormulaAnswer;

// Atoms by their count, the sum of their bonds, and the most bonds of one of them
typedef struct
{
    unsigned int atoms;
    unsigned int bonds;
    unsigned int most;
} FormulaSum;

void formula_added(FormulaSum *sum, unsigned int atoms, unsigned int bonds);
FormulaAnswer formula_joined(const FormulaSum *sum);

// The count of each element in a formula, by its atomic number. `charged` is 1 for an ion, and `other` for a formula
// with a symbol that no element has
typedef struct
{
    unsigned int counts[ELEMENT_COUNT + 1u];
    int charged;
    int other;
} Formula;

void formula_read(const char *text, unsigned long long length, Formula *formula);

// The next formula of the wide set from `*at` on: the last field of a line, with no quotes. 0 at the end of the text
int formula_next(const char *text, unsigned long long size, unsigned long long *at, const char **field,
                 unsigned long long *length);

// how often each answer came, in the order that they came first
typedef struct
{
    unsigned int counts[FORMULA_ANSWERS];
    FormulaAnswer order[FORMULA_ANSWERS];
    unsigned int found;
} FormulaTally;

void formula_tallied(FormulaTally *tally, FormulaAnswer answer);

// the rows of a tally with the most common one first: `label`, the word for the answer in `columns`, and the count
void formula_tally_put(VerbaLinea *line, const FormulaTally *tally, const char *label,
                       const char *const words[FORMULA_ANSWERS], unsigned int columns);

// a number from the left in `columns`
void formula_number_put(VerbaLinea *line, unsigned int number, unsigned int columns);

#endif

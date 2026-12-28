// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: MOL-1-001
//
// The bonds of an atom from its outer shell, and the molecules that follow from that count.
//
//   Usage:  examples/molecules/build_molecules.sh assembly_from_atomic_properties
//
// The first shell closes at two electrons, and the later ones of the main group close at eight. The bonds of an atom
// are the smaller of its outer electrons and of the places that they leave (molecule_formula.h). No rule of chemistry
// is in this program. The count comes from the electrons of element_ledger.h.
//
// The simplest hydride of an element has as many hydrogens as the element has bonds. Oxygen has two, nitrogen three and
// carbon four. That gives water, ammonia and methane. The same count is the order of the bond between two atoms of one
// element.
//
// One number is enough for the first eighteen elements. After them an inner shell is not full, and an element can have
// more than one valence. The length, the angle and the energy of a bond are measurements, and they are not here.
#include "../molecule_formula.h"

// The atomic numbers of the hydrides with a name that everyone knows
#define ASSEMBLY_CARBON 6u
#define ASSEMBLY_NITROGEN 7u
#define ASSEMBLY_OXYGEN 8u

// each atom is on the stack, and the pool holds the lines of the output
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 20u;
}

static const char *assembly_name(unsigned int number)
{
    return (number == ASSEMBLY_CARBON)
               ? "methane"
               : ((number == ASSEMBLY_NITROGEN) ? "ammonia" : ((number == ASSEMBLY_OXYGEN) ? "water" : ""));
}

// the formula of the simplest hydride, from the left in ten columns
static void assembly_hydride_put(VerbaLinea *line, unsigned int number, unsigned int bonds)
{
    char cell[16];
    VerbaLinea words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
    if (bonds == 0u)
    {
        mmgr_line_put(&words, "none");
    }
    else if (number == 1u)
    {
        mmgr_line_put(&words, "H2");
    }
    else
    {
        mmgr_line_put(&words, element_symbol(number));
        mmgr_line_ch(&words, 'H');
        if (bonds > 1u)
        {
            mmgr_line_decimal(&words, bonds, 1u);
        }
    }
    (void)mmgr_line_finish(&words);
    mmgr_line_put_columns(line, cell, 11u);
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    mmgr_line_put(line, "\n  ASSEMBLY FROM THE OUTERMOST SHELL. The capacity is min(valence, closure - valence).\n\n"
                        "        valence  closure  capacity  hydride    known as\n");
    for (unsigned int number = 1u; number <= FORMULA_LAST; number += 1u)
    {
        const FormulaShell shell = formula_shell(number);
        const unsigned int bonds = formula_bonds(&shell);
        mmgr_line_put(line, "    ");
        mmgr_line_put_columns(line, element_symbol(number), 4u);
        formula_number_put(line, shell.valence, 9u);
        formula_number_put(line, shell.closure, 9u);
        formula_number_put(line, bonds, 10u);
        assembly_hydride_put(line, number, bonds);
        mmgr_line_put(line, assembly_name(number));
        mmgr_line_ch(line, '\n');
    }
    mmgr_line_put(line, "\n  the capacity is the vector magnitude the outermost shell carries, and it dictates how\n"
                        "  many hydrogens the simplest hydride holds. The same capacity gives the bond order of the\n"
                        "  elements that pair off as gases: H2 single, N2 triple, O2 double, F2 and Cl2 single. The\n"
                        "  duet and the octet are the shell closures the measure stage found, and the bond count is\n"
                        "  the deficit to them, an integer, read from the ledger with no tolerance.\n"
                        "  Beyond argon a d electron arrives and the valence stops being one magnitude; this stops\n"
                        "  at element ");
    mmgr_line_decimal(line, FORMULA_LAST, 1u);
    mmgr_line_put(line, " and says so.\n\n");
    return 0;
}

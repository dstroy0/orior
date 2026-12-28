// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// element_ledger.c: the table of the elements, and the order that their electrons fill
#include "element_ledger.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// The symbol of atomic number Z at Z - 1. A compare reads whole words, and the row past the last is for it
static const char s_symbols[ELEMENT_COUNT + 1u][ELEMENT_SYMBOL] = {
    "H",  "He", "Li", "Be", "B",  "C",  "N",  "O",  "F",  "Ne", "Na", "Mg", "Al", "Si", "P",  "S",  "Cl",
    "Ar", "K",  "Ca", "Sc", "Ti", "V",  "Cr", "Mn", "Fe", "Co", "Ni", "Cu", "Zn", "Ga", "Ge", "As", "Se",
    "Br", "Kr", "Rb", "Sr", "Y",  "Zr", "Nb", "Mo", "Tc", "Ru", "Rh", "Pd", "Ag", "Cd", "In", "Sn", "Sb",
    "Te", "I",  "Xe", "Cs", "Ba", "La", "Ce", "Pr", "Nd", "Pm", "Sm", "Eu", "Gd", "Tb", "Dy", "Ho", "Er",
    "Tm", "Yb", "Lu", "Hf", "Ta", "W",  "Re", "Os", "Ir", "Pt", "Au", "Hg", "Tl", "Pb", "Bi", "Po", "At",
    "Rn", "Fr", "Ra", "Ac", "Th", "Pa", "U",  "Np", "Pu", "Am", "Cm", "Bk", "Cf", "Es", "Fm", "Md", "No",
    "Lr", "Rf", "Db", "Sg", "Bh", "Hs", "Mt", "Ds", "Rg", "Cn", "Nh", "Fl", "Mc", "Lv", "Ts", "Og",
};

// the atomic numbers in the byte order of their symbols, for a binary search
static const unsigned char s_by_symbol[ELEMENT_COUNT] = {
    89u, 47u, 13u,  95u, 18u, 33u, 85u,  79u,  5u,   56u,  4u,   107u, 83u, 97u,  35u,  6u,   20u,  48u,  58u,  98u,
    17u, 96u, 112u, 27u, 24u, 55u, 29u,  105u, 110u, 66u,  68u,  99u,  63u, 9u,   26u,  114u, 100u, 87u,  31u,  64u,
    32u, 1u,  2u,   72u, 80u, 67u, 108u, 53u,  49u,  77u,  19u,  36u,  57u, 3u,   103u, 71u,  116u, 115u, 101u, 12u,
    25u, 42u, 109u, 7u,  11u, 41u, 60u,  10u,  113u, 28u,  102u, 93u,  8u,  118u, 76u,  15u,  91u,  82u,  46u,  61u,
    84u, 59u, 78u,  94u, 88u, 37u, 75u,  104u, 111u, 45u,  86u,  44u,  16u, 51u,  21u,  34u,  106u, 14u,  62u,  50u,
    38u, 73u, 65u,  43u, 52u, 90u, 22u,  81u,  69u,  117u, 92u,  23u,  74u, 54u,  39u,  70u,  30u,  40u,
};

static const char s_kinds[ELEMENT_KINDS + 1u] = "spdf";

// the principal and the azimuthal number of each subshell, in the order that they fill
static const int s_order[ELEMENT_SUBSHELLS][2] = {
    {1, 0}, {2, 0}, {2, 1}, {3, 0}, {3, 1}, {4, 0}, {3, 2}, {4, 1}, {5, 0}, {4, 2},
    {5, 1}, {6, 0}, {4, 3}, {5, 2}, {6, 1}, {7, 0}, {5, 3}, {6, 2}, {7, 1},
};

const char *element_symbol(unsigned int number)
{
    return ((number != 0u) && (number <= ELEMENT_COUNT)) ? s_symbols[number - 1u] : EMBED_NULL;
}

unsigned int element_number(const char *symbol)
{
    // The compare takes every byte of the room. The key thus has zeros past the symbol, as the table does
    char key[EMBED_SIZEOF(embed_u64)] = {0};
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = symbol, .cap = ELEMENT_SYMBOL);
    if ((length == 0u) || (length >= (ELEMENT_SYMBOL - 1u)))
    {
        return 0u;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = key, .src = symbol, .bytes = length);
    unsigned int low = 0u;
    unsigned int high = ELEMENT_COUNT;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const embed_iword order = EMBED_CALL(memor.cmp, MemoriaCfg, .src = key,
                                             .other = s_symbols[s_by_symbol[middle] - 1u], .bytes = ELEMENT_SYMBOL);
        if (order == 0)
        {
            return s_by_symbol[middle];
        }
        if (order < 0)
        {
            high = middle;
        }
        else
        {
            low = middle + 1u;
        }
    }
    return 0u;
}

char element_kind_letter(unsigned int azimuthal)
{
    return s_kinds[azimuthal];
}

unsigned int element_electrons(unsigned int number, ElementElectron electrons[ELEMENT_COUNT])
{
    const unsigned int wanted = (number <= ELEMENT_COUNT) ? number : 0u;
    unsigned int count = 0u;
    for (unsigned int at = 0u; (at < ELEMENT_SUBSHELLS) && (count < wanted); at += 1u)
    {
        const int azimuthal = s_order[at][1];
        for (int spin = 1; spin >= -1; spin -= 2)
        {
            for (int magnetic = -azimuthal; (magnetic <= azimuthal) && (count < wanted); magnetic += 1)
            {
                electrons[count] = (ElementElectron){
                    .principal = s_order[at][0], .azimuthal = azimuthal, .magnetic = magnetic, .doubled_spin = spin};
                count += 1u;
            }
        }
    }
    return count;
}

ElementSignature element_signature(unsigned int number)
{
    unsigned int before = 0u;
    for (unsigned int at = 0u; at < ELEMENT_SUBSHELLS; at += 1u)
    {
        // Explicit cast: an azimuthal number is at or above 0
        const unsigned int azimuthal = (unsigned int)s_order[at][1];
        // two electrons in each orbital
        const unsigned int room = 2u * ((2u * azimuthal) + 1u);
        if (number <= (before + room))
        {
            return (ElementSignature){.azimuthal = azimuthal, .population = number - before};
        }
        before += room;
    }
    return (ElementSignature){0};
}

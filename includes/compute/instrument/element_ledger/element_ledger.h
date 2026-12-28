// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// element_ledger.h: the elements, each with its atomic number, its symbol and the electrons of its neutral atom.
//
// The electrons fill the order of Madelung, with the lowest sum of principal and azimuthal number first. Hund's rule
// holds in a subshell: each orbital takes an electron of spin up before one takes an electron of spin down. This is the
// ideal order. A real atom can depart from it, and only a measurement shows where.
//
// Each state is four integers. The spin is twice its value, 1 and -1 for the two halves. The order ends at 7p, where
// its electrons reach 118. The symbols are those of IUPAC
#ifndef ELEMENT_LEDGER_H
#define ELEMENT_LEDGER_H
#include "embed_compiler_directives.h"

EMBED_BEGIN_DECLS

#define ELEMENT_COUNT 118u
// the subshells of the order, and the kinds of them: s, p, d and f
#define ELEMENT_SUBSHELLS 19u
#define ELEMENT_KINDS 4u
// the room for a symbol, with zeros after it
#define ELEMENT_SYMBOL 4u

typedef struct
{
    int principal;
    int azimuthal;
    int magnetic;
    int doubled_spin;
} ElementElectron;

// The kind of subshell that the last electron went into, and how many electrons that subshell has. The principal number
// is not in it. Lithium and sodium thus have the same signature
typedef struct
{
    unsigned int azimuthal;
    unsigned int population;
} ElementSignature;

// the symbol of an atomic number from 1 to ELEMENT_COUNT, or EMBED_NULL past them
const char *element_symbol(unsigned int number);

// the atomic number of a symbol, or 0 where no element has it
unsigned int element_number(const char *symbol);

// the letter of a kind of subshell below ELEMENT_KINDS
char element_kind_letter(unsigned int azimuthal);

// The electrons of the neutral atom, in the order that they fill, into `electrons`. It has room for ELEMENT_COUNT. The
// answer is their count, or 0 where no element has the number
unsigned int element_electrons(unsigned int number, ElementElectron electrons[ELEMENT_COUNT]);

// the signature of an element from 1 to ELEMENT_COUNT
ElementSignature element_signature(unsigned int number);

EMBED_END_DECLS
#endif

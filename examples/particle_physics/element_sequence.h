// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// element_sequence.h: the periodic table as one sequence of signatures, and what the examples of this folder read off
// it.
//
// A signature is a symbol here, and two symbols compare only for equality. The rate of matches at a lag is the share of
// places with the same symbol one lag above. A shuffle of the same symbols reaches one rate at every lag. That is the
// floor, and a rate above it is in the order of the symbols and not in their counts
#ifndef ELEMENT_SEQUENCE_H
#define ELEMENT_SEQUENCE_H
#include "compute/instrument/element_ledger/element_ledger.h"
#include "platform/platform.h"

// the signatures that can occur: 2 of s, 6 of p, 10 of d and 14 of f
#define ELEMENT_SIGNATURES 32u
// the longest lag of the rates, half of the sequence
#define ELEMENT_LAGS (ELEMENT_COUNT / 2u)
// the room for a cell of a report with its terminator
#define ELEMENT_CELL 64u

// a signature with the count of its elements
typedef struct
{
    ElementSignature signature;
    char text[8];
    unsigned int count;
} ElementCensusRow;

// The rate at each lag from 1 to ELEMENT_LAGS, at the index of the lag, and the floor
typedef struct
{
    double rates[ELEMENT_LAGS + 1u];
    double floor;
} ElementRates;

// The atomic numbers of the words, each a number or a symbol, into `numbers`. A word that is an option or names no
// element does not count. The answer is their count, at most `room`
unsigned int element_words(int count, char **words, unsigned int *numbers, unsigned int room);

// the signature as "(p,6)"
void element_signature_put(VerbaLinea *line, ElementSignature signature);

// a number, and a signature, each from the left in `columns`
void element_number_put(VerbaLinea *line, unsigned int number, unsigned int columns);

// The signatures with their counts over the elements, the least common first, and then in the order of their text. The
// answer is how many signatures there are
unsigned int element_census(ElementCensusRow rows[ELEMENT_SIGNATURES]);

// the place in the census of each element, in the order of the atomic numbers
void element_sequence(const ElementCensusRow *rows, unsigned int count, unsigned char symbols[ELEMENT_COUNT]);

void element_rates(const unsigned char symbols[ELEMENT_COUNT], ElementRates *rates);

#endif

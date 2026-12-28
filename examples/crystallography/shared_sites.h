// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// shared_sites.h: the sites of a deposit by their places, and the places with more than one element.
//
// Two elements at one place are a statement about incidence. No distance is in it and no tolerance. The deposit has one
// position two times, and an equality of whole numbers decides that.
//
// Only one cell counts. The deposit has a mixed site one time, and the crystal has it in every cell. Tiles of the cell
// would count the same site again
#ifndef SHARED_SITES_H
#define SHARED_SITES_H
#include "cod_cache.h"

// the most elements at one place, and the room for their names together
#define SHARED_ELEMENTS 64u
#define SHARED_TEXT 192u
// What is between two names in a key. It is below every letter, and the order of the keys is thus that of the names
#define SHARED_BETWEEN '\1'

// The sites of one deposit in fractions of its cell, their places, and the deposit. Each cell is of the program, and
// shared_released gives them back
typedef struct
{
    CrystalDeposit deposit;
    CrystalSites sites;
    unsigned int *order;
    CrystalPlace *places;
    unsigned int place_count;
} SharedSites;

// The names of the elements at some places. `first` is the number of the place where the key came first, and `count` is
// how many times it came. `entry` is the deposit of it
typedef struct
{
    char text[SHARED_TEXT];
    unsigned int first;
    unsigned int count;
    unsigned int elements;
    unsigned int entry;
} SharedKey;

// The deposit with a name. 1, or 0 where the deposit does not read, with a line for the reader where that is for room
// or for width
int shared_read(VerbaLinea *line, const char *name, SharedSites *shared);
void shared_released(SharedSites *shared);

// the different elements at a place, in the order of their names
unsigned int shared_elements(const SharedSites *shared, unsigned int place, unsigned int elements[SHARED_ELEMENTS]);

// how many of `count` places have more than one element
unsigned int shared_count(const ExactPoint *points, const unsigned int *order, const CrystalPlace *places,
                          unsigned int count);

// The key of `count` elements of a deposit. 1, or 0 where the names pass SHARED_TEXT
int shared_key(const CrystalDeposit *deposit, const unsigned int *elements, unsigned int count, SharedKey *key);

// the keys in the order of their texts, and equal ones in the order that they came. `spare` has room for each key
void shared_sorted(SharedKey *keys, unsigned int count, SharedKey *spare);

// Equal keys added together, with the most common one first. The answer is the count of the different ones
unsigned int shared_tallied(SharedKey *keys, unsigned int count, SharedKey *spare);

// The names of a key with a bar between two, at most `most` bytes of them, from the left in `columns`
void shared_key_put(VerbaLinea *line, const SharedKey *key, unsigned int most, unsigned int columns);

#endif

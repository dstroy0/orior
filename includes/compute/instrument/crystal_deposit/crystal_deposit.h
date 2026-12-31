// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// crystal_deposit.h: a published crystal as exact points, from the CIF file of its deposit.
//
// A deposit writes its numbers in decimal, and they come in here as whole numbers at one scale (exact_decimal.h). A
// position is thus the one that the deposit has, and no digit of it rounds. The published edges are at that scale too.
// A period from the points then equals an edge or it does not.
//
// The names of the columns are in the header of a loop, in any order. Each column goes by its name. A
// site that the deposit marks `dum` has no measured position, and it is not a site here. An entry with no column for
// the element gets X, which keeps a site apart from an empty place.
//
// Only a cell with right angles becomes points in angstroms. Its conversion is one product for each axis. Another cell
// needs cosines, and those have no exact decimal
#ifndef CRYSTAL_DEPOSIT_H
#define CRYSTAL_DEPOSIT_H
#include "../exact_decimal/exact_decimal.h"
#include "../exact_period/exact_period.h"

EMBED_BEGIN_DECLS

// the room for the name of an element with its terminator, and the most elements of one deposit
#define CRYSTAL_ELEMENT 32u
#define CRYSTAL_ELEMENTS 256u
// a, b, c, alpha, beta and gamma
#define CRYSTAL_PARAMETERS 6u

// a part of the text of a deposit. The text is EMBED_NULL where the deposit does not have it
typedef struct
{
    const char *text;
    unsigned int length;
} CrystalText;

// a site as the deposit writes it, with the number of its element
typedef struct
{
    CrystalText along[EXACT_PERIOD_AXES];
    CrystalText occupancy;
    unsigned int element;
} CrystalRow;

// The numbers of the elements go up in the order of their names. `text` and `rows` are cells of the owner at `place`,
// and crystal_deposit_released gives them back
typedef struct
{
    char *text;
    unsigned long long size;
    CrystalRow *rows;
    unsigned int row_count;
    char elements[CRYSTAL_ELEMENTS][CRYSTAL_ELEMENT];
    unsigned int element_count;
    unsigned int place;
} CrystalDeposit;

typedef enum
{
    CRYSTAL_NO_ROOM = -2, // the pool cannot meet a cell, or a table has no room
    CRYSTAL_WIDE = -1,    // a number passes the width of the units
    CRYSTAL_ABSENT = 0,   // no file, or nothing of this kind in it
    CRYSTAL_READ = 1
} CrystalAnswer;

// The deposit in the file at `path`. A deposit with no sites is a read one, with a row_count of 0
CrystalAnswer crystal_deposit_read(const char *path, unsigned int place, CrystalDeposit *deposit);
void crystal_deposit_released(CrystalDeposit *deposit);

// The parameters of the cell as numbers. CRYSTAL_ABSENT where one is not there or is no plain decimal
CrystalAnswer crystal_cell(const CrystalDeposit *deposit, ExactDecimal parameters[CRYSTAL_PARAMETERS]);

// 1 where each of the three angles is from 89.99 to 90.01 degrees, and both of those are right. The compare is exact
int crystal_right_angled(const ExactDecimal parameters[CRYSTAL_PARAMETERS]);

// The tests of crystal_points in their order, and the first one that a deposit does not pass. A cell with no right
// angles is a good deposit that the exact reading does not take. A deposit with no cell lacks a part
typedef enum
{
    CRYSTAL_GATE_PASSED,
    CRYSTAL_GATE_NO_CELL,
    CRYSTAL_GATE_NOT_RIGHT,
    CRYSTAL_GATE_NO_SITES,
    CRYSTAL_GATE_NOT_DECIMAL
} CrystalGate;
CrystalGate crystal_gate(const CrystalDeposit *deposit);

// The sites in fractions of the cell at `scale` places, with no edge and no angle. A site with a coordinate that is no
// plain decimal is not in them. `points` and `row_of` have room for each row, and `row_of` can be EMBED_NULL
typedef struct
{
    ExactPoint *points;
    unsigned int *row_of;
    unsigned int count;
    unsigned int skipped;
    unsigned int scale;
} CrystalSites;
CrystalAnswer crystal_sites(const CrystalDeposit *deposit, CrystalSites *sites);

// The cell in angstroms, `tiles` times along each axis. `points` has room for the rows times the cube of `tiles`. The
// scale is the most places that a product of a fraction and an edge has. CRYSTAL_ABSENT where the cell has no right
// angles, no sites, or a number that is no plain decimal. In that last case the scale is that of the numbers before it
typedef struct
{
    ExactPoint *points;
    unsigned int tiles;
    unsigned int count;
    unsigned int scale;
    long long edges[EXACT_PERIOD_AXES];
} CrystalPoints;
CrystalAnswer crystal_points(const CrystalDeposit *deposit, CrystalPoints *tiled);

// The points at one place: `count` numbers of points from `first` on in an order
typedef struct
{
    unsigned int first;
    unsigned int count;
} CrystalPlace;

// The places of `count` points, each with its points in the order that they came, and the places in the order of their
// first points. `order` and `places` have room for each point. The answer is the count of places, or 0 where the pool
// cannot meet the cells of the call
unsigned int crystal_places(const ExactPoint *points, unsigned int count, unsigned int place, unsigned int *order,
                            CrystalPlace *places);

// The different values at one place in their order, at most `room` of them into `values`. The answer is their count
unsigned int crystal_place_values(const ExactPoint *points, const unsigned int *order, const CrystalPlace *at,
                                  unsigned int *values, unsigned int room);

EMBED_END_DECLS
#endif

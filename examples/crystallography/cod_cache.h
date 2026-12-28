// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// cod_cache.h: the deposits of build/cod in the order of their names, and the parts of a report on them.
//
// The files come from the Crystallography Open Database by utils/maint/data/fetch/fetch_cod_minerals.py. Each is one
// deposit, and its name is the number that the database gave it
#ifndef COD_CACHE_H
#define COD_CACHE_H
#include "compute/instrument/crystal_deposit/crystal_deposit.h"
#include "platform/platform.h"

#define COD_FOLDER "build/cod"
#define COD_PLACE platform_place_g_program_owner
// the room for a number of a deposit with its terminator, and for a path
#define COD_NAME 32u
#define COD_PATH 64u
// the tiles along each axis of an exact reading, as one cell alone has no period to show
#define COD_TILES 4u
#define COD_AXES EXACT_PERIOD_AXES

typedef struct
{
    char name[COD_NAME];
} CodName;

// the names are a cell of the program, which cod_released gives back
typedef struct
{
    CodName *names;
    unsigned int count;
} CodCache;

extern const char *const cod_axis_names[COD_AXES];

// the bytes of the pool of these examples
#define COD_POOL (1ULL << 30u)

// The names of the deposits. 1, or 0 with a line for the reader where the folder is not there
int cod_listed(VerbaLinea *line, CodCache *cache);
void cod_released(CodCache *cache);

// The deposit with a name. A deposit that the pool has no room for gets a line, and it is then absent
CrystalAnswer cod_deposit(VerbaLinea *line, const char *name, CrystalDeposit *deposit);

// The points of a deposit at COD_TILES tiles, in a cell that the caller gives back. A deposit with numbers past the
// width gets a line
CrystalAnswer cod_points(VerbaLinea *line, const char *name, const CrystalDeposit *deposit, CrystalPoints *tiled);

// the first number of the command line, or `other` where there is none
unsigned int cod_limit(int argc, char **argv, unsigned int other);

// The units of a scale as a decimal with at most `places` places, the later ones cut and no zero at the end. It goes
// from the left in `columns`
void cod_angstroms_put(VerbaLinea *line, long long units, unsigned int scale, unsigned int places,
                       unsigned int columns);

// a number from the left in `columns`
void cod_number_put(VerbaLinea *line, unsigned long long number, unsigned int columns);

// the seconds since `started`, a value of platform_clock_ns
double cod_seconds(unsigned long long started);

#endif

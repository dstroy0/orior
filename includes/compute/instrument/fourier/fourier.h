// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// fourier.h: the discrete Fourier transform of a line of any length, and of a set with equal sides in any dimension.
//
// A length that is a power of two goes through the butterflies of Cooley and Tukey (1965). Another length goes through
// the chirp of Bluestein (1970). The chirp turns it into a convolution of a power of two
#ifndef FOURIER_H
#define FOURIER_H
#include "embed_compiler_directives.h"

EMBED_BEGIN_DECLS

typedef struct
{
    double real;
    double imaginary;
} FourierValue;

// The tables of one length, and `whole`, the power of two that the butterflies take. `row` is room for one line of a
// set. `chirp`, `kernel` and `line` are there only for a length that is no power of two. All of them are one cell of
// the owner at `place`, which fourier_released gives back
typedef struct
{
    unsigned int count;
    unsigned int whole;
    FourierValue *turns;
    FourierValue *row;
    FourierValue *chirp;
    FourierValue *kernel;
    FourierValue *line;
    unsigned int place;
} FourierPlan;

// the longest line
#define FOURIER_MOST (1u << 28u)

// The tables for lines of `count` values. 1, or 0 where the length is 0 or past the bound, or the pool cannot meet the
// cell. At 0 the plan holds no cell
int fourier_planned(unsigned int count, unsigned int place, FourierPlan *plan);
void fourier_released(FourierPlan *plan);

// The transform of the values in place: the sum of x[n] e^(-2 pi i k n / count). With 1 in `inverse` the sign of the
// power is the other one, and each value goes over the count
void fourier_line(const FourierPlan *plan, FourierValue *values, int inverse);

// the same along each of the `dims` axes of a set whose every side is the length of the plan
void fourier_set(const FourierPlan *plan, FourierValue *values, unsigned int dims, int inverse);

// The same along both sides of a plane, row after row. A row has the length of `across`, and a column has that of
// `down`
void fourier_plane(const FourierPlan *down, const FourierPlan *across, FourierValue *values, int inverse);

EMBED_END_DECLS
#endif

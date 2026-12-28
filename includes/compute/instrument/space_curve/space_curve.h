// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// space_curve.h: the cells of a set with equal sides in the order of a curve that goes through all of them.
//
// The interleaved curve takes one bit of each coordinate in turn. It jumps where it crosses the bound of a block. The
// curve of Hilbert (1891) never jumps, and each cell on it is a neighbor of the one before. Its order here is that of
// AIP Conference Proceedings 707, 381 (2004)
#ifndef SPACE_CURVE_H
#define SPACE_CURVE_H
#include "embed_compiler_directives.h"

EMBED_BEGIN_DECLS

// the most dimensions of a set, and the most bits of a place on a curve
#define SPACE_CURVE_DIMS_MOST 6u
#define SPACE_CURVE_BITS_MOST 28u

typedef enum
{
    SPACE_CURVE_INTERLEAVED,
    SPACE_CURVE_HILBERT
} SpaceCurve;

// The set of `dims` sides of `side` cells. `order` takes the place of each cell in the order of the curve. A place
// counts the last axis first. It has room for every cell
typedef struct
{
    SpaceCurve curve;
    unsigned int side;
    unsigned int dims;
    unsigned int place;
    unsigned int *order;
} SpaceCurveCfg;

// 1, or 0 where the set passes a bound above or the pool cannot meet a cell
int space_curve_ordered(const SpaceCurveCfg *args);

EMBED_END_DECLS
#endif

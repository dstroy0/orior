// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// shaped_field.h: a field with a known exponent, as an answer that is there before the measurement.
//
// Drawn noise goes to its frequencies, each one goes down by a power of its distance from the center, and the field
// comes back. Each value then goes to a whole level of a byte, as a corpus has them
#ifndef SHAPED_FIELD_H
#define SHAPED_FIELD_H
#include "../pcg64/pcg64.h"

EMBED_BEGIN_DECLS

// The most dimensions, the levels to one deviation, and the level of the mean
#define SHAPED_FIELD_DIMS_MOST 4u
#define SHAPED_FIELD_LEVELS 42.0
#define SHAPED_FIELD_MIDDLE 128.0

// A field of `dims` equal sides of `side` values whose power falls by the exponent `slope`. With 1 in `stretched`, axis
// `at` has a correlation 1 + 2 `at` times as long, and then each axis has a roughness of its own. A count of dimensions
// needs that, as equal axes are one magnitude and not many. `levels` has room for every value
typedef struct
{
    unsigned int dims;
    unsigned int side;
    double slope;
    int stretched;
    Pcg64 *draw;
    unsigned int place;
    double *levels;
} ShapedFieldCfg;

// 1, or 0 where the dimensions pass the bound, the field does not change, or the pool cannot meet a cell
int shaped_field_made(const ShapedFieldCfg *args);

EMBED_END_DECLS
#endif

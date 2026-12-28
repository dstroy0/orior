// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// value_levels.h: real numbers as the 256 levels of a byte, with the mean at the middle.
//
// A reading takes symbols, and a measured number is none. This is the step between them, and it rounds. It decides how
// small a difference the reading can see, and a report of a reading should say so
#ifndef VALUE_LEVELS_H
#define VALUE_LEVELS_H
#include "embed_compiler_directives.h"

EMBED_BEGIN_DECLS

// the levels to one deviation, the level of the mean, and the highest level
#define VALUE_LEVELS_DEVIATION 42.0
#define VALUE_LEVELS_MIDDLE 128.0
#define VALUE_LEVELS_MOST 255.0

// The mean and the deviation of the values, with the lost bits of each sum put back
void value_levels_spread(const double *values, unsigned int count, double *mean, double *deviation);

// Each value as a level, in place. 1, or 0 where the values do not change
int value_levels(double *values, unsigned int count);

EMBED_END_DECLS
#endif

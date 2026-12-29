// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// spectral_exponent.h: how fast the power of a set falls with frequency, along a line and across a volume.
//
// The power goes into bands with even steps in the logarithm of the frequency. A line through the logarithms of the
// bands gives the exponent. A curve that fills a set of n dimensions covers its volume with a length. The exponent
// along the curve is then that of the set over n
#ifndef SPECTRAL_EXPONENT_H
#define SPECTRAL_EXPONENT_H
#include "embed_compiler_directives.h"

EMBED_BEGIN_DECLS

// the lowest frequency of a band, the bounds of the bands, and the fewest bands with a line through them
#define SPECTRAL_LOW 4.0
#define SPECTRAL_BANDS 48u
#define SPECTRAL_BANDS_LEAST 8u

typedef enum
{
    SPECTRAL_NO_ROOM = -1, // the pool cannot meet a cell
    SPECTRAL_NONE = 0,     // the values do not change, or too few bands have power
    SPECTRAL_MADE = 1
} SpectralAnswer;

// The slope of the bands, as a positive number where the power falls. The quality is the part of their spread that the
// line through them explains, from 0 to 1
typedef struct
{
    double exponent;
    double quality;
} SpectralFit;

// the fit of a line of `count` values
SpectralAnswer spectral_line_fit(const double *values, unsigned int count, unsigned int place, SpectralFit *fit);

// the exponent of that fit alone
SpectralAnswer spectral_exponent_line(const double *values, unsigned int count, unsigned int place, double *exponent);

// the exponent of a set with `dims` equal sides of `side` values, against the distance from the center of frequency
SpectralAnswer spectral_exponent_set(const double *values, unsigned int side, unsigned int dims, unsigned int place,
                                     double *exponent);

// The exponent of a plane of `rows` by `columns` values, row after row, against the distance from the center of
// frequency. A line through a plane has the width of its rows as a period, and its slope is thus not that of the
// plane
SpectralAnswer spectral_exponent_plane(const double *values, unsigned int rows, unsigned int columns,
                                       unsigned int place, double *exponent);

EMBED_END_DECLS
#endif

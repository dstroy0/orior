// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// protein_record.h: the record that the archive has of an entry, and the readings of a corpus by its resolution
#ifndef PROTEIN_RECORD_H
#define PROTEIN_RECORD_H
#include "protein_files.h"

// the band of a model with no resolution in its record
#define PROTEIN_BAND_NONE (-1.0)

// The outlier rate that wwPDB published for an entry in percent, and its resolution in angstroms
typedef struct
{
    int has_rate;
    double rate;
    int has_resolution;
    double resolution;
} ProteinRecord;

// The record of a code from build/rama. 1, or 0 where it is not there
int protein_record_read(const char *code, ProteinRecord *record);

// The resolution to the nearest half of an angstrom, or PROTEIN_BAND_NONE
double protein_band(const ProteinRecord *record);

// "2.0 A" or "unknown", from the left in `columns`
void protein_band_put(VerbaLinea *line, double band, unsigned int columns);

// the order of two bands, with the one of no resolution last
int protein_band_order(double left, double right);

#endif

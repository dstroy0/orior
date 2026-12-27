// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// psd_import_internal.h: what the two files of the import of a PSD share: the import itself, and the image of a layer
#ifndef REDDO2D_PSD_IMPORT_INTERNAL_H
#define REDDO2D_PSD_IMPORT_INTERNAL_H
#include "psd_import.h"
#include "psd_layers.h"

// An image as the skeleton shows it: its size in pixels, 0 for a layer with no pixel, and its middle from the origin
typedef struct
{
    unsigned int width;
    unsigned int height;
    double x;
    double y;
} PsdPlaced;

// An import: its call, its file with the records, and what their names ask for. Then come the image of each entry of
// the set, and the origin in the pixels of the file
typedef struct
{
    const Reddo2dPsdImportCfg *args;
    PsdReadFile file;
    PsdReadLayer *layers;
    Reddo2dPsdRecord *records;
    Reddo2dPsdSet set;
    PsdPlaced *placed;
    double origin[2];
} PsdImport;

// The image `at` of the set drawn, with its trim, its scale, its turn and its padding, into `raster_out`. Its pixels
// are a cell of the owner of the import, which the caller gives back. They are NULL for an image with no pixel. Their
// colors do not carry their alpha. The size and the middle go into the import. The answer is REDDO2D_READ, or
// REDDO2D_MARKUP, REDDO2D_RANGE or REDDO2D_NO_CELL (psd_import_image.c)
unsigned int psd_image_drawn(PsdImport *import, unsigned int at, Raster *raster_out);

#endif

// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef PEAKS_H
#define PEAKS_H

#include "../../../../src/cu/engine/engine_config.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define PEAKS_ERROR (-1L)

    typedef struct
    {
        const unsigned int *device_residual;
        unsigned int depth;
        unsigned int height;
        unsigned int width;
        unsigned int limbs;
        unsigned int capacity;
        unsigned int *voxels;
        unsigned int *levels;
    } PeaksRequest;

    long peaks_find(const PeaksRequest *request);

    // The most peaks of a view. A peak is above each of its 26 neighbors, or equal to it at the lower voxel. Two peaks
    // are thus never neighbors, and each block of 2 x 2 x 2 voxels holds at max one
    unsigned long long peaks_most(unsigned int depth, unsigned int height, unsigned int width);

    // the device bytes that peaks_find takes at max for a view with a residual of `limbs` limbs
    unsigned long long peaks_bytes(unsigned int depth, unsigned int height, unsigned int width, unsigned int limbs);

#ifdef __cplusplus
}
#endif

#endif

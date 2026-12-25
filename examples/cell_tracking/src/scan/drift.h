// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef DRIFT_H
#define DRIFT_H

#include "../../../../src/cu/engine/engine_config.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define DRIFT_ERROR (-1L)

// The words of a frame's positive set, one bit a voxel. Voxel v is bit v % 64 of word v / 64. Its linear index v is
// z * height * width + y * width + x, as the engine's drift (shift_agreement) reads it
#define DRIFT_WORDS(voxels) (((unsigned long long)(voxels) + 63ULL) / 64ULL)

    typedef struct
    {
        const unsigned int *device_residual;
        unsigned int depth;
        unsigned int height;
        unsigned int width;
        unsigned int limbs;
        unsigned long long *positive;
    } DriftPositiveRequest;

    // the frame's positive set [R > 0], packed on the host into DRIFT_WORDS(voxels) words; returns how many voxels are
    // in it, or DRIFT_ERROR
    long drift_positive(const DriftPositiveRequest *request);

    // the device bytes that drift_positive keeps for a view of `voxels`
    unsigned long long drift_bytes(unsigned long long voxels);

    // gives back the cells that drift_positive keeps between calls
    void drift_release(void);

    // the drift's weights from the voxel's size: sigma = voxel_pm / gcd(voxel_pm), w = sigma * sigma on each axis.
    // Returns 1, or 0 when a size is zero or a squared sigma does not fit 32 bits, with the weights then left unwritten
    int drift_weights(const unsigned long long voxel_pm[ENGINE_AXES], unsigned int weights[ENGINE_AXES]);

#ifdef __cplusplus
}
#endif

#endif

// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef UNIT_SWEEP_H
#define UNIT_SWEEP_H

#include "../../engine_config.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define UNIT_SWEEP_ERROR (-1L)

    typedef struct
    {
        const unsigned short *device_volume;
        const unsigned int *device_planes;
        unsigned int input_bits;
        unsigned int depth;
        unsigned int height;
        unsigned int width;
        unsigned int smooth_orders[ENGINE_AXES];
        unsigned int background_orders[ENGINE_AXES];
        unsigned int limbs;
        unsigned int *device_out;
        EngineError *error;
        // the comb, as EngineResidualRequest's
        unsigned int comb[ENGINE_AXES];
        // the spaced pairs, as EngineResidualRequest's
        unsigned int smooth_spaced[ENGINE_AXES][ENGINE_SPACINGS];
        unsigned int background_spaced[ENGINE_AXES][ENGINE_SPACINGS];
    } UnitSweepRequest;

    long unit_sweep_residual(const UnitSweepRequest *request);

    // the bits that hold the residual of the request, with its sign. They are those of the input, 1 for each unit
    // order, 2 for each spaced pair, and the `bit_length(n - 1)` of a comb
    unsigned long long unit_sweep_bits(const UnitSweepRequest *request);

    // the device bytes unit_sweep_residual takes for the request: its two planes, narrow and wide, and where the request
    // gives planes, the word that counts the readings past the width. Each is a cell of the device pool as
    // platform_cell_bytes counts it
    unsigned long long unit_sweep_bytes(const UnitSweepRequest *request);

    typedef struct
    {
        const unsigned int *device_left;
        const unsigned int *device_right;
        unsigned long long lanes;
        unsigned int limbs;
        unsigned long long *disagreements;
        EngineError *error;
    } UnitSweepComparison;

    long unit_sweep_lanes_compare(const UnitSweepComparison *comparison);

    void unit_sweep_release(void);

#ifdef __cplusplus
}
#endif

#endif

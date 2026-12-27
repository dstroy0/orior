// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tower_device.h: the lift and the lower of the tower as jobs of a device. A program that reaches a device links
// one body of these calls. A program with no device links entry_no_device.c, whose jobs refuse each request.
// The bridges call them through entry_on_device, and the host's tower answers where no device does
#ifndef TOWER_DEVICE_H
#define TOWER_DEVICE_H

#include "../../base/error_frame/error_frame.h"
#include "../../file_defs/kcr/tower_format.h"

#ifdef __cplusplus
extern "C"
{
#endif

    // A lift as one job of the device. The lattice, `lanes` or `values` on the host, and the tables of the edges
    // cross in. The device lifts the lattice in cells that the job takes there. The coefficients cross out into
    // `coefficients`, a room of the lanes of the extent on the host. A value past ENGINE_COEFFICIENT_LIMIT errors, as
    // the host's lift errors on it
    typedef struct
    {
        const unsigned short *lanes;
        const int *values;
        unsigned long long extent[4];
        const TowerEdge *edges;
        unsigned int edge_count;
        int *coefficients;
        unsigned int *floors;
        EngineError *error;
    } TowerLiftJobRequest;

    long tower_lift_job(const TowerLiftJobRequest *request);

    // A lower as one job of the device. The crystal `coefficients` of the lanes of the extent and the tables of the
    // edges cross in, and `lanes` too where it is not EMBED_NULL. The job inverts each table and lowers the crystal.
    // The samples that it rebuilds cross out into `rebuilt`, and the count of those that differ from `lanes` into
    // `mismatches`. A rebuilt value outside 16 bits errors, as the host's lower errors on it
    typedef struct
    {
        const int *coefficients;
        const unsigned short *lanes;
        unsigned long long extent[4];
        const TowerEdge *edges;
        unsigned int edge_count;
        unsigned long long *mismatches;
        unsigned short *rebuilt;
        EngineError *error;
    } TowerLowerJobRequest;

    long tower_lower_job(const TowerLowerJobRequest *request);

    // The device bytes that a lift or a lower takes at max over a lattice of `lanes` values with no edges. They are the
    // crystal and the scratch as ints, and the samples that cross in or out. Where `compared` is 1, they also hold the
    // lanes that the lower compares, or the values that the lift takes in place of lanes. Each cell counts as
    // platform_cell_bytes counts it. 0 for no lanes, or for a count past 2^60
    unsigned long long tower_job_bytes(unsigned long long lanes, int compared);

#ifdef __cplusplus
}
#endif

#endif

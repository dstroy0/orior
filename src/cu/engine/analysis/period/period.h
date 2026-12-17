// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef PERIOD_H
#define PERIOD_H

#include "../../../../../includes/platform/platform.h"
#include "../../engine_config.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define PERIOD_ERROR (-1L)

    typedef struct
    {
        unsigned long long numerator;
        unsigned long long denominator;
    } PeriodMargin;

    typedef struct
    {
        unsigned long long extent;
        unsigned long long period;
        unsigned long long candidate;
        unsigned long long lags;
        unsigned long long pairs_per_lag;
        unsigned long long agreement_at_candidate;
        unsigned long long agreement_beside_candidate;
        unsigned long long agreement_at_double;
        unsigned long long agreement_beside_double;
        PeriodMargin margin;
        unsigned long long band_count;
        PeriodMargin band_bottom;
        PeriodMargin band_top;
    } PeriodAxis;

    typedef struct
    {
        unsigned int rank;
        unsigned long long voxels;
        unsigned long long collisions;
        unsigned long long draws;
        PeriodAxis axis[ENGINE_ARRAY_RANK];
    } PeriodMeasurement;

    typedef struct
    {
        const unsigned short *device_lanes;
        unsigned int rank;
        unsigned long long extent[ENGINE_ARRAY_RANK];
        unsigned long long draws;
        EngineSignum content;
        const PeriodMargin *null_top;
        unsigned long long *agreement;
        unsigned long long agreement_capacity;
        PeriodMargin *band;
        unsigned long long band_capacity;
        PeriodMeasurement *measurement;
        EngineError *error;
    } PeriodRequest;

    unsigned long long period_agreement_entries(unsigned int rank, const unsigned long long *extent);

    // The bytes of the device pool that period_read and period_draw keep after they return, for `voxels` lanes and
    // `entries` agreement counts (period_agreement_entries). That is the histogram, the agreement, and a shuffled copy
    // of the lanes. The pool grows to the max voxels and the max entries requested so far. A job over several extents
    // declares it for the max of each. The return is 0 for no voxels, or for more than `2^32 - 1`, which the calls
    // refuse with an error.
    unsigned long long period_reserve_bytes(unsigned long long voxels, unsigned long long entries);

    long period_read(const PeriodRequest *request);

    long period_draw(const PeriodRequest *request, unsigned long long draw, PeriodMargin *heights);

    int period_print(const PeriodMeasurement *measurement, VerbaLinea *out);

    // The period on the record machine, from the same request to the same measurement as period_read and period_draw.
    // The agreement of each lag is a record program, swept over the pairs that the lag reaches and summed by
    // cycle_record_sum. The counts equal those of period_read word for word.
    //
    // The null of an axis keys every voxel of each line along it, by the line hash of period of the content and the
    // draw. The call cycle_record_sort orders each line by its keys, and two sweeps gather the line through that order.
    // The code makes the programs once for each process, and they read every extent from a shared record. A lattice of
    // more than `2^31` voxels gives an error. The index of a sweep names a voxel by an output one bit wider than its
    // register, and 32 bits hold it.
    long period_record_read(const PeriodRequest *request);

    long period_record_draw(const PeriodRequest *request, unsigned long long draw, PeriodMargin *heights);

    // The bytes of the device pool that period_record_read and period_record_draw keep after they return, for
    // `voxels` lanes. That is the lanes widened to a limb, the shuffled line, and the key and place of each voxel. Then
    // the order, the places that it gathers, and the histogram. The return is 0 for no voxels, or for more than
    // `2^31`.
    unsigned long long period_record_reserve_bytes(unsigned long long voxels);

    // the programs and the pool given back
    void period_record_release(void);

#ifdef __cplusplus
}
#endif

#endif

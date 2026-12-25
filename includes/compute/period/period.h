// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// period.h: the period of each axis of one lattice, with the exact counts that decide it. The agreement of a lag is the
// count of pairs of equal lanes at that lag along the axis. A null shuffles each line along one axis, and the period is
// the smallest peak that clears the band of the null.
//
// Every program links period.c, and then one body. A program with a device links period_device.cu, and its lanes lie
// in the pool of the device. A program with no device links period_host.c, and its lanes lie in the host pool. The two
// bodies give the same counts from the same lanes and the same content
#ifndef PERIOD_H
#define PERIOD_H

#include "../../base/error_frame/error_frame.h"
#include "../../base/ingest/ingest.h"
#include "../../file_defs/krep/krep_sections.h"
#include "../../platform/platform.h"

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
        // the lanes, in the pool of the device for the device body and in the host pool for the host body
        const unsigned short *lanes;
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

    // The bytes that period_read and period_draw keep after they return, for `voxels` lanes and `entries` agreement
    // counts (period_agreement_entries). The device body keeps the histogram, the agreement and a shuffled copy of the
    // lanes in the pool of the device. The host body keeps the shuffled copy alone, in the host pool. A job over
    // several extents declares it for the max of each. The return is 0 for no voxels, or for more than `2^32 - 1`,
    // which the calls refuse with an error.
    unsigned long long period_reserve_bytes(unsigned long long voxels, unsigned long long entries);

    // The cells of period_reserve_bytes, taken once for `voxels` lanes and `entries` agreement counts. A read or a draw
    // takes them at its own counts where nothing holds them. A job over several extents calls this first, with the max
    // of each. The cells refuse a call that needs more than they contain, and the call takes nothing again. 1, or 0
    // where the pool cannot meet them or the cells contain less
    int period_reserve(unsigned long long voxels, unsigned long long entries, EngineError *error);

    // The lanes of a host array where the body reads them, for a caller that holds its lanes on the host. The host body
    // gives the array back as it is. The device body crosses it into a temporary cell of the pool of the device. The
    // lanes go into `*lanes`, for the request's `lanes`. 1, or 0 where the pool cannot meet the cell
    int period_lanes_crossed(const unsigned short *host_lanes, unsigned long long voxels, const unsigned short **lanes,
                             EngineError *error);

    // the lanes of period_lanes_crossed given back. The host body gives back nothing
    void period_lanes_released(const unsigned short *lanes);

    long period_read(const PeriodRequest *request);

    long period_draw(const PeriodRequest *request, unsigned long long draw, PeriodMargin *heights);

    int period_print(const PeriodMeasurement *measurement, VerbaLinea *out);

#ifdef __cplusplus
}
#endif

#endif

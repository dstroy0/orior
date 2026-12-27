// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// period_internal.h: what period.c and the two bodies share. The shared C holds the lattice, the selection, the null of
// an axis, the read, the draw and the printed lines. A body holds the count of a pass and the shuffle of a line, and
// the cells that it keeps. The key of a shuffle is one function, which the kernel of the device and the loop of the
// host both call. A program links one body: period_device.cu where it has a device, and period_host.c where it has none
#ifndef PERIOD_INTERNAL_H
#define PERIOD_INTERNAL_H

#include "period.h"

#include "embed_compiler_directives.h"
#include "verba_scribo/verba_linea.h"

#ifdef __cplusplus
extern "C"
{
#endif

// the status of a call of the platform: 0 for success, and 1 for a refusal
#define PERIOD_STATUS_CHECK(call_, evacaddr_, error_)                                                                  \
    engine_status_check((int)(call_), ENGINE_MODULE_PERIOD, (unsigned int)__LINE__, (const void *)(evacaddr_), (error_))

#define PERIOD_CHECK(condition_, evacaddr_, error_, type_)                                                             \
    engine_error_check((condition_), (type_), ENGINE_MODULE_PERIOD, (unsigned int)__LINE__, (const void *)(evacaddr_), \
                       (error_))

// the owner that the cells of the period count to
#define PERIOD_PLACE ((unsigned int)platform_place_g_engine_owner)

#define PERIOD_THREADS 256u

#define PERIOD_VALUES 65536u

#define PERIOD_GRID_ROWS_MAX 65535u

#define PERIOD_VOXELS_MAX 0xFFFFFFFFULL

#define PERIOD_LOW_HALF 0xFFFFFFFFULL

#define PERIOD_ROUNDS 4u

#define PERIOD_SEED_WORDS 4u

#define PERIOD_ROW_TEXT 576ULL

    EMBED_STATIC_ASSERT((PERIOD_SEED_WORDS * 8u) == ENGINE_SIGNUM_BYTES,
                        "period: the seed words must cover the content signum");

    typedef struct
    {
        unsigned int rank;
        unsigned int extent[ENGINE_ARRAY_RANK];
        unsigned int stride[ENGINE_ARRAY_RANK];
        unsigned int usable[ENGINE_ARRAY_RANK];
        unsigned int pairs[ENGINE_ARRAY_RANK];
        unsigned long long first[ENGINE_ARRAY_RANK];
        unsigned long long lag_total;
        unsigned long long voxels;
    } PeriodLattice;

    typedef struct
    {
        unsigned int keys[PERIOD_ROUNDS];
    } PeriodShuffle;

    typedef struct
    {
        unsigned long long candidate;
        unsigned long long at;
        unsigned long long beside;
        unsigned long long doubled;
        unsigned long long beside_double;
        unsigned long long height;
    } PeriodPeak;

    typedef struct
    {
        unsigned long long high;
        unsigned long long low;
    } PeriodWide;

    // One pass of the count: the lanes it reads, in the pool of its body, and the host arrays of its histogram and its
    // agreement. `columns` is the width of the grid of the device, and 1 on the host
    typedef struct
    {
        const unsigned short *lanes;
        unsigned long long voxels;
        unsigned int columns;
        unsigned int *histogram;
        unsigned long long *agreement;
        embed_word agreement_entries;
    } PeriodPass;

    EMBED_HOST_DEVICE static inline unsigned int period_round(unsigned int half, unsigned int key)
    {
        unsigned int mixed = (half ^ key) * 0x9E3779B1u;
        mixed ^= mixed >> 15u;
        mixed *= 0x85EBCA77u;
        mixed ^= mixed >> 13u;
        return mixed;
    }

    // The key of one step of the shuffle of one line. The line index narrows to two 32-bit halves, each mixed into the
    // hash separately
    EMBED_HOST_DEVICE static inline unsigned int period_line_random(const PeriodShuffle *shuffle,
                                                                    unsigned long long line, unsigned int step)
    {
        unsigned int hash = period_round((unsigned int)line ^ shuffle->keys[0], shuffle->keys[1]);
        hash = period_round(hash ^ (unsigned int)(line >> 32u), shuffle->keys[2]);
        hash = period_round(hash ^ step, shuffle->keys[3]);
        return hash;
    }

    int period_margin_compare(const void *one, const void *other);

    void period_shuffle_fill(PeriodShuffle *shuffle, const EngineSignum *content, unsigned long long counter);

    void period_strongest(const unsigned long long *same, PeriodAxis *axis);

    int period_fundamental(const unsigned long long *same, const PeriodMargin *top, PeriodAxis *axis);

    int period_lattice_fill(const PeriodRequest *request, PeriodLattice *lattice, unsigned long long *voxels);

    int period_request_valid(const PeriodRequest *request, unsigned long long entries);

    void period_axis_open(const PeriodLattice *lattice, unsigned int axis, PeriodAxis *result);

    void period_select(const unsigned long long *same, const PeriodLattice *lattice, unsigned int axis,
                       PeriodMargin *band, unsigned long long count, const PeriodMargin *given_top, PeriodAxis *result);

    // The body's part. Each body defines the four, and period.c calls them

    // the width of the grid of a pass: the resident blocks of the device, or 1 on the host. 0 where the device does not
    // answer
    unsigned int period_columns(const PeriodLattice *lattice, EngineError *error);

    // The histogram of the pass's lanes, and the agreement at entries `begin` to `end` - 1 of the lag table, the rest
    // left 0. A reading counts every axis's lags, a null only the lags of the axis it shuffled, and the histogram alone
    // counts none. The counts go into the pass's host arrays
    int period_count(const PeriodPass *pass, const PeriodLattice *lattice, unsigned long long begin,
                     unsigned long long end, EngineError *error);

    // The request's lanes copied into the body's shuffled lanes, with each line along `axis` shuffled by the keys
    int period_shuffled(const PeriodRequest *request, const PeriodLattice *lattice, const PeriodShuffle *shuffle,
                        unsigned int axis, EngineError *error);

    // the body's shuffled lanes, which period_reserve takes
    const unsigned short *period_shuffled_lanes(void);

#ifdef __cplusplus
}
#endif

// nvcc compiles each .cu as C++ in both of its passes, and period.c and period_host.c compile as C
#ifdef __cplusplus
#include "../../platform/platform_device.h"

// the histogram of the lanes on the device, which the device body and the record of the engine both launch
PLATFORM_DEVICE_KERNEL(period_histogram_kernel, const unsigned short *lanes, unsigned long long voxels,
                       unsigned int *histogram);
#endif

#endif

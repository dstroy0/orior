// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef BODY_OVERLAP_H
#define BODY_OVERLAP_H

#include "base/error_frame/error_frame.h"

#ifdef __cplusplus
extern "C"
{
#endif

#if defined(BODY_OVERLAP_BUILD_DLL) && BODY_OVERLAP_BUILD_DLL && defined(_WIN32)
#define BODY_OVERLAP_EXPORT __declspec(dllexport)
#else
#define BODY_OVERLAP_EXPORT
#endif

#define BODY_OVERLAP_ERROR (-1L)

#define BODY_OVERLAP_CAPACITY_LIMIT 0x7FFFFFFFu

#define BODY_OVERLAP_AXES 8u

    typedef struct
    {
        const unsigned int *labels_before;
        const unsigned long long *positive_before;
        const unsigned int *labels_after;
        const unsigned long long *positive_after;
        unsigned int axes;
        unsigned int extents[BODY_OVERLAP_AXES];
        int lag[BODY_OVERLAP_AXES];
        unsigned int voxels;
        unsigned int capacity;
        unsigned int *peaks_before;
        unsigned int *peaks_after;
        unsigned int *counts;
        const unsigned int *lag_peaks;
        const int *lag_steps;
        unsigned int lag_count;
        // where not EMBED_NULL, the runs that the device sweep counted. They are the stretches of voxels of each chunk
        // whose two labels stay the same, which body_overlap_run stores on the device as pairs and lengths
        unsigned long long *runs;
        // each call writes why it returns BODY_OVERLAP_ERROR here, and the caller always gives it
        EngineError *error;
    } BodyOverlapRequest;

    BODY_OVERLAP_EXPORT long body_overlap_host(const BodyOverlapRequest *args);

    BODY_OVERLAP_EXPORT long body_overlap_run(const BodyOverlapRequest *args);

    BODY_OVERLAP_EXPORT long body_overlap_run_on_device(const BodyOverlapRequest *args);

    // The device bytes that one call of body_overlap_run takes over `voxels`, with `runs` runs and `lags` lags. They
    // are the labels and sign words of both frames, the peaks and steps of the lags, and the count and offset of each
    // chunk. They are also the pairs and lengths of the runs. Each cell is on the temporary tier, and the call gives
    // it back before it returns. Each cell counts as platform_cell_bytes counts it
    BODY_OVERLAP_EXPORT unsigned long long body_overlap_bytes(unsigned long long voxels, unsigned long long runs,
                                                              unsigned long long lags);

#ifdef __cplusplus
}
#endif

#endif

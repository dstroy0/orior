// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef HEAVIEST_MATCHING_H
#define HEAVIEST_MATCHING_H

#include "base/error_frame/error_frame.h"

#ifdef __cplusplus
extern "C"
{
#endif

#if defined(HEAVIEST_MATCHING_BUILD_DLL) && HEAVIEST_MATCHING_BUILD_DLL && defined(_WIN32)
#define HEAVIEST_MATCHING_EXPORT __declspec(dllexport)
#else
#define HEAVIEST_MATCHING_EXPORT
#endif

#define HEAVIEST_MATCHING_ERROR (-1L)

    typedef struct
    {
        const unsigned int *before;
        const unsigned int *after;
        const unsigned int *counts;
        unsigned int pairs;
        unsigned int before_count;
        unsigned int after_count;
        unsigned char *chosen;
        // the call writes why it returns HEAVIEST_MATCHING_ERROR here, and the caller always gives it
        EngineError *error;
    } HeaviestMatchingRequest;

    HEAVIEST_MATCHING_EXPORT long heaviest_matching_run(const HeaviestMatchingRequest *args);

#ifdef __cplusplus
}
#endif

#endif

// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef ENTROPY_HISTORY_H
#define ENTROPY_HISTORY_H

#include "../../../base/error_frame/error_frame.h"
#include "../../../file_defs/krep/krep_sections.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define ENTROPY_HISTORY_ERROR (-1L)

    long entropy_history_windows(const unsigned long long extent[4], EngineError *error);

    typedef struct
    {
        const unsigned short *volume;
        unsigned long long extent[4];
        EngineSignum sample;
        EngineHistory *history;
        // the owner of the device cells that the device body takes and gives back. The host body takes none
        unsigned int place;
        EngineError *error;
    } EntropyHistoryProjectRequest;

    long entropy_history_project(const EntropyHistoryProjectRequest *request, unsigned long long *broken);

    // The device bytes that entropy_history_project takes for a lattice of `extent`. They are the lanes, the history,
    // the count of the breaks and the cloud, each a temporary cell as platform_cell_bytes counts it. 0 where
    // entropy_history_windows refuses the extent
    unsigned long long entropy_history_project_bytes(const unsigned long long extent[4]);

    void entropy_history_report(const EngineHistory *history);

#ifdef __cplusplus
}
#endif

#endif

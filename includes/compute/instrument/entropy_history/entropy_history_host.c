// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// entropy_history_host.c: the body of entropy_history_project on a host with no device, for arto. It counts each voxel
// with entropy_history_voxel, the function that the kernel of the device calls. The products of the densities add in
// the order of the voxels, and an integer sum has no order. The history and the cloud thus equal those of the device
#include "entropy_history_internal.h"
#include "memoria_operor/memoria_operor.h"

long entropy_history_project(const EntropyHistoryProjectRequest *request, unsigned long long *broken)
{
    const long counted = entropy_history_begun(request, broken);
    if (counted == ENTROPY_HISTORY_ERROR)
    {
        return ENTROPY_HISTORY_ERROR;
    }
    EngineHistory *const history = request->history;
    const unsigned long long windows = (unsigned long long)counted;
    const unsigned long long frames = request->extent[0];
    const unsigned long long voxels = request->extent[1] * request->extent[2] * request->extent[3];
    // the cloud sums from 0, as the cell of the device starts at 0; each voxel writes all of its windows of the history
    EMBED_CALL(memor.set, MemoriaCfg, .dst = history->cloud,
               .bytes = (embed_word)(windows * windows * EMBED_SIZEOF(unsigned long long)), .val = 0u);
    unsigned long long breaks = 0ULL;
    for (unsigned long long voxel = 0ULL; voxel < voxels; voxel += 1ULL)
    {
        unsigned int density[ENGINE_HISTORY_WINDOWS_MAX];
        breaks += (entropy_history_voxel(request->volume, frames, voxels, voxel, history->history, density) != 0u)
                      ? 0ULL
                      : 1ULL;
        for (unsigned long long one = 0ULL; one < windows; one += 1ULL)
        {
            for (unsigned long long other = one; other < windows; other += 1ULL)
            {
                history->cloud[(embed_word)((one * windows) + other)] +=
                    (unsigned long long)density[one] * density[other];
            }
        }
    }
    *broken = breaks;
    return entropy_history_ended(request, windows, 1, breaks);
}

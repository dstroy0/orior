// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// entropy_history_internal.h: what the two bodies of entropy_history_project share. The count of one voxel is one
// function, which the kernel of the device and the loop of the host both call. The check of a request and the close of
// a projection are each one function of entropy_history.c. A program links one body: entropy_history_device.cu where it
// has a device, and entropy_history_host.c where it has none
#ifndef ENTROPY_HISTORY_INTERNAL_H
#define ENTROPY_HISTORY_INTERNAL_H

#include "entropy_history.h"

// the status of a call of the platform: 0 for success, and 1 for a refusal
#define ENTROPY_HISTORY_STATUS_CHECK(call_, evacaddr_, error_)                                                         \
    engine_status_check((int)(call_), ENGINE_MODULE_ENTROPY_HISTORY, (unsigned int)__LINE__,                           \
                        (const void *)(evacaddr_), (error_))

#define ENTROPY_HISTORY_CHECK(condition_, evacaddr_, error_, type_)                                                    \
    engine_error_check((condition_), (type_), ENGINE_MODULE_ENTROPY_HISTORY, (unsigned int)__LINE__,                   \
                       (const void *)(evacaddr_), (error_))

EMBED_STATIC_ASSERT(ENGINE_HISTORY_WINDOW <= 15u, "entropy_history: a window's count must fit a nibble");
EMBED_STATIC_ASSERT((ENGINE_HISTORY_BITS * 4u) == 64u, "entropy_history: a window's counts must fill one 64 bit word");

// the largest density of a window: every bit flips at each of its transitions
#define ENTROPY_HISTORY_DENSITY_MAX ((unsigned long long)ENGINE_HISTORY_WINDOW * 65535ULL)

#ifdef __cplusplus
extern "C"
{
#endif

    // The windows of the request's extent, after a check of the request. ENTROPY_HISTORY_ERROR where the request has
    // no history, no volume or no `broken`, or where entropy_history_windows refuses the extent
    long entropy_history_begun(const EntropyHistoryProjectRequest *request, unsigned long long *broken);

    // The close of a projection whose counts sit in the request's history. 0, or ENTROPY_HISTORY_ERROR where `ok` is 0
    // or a voxel broke its parity. At 0, the cloud holds each pair twice. The history then holds its extent, its
    // windows, its sample and the CRC of its words and of its cloud
    long entropy_history_ended(const EntropyHistoryProjectRequest *request, unsigned long long windows, int ok,
                               unsigned long long broken);

#ifdef __cplusplus
}
#endif

// The history of one voxel of `voxels` over `frames` frames of `lanes`. Each window of ENGINE_HISTORY_WINDOW
// transitions gets a word at history[window * voxels + voxel], the count of the flips of each bit in its nibble. The
// density of the window goes into `density`: the sum of those counts, each shifted by its bit. The last window holds
// the transitions that remain. The answer is 1 where the flips of each bit keep parity with the bit's net change over
// the frames
EMBED_HOST_DEVICE EMBED_INLINE unsigned int entropy_history_voxel(const unsigned short *lanes,
                                                                  unsigned long long frames, unsigned long long voxels,
                                                                  unsigned long long voxel, unsigned long long *history,
                                                                  unsigned int *density)
{
    unsigned int counts[ENGINE_HISTORY_BITS];
    unsigned int totals[ENGINE_HISTORY_BITS];
    EMBED_UNROLL(ENGINE_HISTORY_BITS)
    for (unsigned int bit = 0u; bit < ENGINE_HISTORY_BITS; bit += 1u)
    {
        counts[bit] = 0u;
        totals[bit] = 0u;
    }
    const unsigned int first = lanes[voxel];
    unsigned int before = first;
    unsigned long long window = 0ULL;
    unsigned int in_window = 0u;
    for (unsigned long long frame = 1ULL; frame < frames; frame += 1ULL)
    {
        const unsigned int now = lanes[(frame * voxels) + voxel];
        const unsigned int flipped = now ^ before;
        before = now;
        EMBED_UNROLL(ENGINE_HISTORY_BITS)
        for (unsigned int bit = 0u; bit < ENGINE_HISTORY_BITS; bit += 1u)
        {
            counts[bit] += (flipped >> bit) & 1u;
            totals[bit] += (flipped >> bit) & 1u;
        }
        in_window += 1u;
        if ((in_window == ENGINE_HISTORY_WINDOW) || (frame == (frames - 1ULL)))
        {
            unsigned long long packed = 0ULL;
            unsigned int changed = 0u;
            EMBED_UNROLL(ENGINE_HISTORY_BITS)
            for (unsigned int bit = 0u; bit < ENGINE_HISTORY_BITS; bit += 1u)
            {
                packed |= (unsigned long long)counts[bit] << (4u * bit);
                changed += counts[bit] << bit;
                counts[bit] = 0u;
            }
            history[(window * voxels) + voxel] = packed;
            density[window] = changed;
            window += 1ULL;
            in_window = 0u;
        }
    }
    const unsigned int net = first ^ before;
    unsigned int parity_ok = 1u;
    EMBED_UNROLL(ENGINE_HISTORY_BITS)
    for (unsigned int bit = 0u; bit < ENGINE_HISTORY_BITS; bit += 1u)
    {
        parity_ok &= (unsigned int)((totals[bit] & 1u) == ((net >> bit) & 1u));
    }
    return parity_ok;
}

#endif

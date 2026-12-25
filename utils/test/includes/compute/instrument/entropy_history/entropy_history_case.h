// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// entropy_history_case.h: the case of both tests of the entropy history. It draws a seeded volume, and it counts
// the history and the cloud of the volume on the host flip by flip. The test of each body holds the body to that
// count
#ifndef ENTROPY_HISTORY_CASE_H
#define ENTROPY_HISTORY_CASE_H
#include "../../../../../../includes/compute/instrument/entropy_history/entropy_history.h"

// the extent of the volume: its frames, depth, height and width, and its voxels and values
#define ENTROPY_TEST_FRAMES 40ULL
#define ENTROPY_TEST_DEPTH 6ULL
#define ENTROPY_TEST_HEIGHT 16ULL
#define ENTROPY_TEST_WIDTH 20ULL
#define ENTROPY_TEST_VOXELS (ENTROPY_TEST_DEPTH * ENTROPY_TEST_HEIGHT * ENTROPY_TEST_WIDTH)
#define ENTROPY_TEST_VALUES (ENTROPY_TEST_FRAMES * ENTROPY_TEST_VOXELS)

// the windows of the volume: each holds ENGINE_HISTORY_WINDOW transitions, and the last holds the rest
#define ENTROPY_TEST_WINDOWS (((ENTROPY_TEST_FRAMES - 1ULL) + ENGINE_HISTORY_WINDOW - 1ULL) / ENGINE_HISTORY_WINDOW)

// the seeded words that the volume draws from
static unsigned int s_seed = 0x3C6EF372u;

static unsigned int entropy_test_drawn(void)
{
    s_seed ^= s_seed << 13u;
    s_seed ^= s_seed >> 17u;
    s_seed ^= s_seed << 5u;
    return s_seed;
}

// the volume, and the history and the cloud of the device and of the host
typedef struct
{
    unsigned short volume[ENTROPY_TEST_VALUES];
    unsigned long long history[2u][ENTROPY_TEST_WINDOWS * ENTROPY_TEST_VOXELS];
    unsigned long long cloud[2u][ENTROPY_TEST_WINDOWS * ENTROPY_TEST_WINDOWS];
} EntropyTestCase;

// Each voxel starts at a seeded level. Each frame flips a seeded set of its low bits, more of them in some voxels than
// in others. Now and then a frame also flips one of its high bits
static void entropy_test_drawn_volume(EntropyTestCase *one)
{
    for (unsigned long long voxel = 0ULL; voxel < ENTROPY_TEST_VOXELS; voxel++)
    {
        // Explicit cast takes a draw below 2^16 as an unsigned short
        unsigned short value = (unsigned short)(entropy_test_drawn() & 0xFFFFu);
        const unsigned int low_bits = 1u + (entropy_test_drawn() % 6u);
        for (unsigned long long frame = 0ULL; frame < ENTROPY_TEST_FRAMES; frame++)
        {
            one->volume[(frame * ENTROPY_TEST_VOXELS) + voxel] = value;
            const unsigned int flips = entropy_test_drawn() & ((1u << low_bits) - 1u);
            const unsigned int high =
                ((entropy_test_drawn() % 8u) == 0u) ? (1u << (8u + (entropy_test_drawn() % 8u))) : 0u;
            // Explicit cast takes the flips, below 2^16, as an unsigned short
            value = (unsigned short)(value ^ (unsigned short)(flips | high));
        }
    }
}

// The history and the cloud on the host. Each window counts the flips of each bit over its transitions, a nibble a
// bit. The density of a window is the sum of its counts, each shifted by its bit. The cloud sums the products of the
// densities of each pair of windows, and holds each pair twice
static void entropy_test_counted(EntropyTestCase *one)
{
    unsigned long long *const history = one->history[1];
    unsigned long long *const cloud = one->cloud[1];
    for (unsigned long long voxel = 0ULL; voxel < ENTROPY_TEST_VOXELS; voxel++)
    {
        unsigned long long density[ENTROPY_TEST_WINDOWS];
        for (unsigned long long window = 0ULL; window < ENTROPY_TEST_WINDOWS; window++)
        {
            const unsigned long long first = (window * ENGINE_HISTORY_WINDOW) + 1ULL;
            const unsigned long long end = ((first + ENGINE_HISTORY_WINDOW) < ENTROPY_TEST_FRAMES)
                                               ? (first + ENGINE_HISTORY_WINDOW)
                                               : ENTROPY_TEST_FRAMES;
            unsigned long long packed = 0ULL;
            density[window] = 0ULL;
            for (unsigned int bit = 0u; bit < ENGINE_HISTORY_BITS; bit++)
            {
                unsigned long long count = 0ULL;
                for (unsigned long long frame = first; frame < end; frame++)
                {
                    const unsigned int flipped =
                        (unsigned int)one->volume[(frame * ENTROPY_TEST_VOXELS) + voxel] ^
                        (unsigned int)one->volume[((frame - 1ULL) * ENTROPY_TEST_VOXELS) + voxel];
                    count += (flipped >> bit) & 1u;
                }
                packed |= count << (4u * bit);
                density[window] += count << bit;
            }
            history[(window * ENTROPY_TEST_VOXELS) + voxel] = packed;
        }
        for (unsigned long long left = 0ULL; left < ENTROPY_TEST_WINDOWS; left++)
        {
            for (unsigned long long right = left; right < ENTROPY_TEST_WINDOWS; right++)
            {
                cloud[(left * ENTROPY_TEST_WINDOWS) + right] += density[left] * density[right];
            }
        }
    }
    for (unsigned long long left = 0ULL; left < ENTROPY_TEST_WINDOWS; left++)
    {
        for (unsigned long long right = 0ULL; right < left; right++)
        {
            cloud[(left * ENTROPY_TEST_WINDOWS) + right] = cloud[(right * ENTROPY_TEST_WINDOWS) + left];
        }
    }
}

#endif

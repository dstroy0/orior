// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// floor_track_scan.cu: range, query, bodies, the scan and the gate
#include "../../../../../../includes/platform/platform_device.h"
#include "floor_track_internal.h"
#include "memoria_operor/memoria_operor.h"

// the positions of one plane word whose value lies in `[low, high]`, from the top bit down by ands and ors alone. A
// value stays equal to a bound while its bits agree. It leaves above the low bound, or below the high one, at the
// first bit where it differs the right way. The call reads only for the wanted positions. The word stops after every
// one of them left the range or left both bounds. The call leaves the bits of the others for the mask of the caller to
// clear.
#if defined(__CUDACC__)
static __device__ unsigned int track_range(const unsigned int *planes, unsigned long long word, unsigned int low,
                                           unsigned int high, unsigned int wanted, unsigned int *taken)
{
    unsigned int above = 0u;
    unsigned int below = 0u;
    unsigned int low_equal = 0xFFFFFFFFu;
    unsigned int high_equal = 0xFFFFFFFFu;
    unsigned int open = wanted;
    for (unsigned int bit = TRACK_BITS; (bit > 0u) && (open != 0u); bit -= 1u)
    {
        const unsigned int plane = planes[((unsigned long long)(bit - 1u) * TRACK_WORDS) + word];
        *taken += 1u;
        if (((low >> (bit - 1u)) & 1u) != 0u)
        {
            low_equal &= plane;
        }
        else
        {
            above |= low_equal & plane;
            low_equal &= ~plane;
        }
        if (((high >> (bit - 1u)) & 1u) != 0u)
        {
            below |= high_equal & ~plane;
            high_equal &= plane;
        }
        else
        {
            high_equal &= ~plane;
        }
        // a position is out after it falls below the low bound or rises above the high one
        const unsigned int out = ~(above | low_equal) | ~(below | high_equal);
        open = wanted & ~out & (low_equal | high_equal);
    }
    return (above | low_equal) & (below | high_equal);
}
#endif

// one query, one block, one word for each thread. The kernel finds the positions p where every patch cell c lies inside
// floor 2. Its value at `p + c` must also be inside the range of c. The center goes first, and a word stops after no
// candidate remains.
PLATFORM_DEVICE_KERNEL(track_query_kernel, const unsigned int *planes, const TrackQuery *queries,
                       unsigned int *candidates, unsigned int *reads)
#if defined(__CUDACC__)
{
    const TrackQuery *const query = &queries[blockIdx.x];
    const unsigned long long word = threadIdx.x;
    const unsigned int *const frame_planes = &planes[(unsigned long long)query->frame * TRACK_BITS * TRACK_WORDS];
    const long long side = (long long)TRACK_FLOOR_SIDE;
    unsigned int candidate = 0xFFFFFFFFu;
    unsigned int taken = 0u;
    for (unsigned int cell = 0u; (cell < query->count) && (candidate != 0u); cell += 1u)
    {
        const int *const step = query->step[cell];
        unsigned int inside = 0u;
        for (unsigned int bit = 0u; bit < TRACK_WORD_BITS; bit += 1u)
        {
            // a position on floor 2 is below 2^12, and a step is at max one cell each way
            const long long position = (long long)((word * TRACK_WORD_BITS) + bit);
            const long long x = (position % side) + step[2];
            const long long y = ((position / side) % side) + step[1];
            const long long z = (position / (side * side)) + step[0];
            const int ok = (x >= 0LL) && (x < side) && (y >= 0LL) && (y < side) && (z >= 0LL) && (z < side);
            inside |= ((ok != 0) ? 1u : 0u) << bit;
        }
        candidate &= inside;
        if (candidate != 0u)
        {
            // position p reads `p + c`: the first position of the word moved by c, split into a word and a bit,
            // floored. The first position is below `2^12`, and the call takes a source word as unsigned only after
            // it finds it inside
            const long long first = (long long)(word * TRACK_WORD_BITS) + ((long long)step[0] * side * side) +
                                    ((long long)step[1] * side) + (long long)step[2];
            const long long source = (first >= 0LL) ? (first / 32LL) : -(((-first) + 31LL) / 32LL);
            // the remainder of a floored division by 32 lies in [0, 32)
            const unsigned int shift = (unsigned int)(first - (source * 32LL));
            const long long words = (long long)TRACK_WORDS;
            // candidate bit b reads bit b + shift of the source word, or bit b + shift - 32 of the word after it
            const unsigned int lower_wanted = candidate << shift;
            const unsigned int upper_wanted = (shift != 0u) ? (candidate >> (32u - shift)) : 0u;
            const unsigned int lower = ((source >= 0LL) && (source < words) && (lower_wanted != 0u))
                                           ? track_range(frame_planes, (unsigned long long)source, query->low[cell],
                                                         query->high[cell], lower_wanted, &taken)
                                           : 0u;
            unsigned int upper = 0u;
            if ((upper_wanted != 0u) && ((source + 1LL) >= 0LL) && ((source + 1LL) < words))
            {
                upper = track_range(frame_planes, (unsigned long long)(source + 1LL), query->low[cell],
                                    query->high[cell], upper_wanted, &taken);
            }
            candidate &= (shift == 0u) ? lower : ((lower >> shift) | (upper << (32u - shift)));
        }
    }
    candidates[((unsigned long long)blockIdx.x * TRACK_WORDS) + word] = candidate;
    reads[((unsigned long long)blockIdx.x * TRACK_WORDS) + word] = taken;
}
#endif

// a body's floor-2 cell at a frame: its center's cell along each axis, as a position on floor 2
unsigned long long track_body_cell(const SimBody *body, unsigned long long frame)
{
    unsigned long long cell[SIM_AXES];
    for (unsigned int axis = 0u; axis < SIM_AXES; axis += 1u)
    {
        // a body here stays inside the view. Its center is non-negative
        cell[axis] = (unsigned long long)(sim_body_at(body, frame, axis) / TRACK_CELL);
    }
    return (((cell[0] * TRACK_FLOOR_SIDE) + cell[1]) * TRACK_FLOOR_SIDE) + cell[2];
}

// the control's bodies: all move by one floor-2 cell a frame along y and x, and none nears an edge in any frame
void track_control_bodies(SimBody *body, unsigned long long frames)
{
    SimDraws draws;
    draws.key = TRACK_KEY ^ TRACK_CONTROL_PURPOSE;
    draws.counter = 0ULL;
    for (unsigned int index = 0u; index < TRACK_CONTROL_BODIES; index += 1u)
    {
        SimBody *const one = &body[index];
        // each draw is a few tens of voxels, far inside a long long
        one->center[0] = (long long)sim_draws_between(&draws, 14ULL, 50ULL);
        one->center[1] = (long long)sim_draws_between(&draws, 20ULL, 36ULL);
        one->center[2] = (long long)sim_draws_between(&draws, 20ULL, 36ULL);
        one->velocity[0] = 0LL;
        one->velocity[1] = TRACK_CELL;
        one->velocity[2] = TRACK_CELL;
        one->range[0] = (long long)sim_draws_between(&draws, 2ULL, 3ULL);
        one->range[1] = (long long)sim_draws_between(&draws, 4ULL, 7ULL);
        one->range[2] = (long long)sim_draws_between(&draws, 4ULL, 7ULL);
        one->brightness = sim_draws_between(&draws, 150ULL, 400ULL);
        one->born = 0ULL;
        one->ended = frames;
        one->parent = -1LL;
    }
}

// the host's scan of one query: every position whose patch lies inside floor 2 with every value in range
void track_scan(const TrackQuery *query, const unsigned short *floor_values, unsigned int *expected)
{
    const long long side = (long long)TRACK_FLOOR_SIDE;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = expected, .bytes = (embed_word)TRACK_WORDS * EMBED_SIZEOF(unsigned int),
               .val = 0);
    for (long long position = 0LL; position < (long long)TRACK_FLOOR_VALUES; position += 1LL)
    {
        int ok = 1;
        for (unsigned int cell = 0u; ok && (cell < query->count); cell += 1u)
        {
            const long long x = (position % side) + query->step[cell][2];
            const long long y = ((position / side) % side) + query->step[cell][1];
            const long long z = (position / (side * side)) + query->step[cell][0];
            ok = (x >= 0LL) && (x < side) && (y >= 0LL) && (y < side) && (z >= 0LL) && (z < side);
            if (ok)
            {
                const unsigned int value = floor_values[(((z * side) + y) * side) + x];
                ok = (value >= query->low[cell]) && (value <= query->high[cell]);
            }
        }
        if (ok)
        {
            expected[position / (long long)TRACK_WORD_BITS] |= 1u << (position % (long long)TRACK_WORD_BITS);
        }
    }
}

// the positions within one cell of `from` along every axis, the gate a body moving under a cell a frame stays within
int track_gated(unsigned long long from, unsigned long long position)
{
    const long long side = (long long)TRACK_FLOOR_SIDE;
    // both positions are below 2^12
    const long long a = (long long)from;
    const long long b = (long long)position;
    const long long dz = (a / (side * side)) - (b / (side * side));
    const long long dy = ((a / side) % side) - ((b / side) % side);
    const long long dx = (a % side) - (b % side);
    return (dz >= -1LL) && (dz <= 1LL) && (dy >= -1LL) && (dy <= 1LL) && (dx >= -1LL) && (dx <= 1LL);
}

// the step of a body is clear when, in both frames, no other body reaches the samples that its 27 cells read. Those
// cells must also sit where every lift formula along y and x is the interior one. The z pass acts on each column
// alone. A shift along y and x carries it whole, edges and all. A clear step of whole cells translates floor 2
// exactly.
int track_clear(const SimScene *scene, unsigned int index, unsigned long long frame, unsigned long long stride,
                unsigned long long from, unsigned long long truth)
{
    const long long side = (long long)TRACK_FLOOR_SIDE;
    const unsigned long long ends[2] = {frame, frame + stride};
    const unsigned long long cells[2] = {from, truth};
    int clear = 1;
    for (unsigned int end = 0u; clear && (end < 2u); end += 1u)
    {
        // a position on floor 2 is below 2^12
        const long long place = (long long)cells[end];
        const long long cell[SIM_AXES] = {place / (side * side), (place / side) % side, place % side};
        for (unsigned int axis = 1u; axis < SIM_AXES; axis += 1u)
        {
            clear = clear && (cell[axis] >= TRACK_CLEAR_FIRST) && (cell[axis] <= TRACK_CLEAR_LAST);
        }
        for (unsigned int other = 0u; clear && (other < scene->bodies); other += 1u)
        {
            const SimBody *const body = &scene->body[other];
            int meets = (other != index);
            for (unsigned int axis = 0u; axis < SIM_AXES; axis += 1u)
            {
                const long long center = sim_body_at(body, ends[end], axis);
                const long long low = (TRACK_CELL * (cell[axis] - 1LL)) - TRACK_SUPPORT;
                const long long high = (TRACK_CELL * (cell[axis] + 1LL)) + TRACK_SUPPORT;
                meets = meets && ((center + body->range[axis]) >= low) && ((center - body->range[axis]) <= high);
            }
            clear = clear && (meets == 0);
        }
    }
    return clear;
}

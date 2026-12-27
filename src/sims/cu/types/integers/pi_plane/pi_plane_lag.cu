// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pi_plane_lag.cu: lag, spread and depth
#include "../../../../../../includes/platform/platform_device.h"
#include "memoria_operor/memoria_operor.h"
#include "pi_plane_internal.h"

// the longest run of equal bits along the progressions of difference lag, one thread a lag, the bits in shared memory
PLATFORM_DEVICE_KERNEL(plane_lag_kernel, const unsigned char *bits, unsigned int count, unsigned int *longest)
#if defined(__CUDACC__)
{
    extern __shared__ unsigned char plane_shared[];
    for (unsigned int index = threadIdx.x; index < count; index += blockDim.x)
    {
        plane_shared[index] = bits[index];
    }
    __syncthreads();
    const unsigned int lag = (blockIdx.x * blockDim.x) + threadIdx.x + 1u;
    if (lag >= count)
    {
        return;
    }
    unsigned int best = 1u;
    for (unsigned int residue = 0u; residue < lag; residue += 1u)
    {
        unsigned int run = 1u;
        for (unsigned int place = residue + lag; place < count; place += lag)
        {
            run = (plane_shared[place] == plane_shared[place - lag]) ? (run + 1u) : 1u;
            best = (run > best) ? run : best;
        }
    }
    longest[lag] = best;
}
#endif

void plane_lag_host(const unsigned char *bits, unsigned int count, unsigned int *longest)
{
    longest[0] = 0u;
    for (unsigned int lag = 1u; lag < count; lag += 1u)
    {
        unsigned int best = 1u;
        for (unsigned int residue = 0u; residue < lag; residue += 1u)
        {
            unsigned int run = 1u;
            for (unsigned int place = residue + lag; place < count; place += lag)
            {
                run = (bits[place] == bits[place - lag]) ? (run + 1u) : 1u;
                best = (run > best) ? run : best;
            }
        }
        longest[lag] = best;
    }
}

int plane_lag_device(SimResults *results, const unsigned char *bits, unsigned int count, unsigned char *device_bits,
                     unsigned int *device_longest, unsigned int *longest)
{
    int ok = sim_status_check(results, !platform_device_crossed_into(device_bits, bits, count), "bits to the device");
    ok = ok && sim_status_check(results,
                                !platform_device_filled(device_longest, (unsigned char)(0),
                                                        (embed_word)count * EMBED_SIZEOF(unsigned int)),
                                "lag clear");
    if (ok)
    {
        // the block count is below 2^8 for the bits this sim stores
        const unsigned int blocks = (unsigned int)sim_launch_blocks(count - 1u, PLANE_THREADS);
        PLATFORM_DEVICE_LAUNCH(plane_lag_kernel, blocks, PLANE_THREADS, count, device_bits, count, device_longest);
        ok = sim_status_check(results, !platform_device_waited(), "lag kernel launch");
    }
    ok = ok && sim_status_check(results,
                                !platform_device_crossed_out(longest, device_longest,
                                                             (embed_word)count * EMBED_SIZEOF(unsigned int)),
                                "lag read");
    return ok;
}

unsigned int plane_lag_max(const unsigned int *longest, unsigned int count, unsigned int *lag)
{
    unsigned int best = 0u;
    *lag = 0u;
    for (unsigned int each = 1u; each < count; each += 1u)
    {
        if (longest[each] > best)
        {
            best = longest[each];
            *lag = each;
        }
    }
    return best;
}

// The spread of the ones over 2^scale classes of the bits' index, sum over the classes of (2 ones - size)^2. By
// residue, a class is one place on every arm of the twindragon; by block, it is one whole sub-dragon.
unsigned long long plane_spread(const unsigned char *bits, unsigned int count, unsigned int scale, int by_block)
{
    // the ones of each class, for every scale to PLANE_SCALES
    static long long s_ones[1u << PLANE_SCALES];
    const unsigned int classes = 1u << scale;
    const unsigned int size = count / classes;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_ones, .bytes = classes * EMBED_SIZEOF(long long), .val = 0u);
    for (unsigned int bit = 0u; bit < classes * size; bit += 1u)
    {
        const unsigned int place = (by_block != 0) ? (bit / size) : (bit % classes);
        s_ones[place] += (long long)bits[bit];
    }
    unsigned long long spread = 0ULL;
    for (unsigned int place = 0u; place < classes; place += 1u)
    {
        // the size is below 2^15. It fits a signed word
        const long long excess = (2LL * s_ones[place]) - (long long)size;
        // a square is never negative
        spread += (unsigned long long)(excess * excess);
    }
    return spread;
}

// Each pixel's depth into `depth`, one for each cell of the shape. The depth is the fewest steps to the four
// neighbors that reach a pixel no bit lands on, or the shape's edge. It is 1 on the edge, and PLANE_DEPTHS for that
// depth and deeper. It is 0 where no bit lands.
void plane_depth(const PlaneExtent &extent, unsigned int *depth)
{
    // the extents are below 2^16. They fit a signed word
    const long long height = (long long)extent.height;
    const long long width = (long long)extent.width;
    const long long step_row[4] = {-1LL, 1LL, 0LL, 0LL};
    const long long step_column[4] = {0LL, 0LL, -1LL, 1LL};
    EMBED_CALL(memor.set, MemoriaCfg, .dst = depth, .bytes = extent.cell_count * EMBED_SIZEOF(unsigned int), .val = 0u);
    // the cells of one level and of the next, each in a cell of the temporary tier: a cell is on one level alone
    long long *frontier = (long long *)plane_taken(extent.cell_count, EMBED_SIZEOF(long long), 1);
    long long *next = (long long *)plane_taken(extent.cell_count, EMBED_SIZEOF(long long), 1);
    embed_word frontier_count = 0u;
    for (long long row = 0LL; row < height; row += 1LL)
    {
        for (long long column = 0LL; column < width; column += 1LL)
        {
            // the row and column are inside the shape. The index is never negative
            const embed_word index = (embed_word)((row * width) + column);
            if (extent.cell[index] < 0LL)
            {
                continue;
            }
            int edge = 0;
            for (unsigned int neighbor = 0u; neighbor < 4u; neighbor += 1u)
            {
                edge = edge || (plane_cell_at(extent, row + step_row[neighbor], column + step_column[neighbor]) < 0LL);
            }
            if (edge)
            {
                depth[index] = 1u;
                // the index is below 2^31. It fits a signed word
                frontier[frontier_count] = (long long)index;
                frontier_count += 1u;
            }
        }
    }
    for (unsigned int level = 2u; frontier_count != 0u; level += 1u)
    {
        embed_word next_count = 0u;
        for (embed_word at = 0u; at < frontier_count; at += 1u)
        {
            const long long index = frontier[at];
            const long long row = index / width;
            const long long column = index % width;
            for (unsigned int neighbor = 0u; neighbor < 4u; neighbor += 1u)
            {
                const long long near_row = row + step_row[neighbor];
                const long long near_column = column + step_column[neighbor];
                if (plane_cell_at(extent, near_row, near_column) < 0LL)
                {
                    continue;
                }
                // the neighbor is inside the shape. Its index is never negative
                const embed_word near = (embed_word)((near_row * width) + near_column);
                if (depth[near] == 0u)
                {
                    depth[near] = level;
                    // the index is below 2^31. It fits a signed word
                    next[next_count] = (long long)near;
                    next_count += 1u;
                }
            }
        }
        long long *const swapped = frontier;
        frontier = next;
        next = swapped;
        frontier_count = next_count;
    }
    plane_given(next);
    plane_given(frontier);
    for (embed_word index = 0u; index < extent.cell_count; index += 1u)
    {
        depth[index] = (depth[index] < PLANE_DEPTHS) ? depth[index] : PLANE_DEPTHS;
    }
}

// the ones at each depth, and their spread over the depths, sum over the depths of (2 ones - size)^2
unsigned long long plane_depth_spread(const PlaneExtent &extent, const unsigned int *depth, const unsigned char *bits,
                                      unsigned long long *ones, unsigned long long *sizes)
{
    for (unsigned int level = 0u; level <= PLANE_DEPTHS; level += 1u)
    {
        ones[level] = 0ULL;
        sizes[level] = 0ULL;
    }
    for (embed_word index = 0u; index < extent.cell_count; index += 1u)
    {
        if (extent.cell[index] >= 0LL)
        {
            ones[depth[index]] += (unsigned long long)bits[extent.cell[index]];
            sizes[depth[index]] += 1ULL;
        }
    }
    unsigned long long spread = 0ULL;
    for (unsigned int level = 1u; level <= PLANE_DEPTHS; level += 1u)
    {
        // both counts are below 2^15. They fit a signed word
        const long long excess = (2LL * (long long)ones[level]) - (long long)sizes[level];
        // a square is never negative
        spread += (unsigned long long)(excess * excess);
    }
    return spread;
}

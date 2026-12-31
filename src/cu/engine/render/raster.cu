// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// raster.cu: the raster and volume kernels
#include "platform/platform_device.h"
#include "raster_cuda_internal.h"

/** @brief The level at which one alignment died, matching raster_death_level on the host. */
#if defined(__CUDACC__)
__device__ static unsigned long long device_death_level(const unsigned char *corpus, const unsigned char *needle,
                                                        unsigned long long needle_len, const DeviceProbe *probes,
                                                        unsigned long long probe_count, unsigned long long at,
                                                        int *matched)
{
    *matched = 0;

    for (unsigned long long index = 0u; index < probe_count; index += 1u)
    {
        for (unsigned long long step = 0u; step < probes[index].length; step += 1u)
        {
            const unsigned long long offset = probes[index].origin + (step * probes[index].step);
            if (corpus[at + offset] != needle[offset])
            {
                return index;
            }
        }
    }
    for (unsigned long long step = 0u; step < needle_len; step += 1u)
    {
        if (corpus[at + step] != needle[step])
        {
            return probe_count;
        }
    }
    *matched = 1;
    return probe_count;
}
#endif

/** @brief Gray value for a death level, matching raster_value on the host. */
#if defined(__CUDACC__)
__device__ static unsigned char device_value(unsigned long long level, int matched)
{
    if (matched != 0)
    {
        return (unsigned char)ORIOR_RASTER_MATCH;
    }
    const unsigned long long scaled = 1u + (level * RASTER_STEP);
    return (unsigned char)((scaled > RASTER_CEILING) ? RASTER_CEILING : scaled);
}
#endif

/** @brief Cell an alignment lands on, matching orior_raster_cell on the host. */
#if defined(__CUDACC__)
__device__ static unsigned long long device_cell(const DeviceConfig *config, unsigned long long at,
                                                 unsigned long long alignments)
{
    const unsigned long long cells = config->width * config->height;
    const unsigned long long linear = (at * cells) / alignments;
    const unsigned long long row = linear / config->width;
    const unsigned long long column = linear % config->width;

    if (config->layout == ORIOR_LAYOUT_SERPENTINE)
    {
        const unsigned long long flipped = ((row % 2u) == 0u) ? column : (config->width - 1u - column);
        return (row * config->width) + flipped;
    }
    if (config->layout == ORIOR_LAYOUT_COLUMNS)
    {
        const unsigned long long turned_row = linear % config->height;
        const unsigned long long turned_column = linear / config->height;
        if (turned_column >= config->width)
        {
            return linear;
        }
        return (turned_row * config->width) + turned_column;
    }
    if (config->layout == ORIOR_LAYOUT_DIAGONAL)
    {
        const unsigned long long shifted = (column + row) % config->width;
        return (row * config->width) + shifted;
    }
    return linear;
}
#endif

/** @brief Value an alignment contributes, matching orior_raster_sample on the host. */
#if defined(__CUDACC__)
__device__ static unsigned char device_sample(const DeviceConfig *config, const unsigned char *corpus,
                                              const unsigned char *needle, unsigned long long needle_len,
                                              const DeviceProbe *probes, unsigned long long probe_count,
                                              unsigned long long at, const unsigned long long *occurrences,
                                              unsigned long long total)
{
    const unsigned int gain = (config->gain == 0u) ? 1u : config->gain;

    if (config->channel == ORIOR_CHANNEL_BYTE)
    {
        return corpus[at];
    }
    if (config->channel == ORIOR_CHANNEL_RARITY)
    {
        if (total == 0u)
        {
            return 1u;
        }
        const unsigned long long missing = total - occurrences[corpus[at]];
        return (unsigned char)(1u + ((missing * 254u) / total));
    }

    int matched = 0;
    const unsigned long long level = device_death_level(corpus, needle, needle_len, probes, probe_count, at, &matched);
    if (config->channel == ORIOR_CHANNEL_PROVEN)
    {
        return (level < probe_count) ? (unsigned char)ORIOR_RASTER_PROVEN : (unsigned char)ORIOR_RASTER_UNDETERMINED;
    }
    if (config->channel == ORIOR_CHANNEL_SURVIVED)
    {
        return (level >= probe_count) ? (unsigned char)ORIOR_RASTER_MATCH : (unsigned char)1u;
    }
    return device_value(level * (unsigned long long)gain, matched);
}
#endif

/**
 * @brief Renders every alignment into the raster, one thread each.
 *
 * @note The atomics run on a 32-bit staging buffer because CUDA has no 8-bit atomicMin. The host
 *       narrows the result afterward, which costs one pass over the cells and retains the reduction
 *       exact.
 */
PLATFORM_DEVICE_KERNEL(render_alignments, unsigned int *staging, DeviceConfig config, const unsigned char *corpus,
                       unsigned long long corpus_len, const unsigned char *needle, unsigned long long needle_len,
                       const DeviceProbe *probes, unsigned long long probe_count, const unsigned long long *occurrences,
                       unsigned long long total)
#if defined(__CUDACC__)
{
    const unsigned long long alignments = (corpus_len - needle_len) + 1u;
    const unsigned long long at = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x;
    if (at >= alignments)
    {
        return;
    }

    const unsigned char value =
        device_sample(&config, corpus, needle, needle_len, probes, probe_count, at, occurrences, total);
    const unsigned long long cell = device_cell(&config, at, alignments);

    if (config.reduce == ORIOR_REDUCE_MAX)
    {
        atomicMax(&staging[cell], (unsigned int)value);
    }
    else
    {
        atomicMin(&staging[cell], (unsigned int)value);
    }
}
#endif

extern "C" int orior_raster_device_available(void)
{
    int devices = 0;
    if ((!platform_device_counted(&devices)) || (devices < 1))
    {
        return 0;
    }
    return 1;
}

/** @brief Whether a value is a power of two, matching volume_is_power_of_two on the host. */
#if defined(__CUDACC__)
__device__ static int device_is_power_of_two(unsigned long long value)
{
    return ((value != 0u) && ((value & (value - 1u)) == 0u)) ? 1 : 0;
}
#endif

/**
 * @brief Voxel an alignment lands on, matching orior_volume_cell_for on the host.
 *
 * @note Returns `cells` where the layout errors on the configuration, which is MORTON on extents that
 *       are not all powers of two and any unknown layout. The host returns the block size in the
 *       same cases and the caller reads it as "not placed". Every supported layout wraps the
 *       alignment with `% cells` first. Each is a bijection on the block and never errors.
 */
#if defined(__CUDACC__)
__device__ static unsigned long long device_volume_cell(const DeviceVolumeConfig *config, unsigned long long alignment,
                                                        unsigned long long cells)
{
    const unsigned long long width = config->width;
    const unsigned long long height = config->height;
    const unsigned long long depth = config->depth;
    const unsigned long long at = alignment % cells;
    const unsigned long long sheet = width * height;

    if (config->layout == ORIOR_VOLUME_SLABS)
    {
        return at;
    }
    if (config->layout == ORIOR_VOLUME_BOUSTRO)
    {
        const unsigned long long slab = at / sheet;
        const unsigned long long within = at % sheet;
        unsigned long long row = within / width;
        unsigned long long column = within % width;
        if ((row % 2u) == 1u)
        {
            column = (width - 1u) - column;
        }
        if ((slab % 2u) == 1u)
        {
            row = (height - 1u) - row;
        }
        return (slab * sheet) + (row * width) + column;
    }
    if (config->layout == ORIOR_VOLUME_MORTON)
    {
        if ((device_is_power_of_two(width) == 0) || (device_is_power_of_two(height) == 0) ||
            (device_is_power_of_two(depth) == 0))
        {
            return cells;
        }
        unsigned long long x = 0u;
        unsigned long long y = 0u;
        unsigned long long z = 0u;
        // each axis takes a bit in its turn, and an axis with no bit left takes none
        unsigned long long left = at;
        for (unsigned long long bit = 1ULL; (bit < width) || (bit < height) || (bit < depth); bit <<= 1u)
        {
            if (bit < width)
            {
                x |= (left & 1u) * bit;
                left >>= 1u;
            }
            if (bit < height)
            {
                y |= (left & 1u) * bit;
                left >>= 1u;
            }
            if (bit < depth)
            {
                z |= (left & 1u) * bit;
                left >>= 1u;
            }
        }
        return (z * sheet) + (y * width) + x;
    }
    if (config->layout == ORIOR_VOLUME_HELIX)
    {
        const unsigned long long slab = at / sheet;
        const unsigned long long within = at % sheet;
        const unsigned long long row = within / width;
        const unsigned long long column = (within + slab) % width;
        return (slab * sheet) + (row * width) + column;
    }
    return cells;
}
#endif

/**
 * @brief Renders every alignment into the volume, one thread each.
 *
 * @note The value comes from the same device_sample that the sheet kernel uses, because a channel
 *       means one thing across both. Only the cell map differs. `error` carries the whole-render
 *       error of the host into the parallel form. A thread whose alignment maps out of range sets
 *       it, and the host returns 0 with no read of the staging buffer.
 */
PLATFORM_DEVICE_KERNEL(render_volume, unsigned int *staging, int *error, DeviceVolumeConfig vconfig,
                       const unsigned char *corpus, unsigned long long corpus_len, const unsigned char *needle,
                       unsigned long long needle_len, const DeviceProbe *probes, unsigned long long probe_count,
                       const unsigned long long *occurrences, unsigned long long total)
#if defined(__CUDACC__)
{
    const unsigned long long alignments = (corpus_len - needle_len) + 1u;
    const unsigned long long at = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x;
    if (at >= alignments)
    {
        return;
    }

    // device_sample reads only the channel and the gain from the configuration. The width, height
    // and layout that it gets are those of the volume, and go unread.
    DeviceConfig sample_config;
    sample_config.width = vconfig.width;
    sample_config.height = vconfig.height;
    sample_config.layout = ORIOR_LAYOUT_ROWS;
    sample_config.channel = vconfig.channel;
    sample_config.reduce = vconfig.reduce;
    sample_config.gain = vconfig.gain;

    const unsigned char value =
        device_sample(&sample_config, corpus, needle, needle_len, probes, probe_count, at, occurrences, total);
    const unsigned long long cells = vconfig.width * vconfig.height * vconfig.depth;
    const unsigned long long cell = device_volume_cell(&vconfig, at, cells);
    if (cell >= cells)
    {
        atomicExch(error, 1);
        return;
    }

    if (vconfig.reduce == ORIOR_REDUCE_MAX)
    {
        atomicMax(&staging[cell], (unsigned int)value);
    }
    else
    {
        atomicMin(&staging[cell], (unsigned int)value);
    }
}
#endif

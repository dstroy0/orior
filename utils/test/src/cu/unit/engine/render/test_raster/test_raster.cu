// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_raster.cu: the kernels of the device renderer against the host renderer, with no device. The host pass of the
// suite compiles the device code as plain C++. The macros below stand in for the words of CUDA, and the suite runs each
// thread of a launch in turn. The device pass compiles the source alone.
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"
#include "platform/platform_device.h"
#include "src/cu/engine/render/raster_cuda_internal.h"
#include "unity.h"

// the build has the device renderer, and the host renderer then brings no entry in its place
#define ORIOR_RASTER_HAVE_CUDA 1
extern "C"
{
#include "src/cu/engine/render/orior_raster_internal.h"
}

#define RASTER_TEST_CORPUS 64u
#define RASTER_TEST_NEEDLE 4u
#define RASTER_TEST_PROBES 2u
#define RASTER_TEST_SHEETS 6u
#define RASTER_TEST_BLOCKS 5u
// a layout that no renderer has
#define RASTER_TEST_UNKNOWN 9

#if defined(__CUDACC__)
#include "engine/render/raster_wrap.cu"
#else

// the threads of a block of the suite
#define RASTER_TEST_THREADS 16u

struct RasterTestPlace
{
    unsigned int x;
};

static RasterTestPlace s_block;
static RasterTestPlace s_thread;
static const RasterTestPlace s_threads = {RASTER_TEST_THREADS};
static int s_devices;

static int raster_test_counted(int *devices)
{
    *devices = s_devices;
    return (s_devices >= 0) ? 1 : 0;
}

static void raster_test_least(unsigned int *cell, unsigned int value)
{
    *cell = (value < *cell) ? value : *cell;
}

static void raster_test_most(unsigned int *cell, unsigned int value)
{
    *cell = (value > *cell) ? value : *cell;
}

#pragma push_macro("PLATFORM_DEVICE_KERNEL")
#undef PLATFORM_DEVICE_KERNEL
#define PLATFORM_DEVICE_KERNEL(name_, ...) extern "C" void name_(__VA_ARGS__)
#define __CUDACC__
#define __device__
#define blockIdx s_block
#define blockDim s_threads
#define threadIdx s_thread
#define atomicMin(cell_, value_) raster_test_least((cell_), (value_))
#define atomicMax(cell_, value_) raster_test_most((cell_), (value_))
#define atomicExch(cell_, value_) (*(cell_) = (value_))
#define platform_device_counted(devices_) raster_test_counted(devices_)
#include "engine/render/raster_wrap.cu"
#undef platform_device_counted
#undef atomicExch
#undef atomicMax
#undef atomicMin
#undef threadIdx
#undef blockDim
#undef blockIdx
#undef __device__
#undef __CUDACC__
#pragma pop_macro("PLATFORM_DEVICE_KERNEL")

// the host renderer, which is not a part of the engine. Its two device entries stay out, and the suite calls neither
extern "C"
{
#define orior_raster_device(...) 0
#define orior_volume_device(...) 0
#define orior_volume_device_available() 0
#include "src/cu/engine/render/orior_raster.c"
#include "src/cu/engine/render/orior_raster_output.c"
#undef orior_volume_device_available
#undef orior_volume_device
#undef orior_raster_device
}

static unsigned char s_corpus[RASTER_TEST_CORPUS];
static const unsigned char s_needle[RASTER_TEST_NEEDLE] = {1u, 2u, 3u, 1u};
// the first probe reads the ends of the needle and the second reads the second byte
static const DeviceProbe s_probes[RASTER_TEST_PROBES] = {{0ULL, 3ULL, 2ULL}, {1ULL, 1ULL, 1ULL}};
static OriorRasterProbe s_host_probes[RASTER_TEST_PROBES];
static OriorRasterCensus s_census;
static unsigned long long s_occurrences[256];

void setUp(void)
{
    s_devices = 1;
    for (unsigned int at = 0u; at < RASTER_TEST_CORPUS; at += 1u)
    {
        s_corpus[at] = (unsigned char)((at * at) % 5u);
    }
    // one occurrence at 20, and one at 40 that only the full compare refutes
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_corpus[20], .src = s_needle, .bytes = RASTER_TEST_NEEDLE);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_corpus[40], .src = s_needle, .bytes = RASTER_TEST_NEEDLE);
    s_corpus[42] = 9u;
    for (unsigned int probe = 0u; probe < RASTER_TEST_PROBES; probe += 1u)
    {
        s_host_probes[probe].origin = (embed_word)s_probes[probe].origin;
        s_host_probes[probe].step = (embed_word)s_probes[probe].step;
        s_host_probes[probe].length = (embed_word)s_probes[probe].length;
    }
    raster_census(&s_census, s_corpus, RASTER_TEST_CORPUS);
    for (unsigned int symbol = 0u; symbol < 256u; symbol += 1u)
    {
        s_occurrences[symbol] = s_census.occurrences[symbol];
    }
}

void tearDown(void)
{
}

static unsigned char sampled(int channel, unsigned int gain, unsigned long long at, unsigned long long total)
{
    const DeviceConfig config = {1ULL, 1ULL, ORIOR_LAYOUT_ROWS, channel, ORIOR_REDUCE_MIN, gain};
    return device_sample(&config, s_corpus, s_needle, RASTER_TEST_NEEDLE, s_probes, RASTER_TEST_PROBES, at,
                         s_occurrences, total);
}

void test_each_sheet_layout_gives_the_cell_of_the_host(void)
{
    const unsigned long long sheets[RASTER_TEST_SHEETS][2] = {{1ULL, 1ULL}, {7ULL, 5ULL}, {5ULL, 7ULL},
                                                              {1ULL, 9ULL}, {9ULL, 1ULL}, {8ULL, 8ULL}};
    const int layouts[5] = {ORIOR_LAYOUT_ROWS, ORIOR_LAYOUT_SERPENTINE, ORIOR_LAYOUT_COLUMNS, ORIOR_LAYOUT_DIAGONAL,
                            RASTER_TEST_UNKNOWN};
    for (unsigned int sheet = 0u; sheet < RASTER_TEST_SHEETS; sheet += 1u)
    {
        const unsigned long long cells = sheets[sheet][0] * sheets[sheet][1];
        const unsigned long long counts[4] = {1ULL, cells, cells + 1ULL, (3ULL * cells) + 2ULL};
        for (unsigned int layout = 0u; layout < 5u; layout += 1u)
        {
            const DeviceConfig config = {sheets[sheet][0], sheets[sheet][1], layouts[layout], 0, 0, 0u};
            OriorRasterConfig host;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &host, .bytes = EMBED_SIZEOF(host), .val = 0);
            host.width = (embed_word)sheets[sheet][0];
            host.height = (embed_word)sheets[sheet][1];
            host.layout = (OriorRasterLayout)layouts[layout];
            for (unsigned int count = 0u; count < 4u; count += 1u)
            {
                for (unsigned long long at = 0ULL; at < counts[count]; at += 1ULL)
                {
                    const unsigned long long cell = device_cell(&config, at, counts[count]);
                    TEST_ASSERT_LESS_THAN_UINT64(cells, cell);
                    TEST_ASSERT_EQUAL_UINT64(orior_raster_cell(&host, (embed_word)at, (embed_word)counts[count]), cell);
                }
            }
        }
    }
}

void test_the_cells_of_a_small_sheet_are_those_of_the_layout(void)
{
    DeviceConfig config = {4ULL, 2ULL, ORIOR_LAYOUT_ROWS, 0, 0, 0u};
    TEST_ASSERT_EQUAL_UINT64(5ULL, device_cell(&config, 5ULL, 8ULL));
    config.layout = ORIOR_LAYOUT_SERPENTINE;
    TEST_ASSERT_EQUAL_UINT64(1ULL, device_cell(&config, 1ULL, 8ULL));
    TEST_ASSERT_EQUAL_UINT64(6ULL, device_cell(&config, 5ULL, 8ULL));
    config.layout = ORIOR_LAYOUT_COLUMNS;
    TEST_ASSERT_EQUAL_UINT64(6ULL, device_cell(&config, 5ULL, 8ULL));
    config.layout = ORIOR_LAYOUT_DIAGONAL;
    TEST_ASSERT_EQUAL_UINT64(4ULL, device_cell(&config, 7ULL, 8ULL));
}

void test_each_volume_layout_gives_the_cell_of_the_host(void)
{
    const unsigned long long blocks[RASTER_TEST_BLOCKS][3] = {
        {1ULL, 1ULL, 1ULL}, {4ULL, 2ULL, 8ULL}, {3ULL, 2ULL, 5ULL}, {4ULL, 4ULL, 4ULL}, {4ULL, 3ULL, 2ULL}};
    const int layouts[5] = {ORIOR_VOLUME_SLABS, ORIOR_VOLUME_BOUSTRO, ORIOR_VOLUME_MORTON, ORIOR_VOLUME_HELIX,
                            RASTER_TEST_UNKNOWN};
    for (unsigned int block = 0u; block < RASTER_TEST_BLOCKS; block += 1u)
    {
        const unsigned long long *const extent = blocks[block];
        const unsigned long long cells = extent[0] * extent[1] * extent[2];
        for (unsigned int layout = 0u; layout < 5u; layout += 1u)
        {
            const DeviceVolumeConfig config = {extent[0], extent[1], extent[2], layouts[layout], 0, 0, 0u};
            OriorVolumeConfig host;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &host, .bytes = EMBED_SIZEOF(host), .val = 0);
            host.width = (embed_word)extent[0];
            host.height = (embed_word)extent[1];
            host.depth = (embed_word)extent[2];
            host.layout = (OriorVolumeLayout)layouts[layout];
            for (unsigned long long at = 0ULL; at < (2ULL * cells) + 1ULL; at += 1ULL)
            {
                TEST_ASSERT_EQUAL_UINT64(orior_volume_cell_for(&host, (embed_word)at),
                                         device_volume_cell(&config, at, cells));
            }
        }
    }
}

void test_a_volume_layout_fills_each_cell_one_time(void)
{
    const int layouts[4] = {ORIOR_VOLUME_SLABS, ORIOR_VOLUME_BOUSTRO, ORIOR_VOLUME_MORTON, ORIOR_VOLUME_HELIX};
    // blocks of 64 cells, the cube and four of unequal extents
    const unsigned long long blocks[5][3] = {
        {4ULL, 4ULL, 4ULL}, {4ULL, 2ULL, 8ULL}, {1ULL, 8ULL, 8ULL}, {64ULL, 1ULL, 1ULL}, {2ULL, 16ULL, 2ULL}};
    for (unsigned int block = 0u; block < 5u; block += 1u)
    {
        for (unsigned int layout = 0u; layout < 4u; layout += 1u)
        {
            const DeviceVolumeConfig config = {
                blocks[block][0], blocks[block][1], blocks[block][2], layouts[layout], 0, 0, 0u};
            unsigned long long filled = 0ULL;
            for (unsigned long long at = 0ULL; at < 64ULL; at += 1ULL)
            {
                const unsigned long long cell = device_volume_cell(&config, at, 64ULL);
                TEST_ASSERT_LESS_THAN_UINT64(64ULL, cell);
                filled |= 1ULL << cell;
            }
            TEST_ASSERT_EQUAL_HEX64(~0ULL, filled);
        }
    }
}

void test_a_morton_cube_interleaves_the_bits_of_the_axes(void)
{
    const DeviceVolumeConfig config = {4ULL, 4ULL, 4ULL, ORIOR_VOLUME_MORTON, 0, 0, 0u};
    TEST_ASSERT_EQUAL_UINT64(1ULL, device_volume_cell(&config, 1ULL, 64ULL));
    TEST_ASSERT_EQUAL_UINT64(4ULL, device_volume_cell(&config, 2ULL, 64ULL));
    TEST_ASSERT_EQUAL_UINT64(16ULL, device_volume_cell(&config, 4ULL, 64ULL));
    TEST_ASSERT_EQUAL_UINT64(2ULL, device_volume_cell(&config, 8ULL, 64ULL));
    TEST_ASSERT_EQUAL_UINT64(8ULL, device_volume_cell(&config, 16ULL, 64ULL));
    TEST_ASSERT_EQUAL_UINT64(32ULL, device_volume_cell(&config, 32ULL, 64ULL));
}

void test_a_morton_block_of_other_extents_places_nothing(void)
{
    const DeviceVolumeConfig config = {4ULL, 3ULL, 2ULL, ORIOR_VOLUME_MORTON, 0, 0, 0u};
    TEST_ASSERT_EQUAL_UINT64(24ULL, device_volume_cell(&config, 0ULL, 24ULL));
}

void test_each_channel_gives_the_value_of_the_host(void)
{
    const int channels[6] = {ORIOR_CHANNEL_DEATH_LEVEL, ORIOR_CHANNEL_SURVIVED, ORIOR_CHANNEL_RARITY,
                             ORIOR_CHANNEL_BYTE,        ORIOR_CHANNEL_PROVEN,   RASTER_TEST_UNKNOWN};
    const unsigned int gains[4] = {0u, 1u, 7u, 255u};
    for (unsigned int channel = 0u; channel < 6u; channel += 1u)
    {
        for (unsigned int gain = 0u; gain < 4u; gain += 1u)
        {
            OriorRasterConfig host;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &host, .bytes = EMBED_SIZEOF(host), .val = 0);
            host.channel = (OriorRasterChannel)channels[channel];
            host.gain = (embed_u8)gains[gain];
            for (unsigned int at = 0u; at <= (RASTER_TEST_CORPUS - RASTER_TEST_NEEDLE); at += 1u)
            {
                TEST_ASSERT_EQUAL_UINT(orior_raster_sample(&host, s_corpus, s_needle, RASTER_TEST_NEEDLE, s_host_probes,
                                                           RASTER_TEST_PROBES, at, s_census.occurrences,
                                                           s_census.total),
                                       sampled(channels[channel], gains[gain], at, RASTER_TEST_CORPUS));
            }
        }
    }
}

void test_an_occurrence_and_a_survivor_have_their_own_values(void)
{
    TEST_ASSERT_EQUAL_UINT(ORIOR_RASTER_MATCH, sampled(ORIOR_CHANNEL_DEATH_LEVEL, 1u, 20ULL, RASTER_TEST_CORPUS));
    TEST_ASSERT_EQUAL_UINT(81u, sampled(ORIOR_CHANNEL_DEATH_LEVEL, 1u, 40ULL, RASTER_TEST_CORPUS));
    TEST_ASSERT_EQUAL_UINT(RASTER_CEILING, sampled(ORIOR_CHANNEL_DEATH_LEVEL, 255u, 40ULL, RASTER_TEST_CORPUS));
    TEST_ASSERT_EQUAL_UINT(ORIOR_RASTER_UNDETERMINED, sampled(ORIOR_CHANNEL_PROVEN, 1u, 40ULL, RASTER_TEST_CORPUS));
    TEST_ASSERT_EQUAL_UINT(ORIOR_RASTER_PROVEN, sampled(ORIOR_CHANNEL_PROVEN, 1u, 0ULL, RASTER_TEST_CORPUS));
    TEST_ASSERT_EQUAL_UINT(9u, sampled(ORIOR_CHANNEL_BYTE, 1u, 42ULL, RASTER_TEST_CORPUS));
}

void test_a_census_of_nothing_gives_the_least_rarity(void)
{
    TEST_ASSERT_EQUAL_UINT(1u, sampled(ORIOR_CHANNEL_RARITY, 1u, 0ULL, 0ULL));
}

void test_a_device_is_available_where_the_platform_counts_one(void)
{
    TEST_ASSERT_EQUAL_INT(1, orior_raster_device_available());
    s_devices = 0;
    TEST_ASSERT_EQUAL_INT(0, orior_raster_device_available());
    s_devices = -1;
    TEST_ASSERT_EQUAL_INT(0, orior_raster_device_available());
}

// each thread of the blocks that hold the alignments, and one block more
#define RASTER_TEST_LAUNCHED(call_)                                                                                    \
    for (unsigned int rank = 0u; rank < (RASTER_TEST_CORPUS + RASTER_TEST_THREADS); rank += 1u)                        \
    {                                                                                                                  \
        s_block.x = rank / RASTER_TEST_THREADS;                                                                        \
        s_thread.x = rank % RASTER_TEST_THREADS;                                                                       \
        call_;                                                                                                         \
    }

static void staged(unsigned int *staging, unsigned int cells, int reduce)
{
    for (unsigned int cell = 0u; cell < cells; cell += 1u)
    {
        staging[cell] = (reduce == ORIOR_REDUCE_MAX) ? 0u : 255u;
    }
}

void test_the_sheet_kernel_gives_the_pixels_of_the_host(void)
{
    // 61 alignments reach each of the 32 cells
    unsigned int staging[32];
    embed_u8 pixels[32];
    for (int layout = 0; layout < (int)ORIOR_RASTER_LAYOUTS; layout += 1)
    {
        for (int channel = 0; channel < (int)ORIOR_RASTER_CHANNELS; channel += 1)
        {
            for (int reduce = ORIOR_REDUCE_MIN; reduce <= ORIOR_REDUCE_MAX; reduce += 1)
            {
                const DeviceConfig config = {8ULL, 4ULL, layout, channel, reduce, 2u};
                const OriorRasterConfig host = {
                    8u, 4u, (OriorRasterLayout)layout, (OriorRasterChannel)channel, (OriorRasterReduce)reduce, 2u};
                staged(staging, 32u, reduce);
                RASTER_TEST_LAUNCHED(render_alignments(staging, config, s_corpus, RASTER_TEST_CORPUS, s_needle,
                                                       RASTER_TEST_NEEDLE, s_probes, RASTER_TEST_PROBES, s_occurrences,
                                                       RASTER_TEST_CORPUS))
                TEST_ASSERT_EQUAL_INT(1, orior_raster_host(pixels, &host, s_corpus, RASTER_TEST_CORPUS, s_needle,
                                                           RASTER_TEST_NEEDLE, s_host_probes, RASTER_TEST_PROBES));
                for (unsigned int cell = 0u; cell < 32u; cell += 1u)
                {
                    TEST_ASSERT_EQUAL_UINT(pixels[cell], staging[cell]);
                }
            }
        }
    }
}

void test_the_volume_kernel_gives_the_voxels_of_the_host(void)
{
    unsigned int staging[32];
    embed_u8 voxels[32];
    for (int layout = 0; layout < (int)ORIOR_VOLUME_LAYOUTS; layout += 1)
    {
        for (int channel = 0; channel < (int)ORIOR_RASTER_CHANNELS; channel += 1)
        {
            for (int reduce = ORIOR_REDUCE_MIN; reduce <= ORIOR_REDUCE_MAX; reduce += 1)
            {
                const DeviceVolumeConfig config = {4ULL, 2ULL, 4ULL, layout, channel, reduce, 2u};
                const OriorVolumeConfig host = {
                    4u, 2u, 4u, (OriorVolumeLayout)layout, (OriorRasterChannel)channel, (OriorRasterReduce)reduce, 2u};
                int error = 0;
                staged(staging, 32u, reduce);
                RASTER_TEST_LAUNCHED(render_volume(staging, &error, config, s_corpus, RASTER_TEST_CORPUS, s_needle,
                                                   RASTER_TEST_NEEDLE, s_probes, RASTER_TEST_PROBES, s_occurrences,
                                                   RASTER_TEST_CORPUS))
                TEST_ASSERT_EQUAL_INT(0, error);
                TEST_ASSERT_EQUAL_INT(1, orior_volume_render_host(voxels, &host, s_corpus, RASTER_TEST_CORPUS, s_needle,
                                                                  RASTER_TEST_NEEDLE, s_host_probes, RASTER_TEST_PROBES,
                                                                  EMBED_NULL));
                for (unsigned int cell = 0u; cell < 32u; cell += 1u)
                {
                    TEST_ASSERT_EQUAL_UINT(voxels[cell], staging[cell]);
                }
            }
        }
    }
}

void test_a_volume_that_places_nothing_sets_the_error_and_no_cell(void)
{
    const DeviceVolumeConfig config = {4ULL, 3ULL, 2ULL, ORIOR_VOLUME_MORTON, ORIOR_CHANNEL_BYTE, ORIOR_REDUCE_MIN, 1u};
    unsigned int staging[25];
    int error = 0;
    staged(staging, 25u, ORIOR_REDUCE_MIN);
    RASTER_TEST_LAUNCHED(render_volume(staging, &error, config, s_corpus, RASTER_TEST_CORPUS, s_needle,
                                       RASTER_TEST_NEEDLE, s_probes, RASTER_TEST_PROBES, s_occurrences,
                                       RASTER_TEST_CORPUS))
    TEST_ASSERT_EQUAL_INT(1, error);
    for (unsigned int cell = 0u; cell < 25u; cell += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(255u, staging[cell]);
    }
}

#endif

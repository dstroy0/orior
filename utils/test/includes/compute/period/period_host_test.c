// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// period_host_test.c: the host body of the period, with no device. It reads three volumes of the device test with the
// same content and the same draws. The first has one axis of period 7. The second has three axes of periods 5, 0 and
// 12. The third is the first smooth ramp with noise. The agreement of each lag must equal a direct count, and the
// planted periods must come back. The test prints each measurement as period_print writes it. The script compares
// those lines with the lines of the device test, and they must be equal. A request with no lanes must fail.
//
//     utils/test/includes/compute/period/period_host_test.sh
#include "../../../../../includes/compute/period/period_internal.h"
#include "../../../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 27u;
}

#define PERIOD_HOST_TEST_DRAWS 8ULL

typedef struct
{
    unsigned int checks;
    unsigned int failed;
    unsigned long long state;
} PeriodHostTestCtx;

static PeriodHostTestCtx s_host_test = {0u, 0u, 0x9E3779B97F4A7C15ULL};

static void period_host_check(int held, const char *what)
{
    s_host_test.checks += 1u;
    s_host_test.failed += (held != 0) ? 0u : 1u;
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, (held != 0) ? "  ok   " : "  FAIL ");
    mmgr_line_put(output_line, what);
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

// the xorshift of the device test, from the same state
static unsigned long long period_host_next(void)
{
    s_host_test.state ^= s_host_test.state << 13u;
    s_host_test.state ^= s_host_test.state >> 7u;
    s_host_test.state ^= s_host_test.state << 17u;
    return s_host_test.state;
}

// the content of the device test: a running hash of every 32nd lane, one byte each
static EngineSignum period_host_content(const unsigned short *volume, unsigned long long voxels)
{
    EngineSignum content;
    unsigned long long running = 0xCBF29CE484222325ULL;
    for (unsigned int byte = 0u; byte < ENGINE_SIGNUM_BYTES; byte += 1u)
    {
        for (unsigned long long voxel = byte; voxel < voxels; voxel += ENGINE_SIGNUM_BYTES)
        {
            running = (running ^ volume[voxel]) * 0x100000001B3ULL;
        }
        // the byte is the top 8 bits of the running hash
        content.bytes[byte] = (unsigned char)(running >> 56u);
    }
    return content;
}

// The agreement of each lag of each axis, counted pair by pair with no lattice, into `reference`
static void period_host_reference(const unsigned short *volume, unsigned int rank, const unsigned long long *extent,
                                  unsigned long long *reference)
{
    unsigned long long voxels = 1ULL;
    for (unsigned int axis = 0u; axis < rank; axis += 1u)
    {
        voxels *= extent[axis];
    }
    unsigned long long first = 0ULL;
    for (unsigned int axis = 0u; axis < rank; axis += 1u)
    {
        unsigned long long stride = 1ULL;
        for (unsigned int inner = axis + 1u; inner < rank; inner += 1u)
        {
            stride *= extent[inner];
        }
        const unsigned long long lags = extent[axis] / 2ULL;
        for (unsigned long long lag = 1ULL; lag <= lags; lag += 1ULL)
        {
            unsigned long long same = 0ULL;
            for (unsigned long long voxel = 0ULL; voxel < voxels; voxel += 1ULL)
            {
                const unsigned long long along = (voxel / stride) % extent[axis];
                const int counted =
                    (along < (extent[axis] - lags)) && (volume[voxel] == volume[voxel + (lag * stride)]);
                same += (counted != 0) ? 1ULL : 0ULL;
            }
            reference[first + lag - 1ULL] = same;
        }
        first += lags;
    }
}

// One volume: the read, the direct count against the agreement, the planted periods where `expected` names them, and
// the printed measurement under `name`
static void period_host_volume(const char *name, const unsigned short *volume, unsigned int rank,
                               const unsigned long long *extent, const unsigned long long *expected)
{
    unsigned long long voxels = 1ULL;
    for (unsigned int axis = 0u; axis < rank; axis += 1u)
    {
        voxels *= extent[axis];
    }
    const unsigned long long entries = period_agreement_entries(rank, extent);
    unsigned long long *const counts = (unsigned long long *)platform_cell_cleared(
        entries, EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long *const reference = (unsigned long long *)platform_cell_cleared(
        entries, EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    PeriodMeasurement measurement;
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0u);
    PeriodRequest request;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &request, .bytes = EMBED_SIZEOF(request), .val = 0u);
    request.lanes = volume;
    request.rank = rank;
    for (unsigned int axis = 0u; axis < rank; axis += 1u)
    {
        request.extent[axis] = extent[axis];
    }
    request.draws = PERIOD_HOST_TEST_DRAWS;
    request.content = period_host_content(volume, voxels);
    request.agreement = counts;
    request.agreement_capacity = entries;
    request.measurement = &measurement;
    request.error = &error;
    const int read = (counts != EMBED_NULL) && (reference != EMBED_NULL) && (period_read(&request) == 0L);
    period_host_check(read, name);
    if (read != 0)
    {
        period_host_reference(volume, rank, extent, reference);
        period_host_check(EMBED_CALL(memor.cmp, MemoriaCfg, .src = counts, .other = reference,
                                     .bytes = (embed_word)entries * EMBED_SIZEOF(unsigned long long)) == 0,
                          "the agreement of each lag equals the direct count");
        for (unsigned int axis = 0u; (expected != EMBED_NULL) && (axis < rank); axis += 1u)
        {
            period_host_check(measurement.axis[axis].period == expected[axis], "the planted period comes back");
        }
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put(output_line, name);
        mmgr_line_ch(output_line, '\n');
        (void)period_print(&measurement, output_line);
        platform_line_out_ended();
    }
    platform_cell_released(counts, platform_place_g_program_owner);
    platform_cell_released(reference, platform_place_g_program_owner);
}

int program_main(int count, char **arguments)
{
    (void)count;
    (void)arguments;
    // the cells of the body, taken once for the largest volume, as the device test takes them
    EngineError reserve_error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &reserve_error, .bytes = EMBED_SIZEOF(reserve_error), .val = 0u);
    period_host_check(period_reserve(24ULL * 64ULL * 64ULL, 0ULL, &reserve_error),
                      "the test reserves the cells once, at its largest volume");
    static unsigned short line_volume[4096];
    for (unsigned int at = 0u; at < 4096u; at += 1u)
    {
        line_volume[at] = (unsigned short)(at % 7u);
    }
    const unsigned long long line_extent[1] = {4096ULL};
    const unsigned long long line_expected[1] = {7ULL};
    period_host_volume("one axis, period 7", line_volume, 1u, line_extent, line_expected);

    static unsigned short block_volume[24u * 48u * 60u];
    for (unsigned int z = 0u; z < 24u; z += 1u)
    {
        for (unsigned int y = 0u; y < 48u; y += 1u)
        {
            for (unsigned int x = 0u; x < 60u; x += 1u)
            {
                // at max 11 + 12 * 4 + 60 * 47, below 65536
                block_volume[(((z * 48u) + y) * 60u) + x] = (unsigned short)((x % 12u) + (12u * (z % 5u)) + (60u * y));
            }
        }
    }
    const unsigned long long block_extent[3] = {24ULL, 48ULL, 60ULL};
    const unsigned long long block_expected[3] = {5ULL, 0ULL, 12ULL};
    period_host_volume("three axes, periods 5 in z and 12 in x, none in y", block_volume, 3u, block_extent,
                       block_expected);

    static unsigned short smooth_volume[24u * 64u * 64u];
    for (unsigned int z = 0u; z < 24u; z += 1u)
    {
        for (unsigned int y = 0u; y < 64u; y += 1u)
        {
            for (unsigned int x = 0u; x < 64u; x += 1u)
            {
                // at max 64 + 64 + 2 * 24 + 63, below 65536
                smooth_volume[(((z * 64u) + y) * 64u) + x] =
                    (unsigned short)(x + y + (2u * z) + (unsigned int)(period_host_next() % 64ULL));
            }
        }
    }
    const unsigned long long smooth_extent[3] = {24ULL, 64ULL, 64ULL};
    period_host_volume("a smooth ramp and noise", smooth_volume, 3u, smooth_extent, EMBED_NULL);

    PeriodMeasurement measurement;
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0u);
    PeriodRequest request;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &request, .bytes = EMBED_SIZEOF(request), .val = 0u);
    request.rank = 1u;
    request.extent[0] = 16ULL;
    request.draws = 1ULL;
    request.measurement = &measurement;
    request.error = &error;
    period_host_check((period_read(&request) == PERIOD_ERROR) && (error.type == ENGINE_ERROR_REQUEST) &&
                          (error.module == ENGINE_MODULE_PERIOD),
                      "a request with no lanes fails");

    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  period host test: ");
    mmgr_line_decimal(output_line, s_host_test.checks, 1u);
    mmgr_line_put(output_line, " checks, ");
    mmgr_line_decimal(output_line, s_host_test.failed, 1u);
    mmgr_line_put(output_line, " failed\n");
    platform_line_out_ended();
    return (s_host_test.failed == 0u) ? 0 : 1;
}

// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// platform_device_close_test.cu: the close of the platform while a kernel still runs on the GPU (platform_device.cu).
// The program launches one thread that runs for most of a second, and no call waits for it. The program then ends.
//
// The close must wait for that thread before the pool of the host frees its pages. The hook of this program goes in
// before the device opens. The last hook runs first, and thus this hook runs after the hook of the device. It checks
// that the thread had its full time. It then opens the device again and crosses bytes through the new staging region.
#include "../../../../includes/platform/platform.h"
#include "../../../../includes/platform/platform_device.h"
#include "../../../../includes/platform/platform_places.h"

#include "memoria_operor/memoria_operor.h"

// the bytes of the crossing, more than two pieces of the staging region and no whole count of them
#define CLOSE_TEST_BYTES ((5ULL << 19u) + 3ULL)
#define CLOSE_TEST_PLACE 3u

// The cycles that the thread runs for, and the least time that they take on a device under 5 GHz. They end before
// the 2 seconds after which Windows resets a device
#define CLOSE_TEST_CYCLES 1500000000LL
#define CLOSE_TEST_LEAST_NS 300000000ULL

extern "C" unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 26u;
}

static unsigned long long s_launched_ns;

// one thread that runs for CLOSE_TEST_CYCLES
PLATFORM_DEVICE_KERNEL(close_test_held, unsigned long long cycles)
#if defined(__CUDACC__)
{
    const long long start = clock64();
    while ((unsigned long long)(clock64() - start) < cycles)
    {
    }
}
#endif

static unsigned int close_test_check(int passed, const char *name)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, (passed != 0) ? "  pass " : "  FAIL ");
    mmgr_line_put(output_line, name);
    mmgr_line_put(output_line, "\n");
    platform_line_out_ended();
    return (passed != 0) ? 0u : 1u;
}

// A pattern crossed into a cell of the device and out again. 1 where every byte comes back
static int close_test_crossed(void)
{
    unsigned char *const sent =
        (unsigned char *)platform_cell_taken(CLOSE_TEST_BYTES, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *const back = (unsigned char *)platform_cell_cleared(
        CLOSE_TEST_BYTES, 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    void *cell = EMBED_NULL;
    int whole = (sent != EMBED_NULL) && (back != EMBED_NULL) &&
                platform_device_room_taken(CLOSE_TEST_BYTES, CLOSE_TEST_PLACE, 1, &cell);
    for (unsigned long long at = 0ULL; (whole != 0) && (at < CLOSE_TEST_BYTES); at += 1ULL)
    {
        // Explicit cast keeps the low byte of a product that differs from piece to piece
        sent[at] = (unsigned char)((at * 2654435761ULL) >> 13u);
    }
    whole = whole && platform_device_crossed_into(cell, sent, CLOSE_TEST_BYTES) &&
            platform_device_crossed_out(back, cell, CLOSE_TEST_BYTES) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = back, .other = sent, .bytes = CLOSE_TEST_BYTES) == 0);
    platform_device_given(cell, CLOSE_TEST_PLACE);
    platform_cell_released(back, platform_place_g_program_owner);
    platform_cell_released(sent, platform_place_g_program_owner);
    return whole;
}

// the hook that runs after the hook of the device
static void close_test_after(void)
{
    const unsigned long long ran_ns = platform_clock_ns() - s_launched_ns;
    unsigned int failed = close_test_check(ran_ns >= CLOSE_TEST_LEAST_NS, "the close waits for the kernel that runs");
    failed += close_test_check(close_test_crossed(), "the device opens again after a close and crosses its bytes");
    if (failed != 0u)
    {
        platform_line_flushed();
        platform_process_aborted();
    }
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    unsigned int failed = close_test_check(platform_at_close(close_test_after), "the hook goes in before the device");
    failed += close_test_check(close_test_crossed(), "a crossing of more than one piece comes back whole");
    s_launched_ns = platform_clock_ns();
    PLATFORM_DEVICE_LAUNCH(close_test_held, 1, 1, 0u, (unsigned long long)CLOSE_TEST_CYCLES);
    return (failed == 0u) ? 0 : 1;
}

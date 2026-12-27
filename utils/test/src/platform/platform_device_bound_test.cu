// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// platform_device_bound_test.cu: a crossing that passes the bound of its wait (platform_device.h) on the GPU. The
// program declares a short bound. One thread of the device holds the launches for longer than the bound, and then
// writes a pattern into a cell. The host crosses the cell out behind that launch.
//
// The wait passes its bound, and the call must refuse the crossing. The caller gives its bytes back after a refusal.
// Thus the copy must not write them, at the refusal or later. The copy goes through the staging region alone.
//
// The first crossing goes into bytes that the program pinned, and the second into bytes that no call pinned. The host
// reads its own fill after each refusal, and again once the device is idle. A third crossing has no launch before
// it. It must bring back the whole pattern
#include "../../../../includes/platform/platform.h"
#include "../../../../includes/platform/platform_device.h"
#include "../../../../includes/platform/platform_places.h"

#include "memoria_operor/memoria_operor.h"

// the bytes of the crossing, and the owner that the cell of the device counts to
#define BOUND_TEST_BYTES (4ULL << 20u)
#define BOUND_TEST_PLACE 3u

// The cycles that the thread holds the launches for. They pass the bound on each clock of a device under 7 GHz, and
// they end before the 2 seconds after which Windows resets a device
#define BOUND_TEST_CYCLES 1500000000LL

// the value of each byte of the pattern, which no fill of the host writes
#define BOUND_TEST_VALUE 0x5Au

// the value of each byte that the host fills its own bytes with before a crossing
#define BOUND_TEST_KEPT 0xA5u

// the bound of each wait of the program, 200 ms
extern "C" unsigned long long device_wait_ns(void)
{
    return 200000000ULL;
}

// the pool of the host: the two host copies of the crossing, with room beside them
extern "C" unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 26u;
}

// one thread: it waits for BOUND_TEST_CYCLES, then writes the pattern into the cell
PLATFORM_DEVICE_KERNEL(bound_test_held, unsigned char *cell)
#if defined(__CUDACC__)
{
    const long long start = clock64();
    while ((clock64() - start) < BOUND_TEST_CYCLES)
    {
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = cell, .bytes = BOUND_TEST_BYTES, .val = BOUND_TEST_VALUE);
}
#endif

// The bytes at `back` set to the bytes at `kept`, the thread that waits launched, and the cell crossed out behind it.
// `crossed` takes the answer of the crossing. 1 where `back` still has the bytes of `kept`, after the call and once
// the device is idle
static int bound_test_kept(unsigned char *back, const unsigned char *kept, unsigned char *cell, int *crossed)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = back, .src = kept, .bytes = BOUND_TEST_BYTES);
    PLATFORM_DEVICE_LAUNCH(bound_test_held, 1, 1, 0u, cell);
    *crossed = platform_device_crossed_out(back, cell, BOUND_TEST_BYTES);
    const int at_refusal =
        EMBED_CALL(memor.cmp, MemoriaCfg, .src = back, .other = kept, .bytes = BOUND_TEST_BYTES) == 0;
    return platform_device_waited() && at_refusal &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = back, .other = kept, .bytes = BOUND_TEST_BYTES) == 0);
}

// a check that fails writes its name. 1 where it failed
static unsigned int bound_test_check(int passed, const char *name)
{
    if (passed == 0)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  FAIL ");
        mmgr_line_put(output_line, name);
        mmgr_line_put(output_line, "\n");
        platform_line_out_ended();
    }
    return (passed == 0) ? 1u : 0u;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    unsigned char *const back =
        (unsigned char *)platform_cell_taken(BOUND_TEST_BYTES, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *const expected =
        (unsigned char *)platform_cell_taken(BOUND_TEST_BYTES, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    void *device = EMBED_NULL;
    const int taken = (back != EMBED_NULL) && (expected != EMBED_NULL) &&
                      platform_device_room_taken(BOUND_TEST_BYTES, BOUND_TEST_PLACE, 1, &device);
    unsigned int failed = bound_test_check(taken, "the host and the device give the cells of the crossing");
    if (taken)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = expected, .bytes = BOUND_TEST_BYTES, .val = BOUND_TEST_KEPT);
        // Explicit cast takes the address of the cell as its bytes
        unsigned char *const cell = (unsigned char *)device;
        int crossed = 0;
        failed += bound_test_check(platform_device_host_pinned(back, BOUND_TEST_BYTES), "the driver pins the bytes");
        const int pinned_kept = bound_test_kept(back, expected, cell, &crossed);
        failed += bound_test_check(crossed == 0, "a crossing into pinned bytes that passes its bound is refused");
        failed += bound_test_check(pinned_kept, "a refused crossing does not write the pinned bytes");
        failed += bound_test_check(platform_device_host_unpinned(back), "the driver unpins the bytes");
        const int unpinned_kept = bound_test_kept(back, expected, cell, &crossed);
        failed += bound_test_check(crossed == 0, "a crossing into unpinned bytes that passes its bound is refused");
        failed += bound_test_check(unpinned_kept, "a refused crossing does not write the unpinned bytes");
        EMBED_CALL(memor.set, MemoriaCfg, .dst = expected, .bytes = BOUND_TEST_BYTES, .val = BOUND_TEST_VALUE);
        failed += bound_test_check(
            platform_device_crossed_out(back, cell, BOUND_TEST_BYTES) &&
                (EMBED_CALL(memor.cmp, MemoriaCfg, .src = back, .other = expected, .bytes = BOUND_TEST_BYTES) == 0),
            "a crossing after the refusals brings back the whole pattern");
        platform_device_given(device, BOUND_TEST_PLACE);
    }
    platform_cell_released(expected, platform_place_g_program_owner);
    platform_cell_released(back, platform_place_g_program_owner);
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  platform device bound test: 8 checks, ");
    mmgr_line_decimal(output_line, failed, 1u);
    mmgr_line_put(output_line, " failed\n");
    platform_line_out_ended();
    return (failed == 0u) ? 0 : 1;
}

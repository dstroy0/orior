// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// platform_device_bound_test.cu: a crossing that passes the bound of its wait (platform_device.h) on the GPU. The
// program declares a short bound. One thread of the device holds the launches for longer than the bound, and then
// writes a pattern into a cell. The host crosses the cell out behind that launch.
//
// The first crossing goes into pinned bytes. The driver gives control back before that copy ends, and so the wait
// passes its bound. The call must refuse the crossing. The caller gives the bytes back after a refusal, and thus the
// copy must end before the call returns. The host reads the whole pattern straight after the refusal.
//
// The second crossing goes into bytes that no call pinned. The host must read the whole pattern after that call too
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

// the bound of each wait of the program, 200 ms
extern "C" const unsigned long long g_device_wait_ns = 200000000ULL;

// the pool of the host: the two host copies of the crossing, with room beside them
extern "C" const unsigned long long g_program_pool_bytes = 1ULL << 26u;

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

// The bytes at `back` set to 0, the thread that waits launched, and the cell crossed out behind it. `crossed` takes the answer of
// the crossing. 1 where the bytes at `back` are those at `expected` straight after the call
static int bound_test_crossed(unsigned char *back, const unsigned char *expected, unsigned char *cell, int *crossed)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = back, .bytes = BOUND_TEST_BYTES, .val = 0);
    PLATFORM_DEVICE_LAUNCH(bound_test_held, 1, 1, 0u, cell);
    *crossed = platform_device_crossed_out(back, cell, BOUND_TEST_BYTES);
    return EMBED_CALL(memor.cmp, MemoriaCfg, .src = back, .other = expected, .bytes = BOUND_TEST_BYTES) == 0;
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
    unsigned char *const back = (unsigned char *)platform_cell_taken(BOUND_TEST_BYTES, platform_place_g_program_owner,
                                                                     PLATFORM_TIER_TEMPORARY);
    unsigned char *const expected = (unsigned char *)platform_cell_taken(
        BOUND_TEST_BYTES, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    void *device = NULL;
    const int taken = (back != NULL) && (expected != NULL) &&
                      platform_device_room_taken(BOUND_TEST_BYTES, BOUND_TEST_PLACE, 1, &device);
    unsigned int failed = bound_test_check(taken, "the host and the device give the cells of the crossing");
    if (taken)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = expected, .bytes = BOUND_TEST_BYTES, .val = BOUND_TEST_VALUE);
        // Explicit cast takes the address of the cell as its bytes
        unsigned char *const cell = (unsigned char *)device;
        int crossed = 0;
        failed += bound_test_check(platform_device_host_pinned(back, BOUND_TEST_BYTES), "the driver pins the bytes");
        const int pinned_whole = bound_test_crossed(back, expected, cell, &crossed);
        failed += bound_test_check(crossed == 0, "a crossing into pinned bytes that passes its bound is refused");
        failed += bound_test_check(pinned_whole, "the copy engines are done with the pinned bytes at the refusal");
        failed += bound_test_check(platform_device_host_unpinned(back), "the driver unpins the bytes");
        const int unpinned_whole = bound_test_crossed(back, expected, cell, &crossed);
        failed += bound_test_check(unpinned_whole, "the copy is done with the unpinned bytes as the call returns");
        failed += bound_test_check(platform_device_waited(), "the device takes work after the crossings");
        platform_device_given(device, BOUND_TEST_PLACE);
    }
    platform_cell_released(expected, platform_place_g_program_owner);
    platform_cell_released(back, platform_place_g_program_owner);
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  platform device bound test: 7 checks, ");
    mmgr_line_decimal(output_line, failed, 1u);
    mmgr_line_put(output_line, " failed\n");
    platform_line_out_ended();
    return (failed == 0u) ? 0 : 1;
}

// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// atomic_device_test.cu: embedded_types' atomics on the GPU and on the host side of one C++ unit. Every thread of a
// grid adds to one counter in global memory, every thread of a block adds to its block's counter in shared memory, and
// the grid's threads claim slots by compare-and-swap, each slot taken once; a count short of the threads times the
// rounds is an add two threads made at once, and a slot claimed twice is a swap that did not compare. The host pass of
// the same unit runs the same operations once, so the host arm compiles as C++ beside the device arm
#include "../../../../includes/platform/platform.h"
#include "../../../../includes/platform/platform_device.h"
#include "embed_atomic.h"

// the grid the global case runs, the rounds each thread adds for, the threads of a block in the shared case, and the
// places the claiming case contends for
#define ATOMIC_BLOCKS 64u
#define ATOMIC_BLOCK_THREADS 128u
#define ATOMIC_ROUNDS 16u
#define ATOMIC_SLOTS 4096u

static unsigned int s_checks;
static unsigned int s_failed;

// one check made, printed as it passes or fails
static void atomic_check(bool passed, const char *what)
{
    s_checks += 1u;
    s_failed += passed ? 0u : 1u;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put(output_line, passed ? "ok  " : "FAIL");
        mmgr_line_put(output_line, " ");
        mmgr_line_put(output_line, what);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

// every thread of the grid adds one to the 32-bit counter and three to the 64-bit counter ATOMIC_ROUNDS times
PLATFORM_DEVICE_KERNEL(atomic_global_kernel, embed_atomic_u32 *count, embed_atomic_u64 *wide)
#if defined(__CUDACC__)
{
    for (unsigned int step = 0u; step < ATOMIC_ROUNDS; step += 1u)
    {
        (void)EMBED_CALL(embed_atomic_u32_fetch_add, EmbedAtomicU32FetchAddCfg, count, 1u);
        (void)EMBED_CALL(embed_atomic_u64_fetch_add, EmbedAtomicU64FetchAddCfg, wide, 3u);
    }
}
#endif

// each block's threads add one to the block's counter in shared memory ATOMIC_ROUNDS times, and the block's first
// thread writes the count out
PLATFORM_DEVICE_KERNEL(atomic_shared_kernel, unsigned int *counts)
#if defined(__CUDACC__)
{
    __shared__ embed_atomic_u32 count;
    if (threadIdx.x == 0u)
    {
        EMBED_CALL(embed_atomic_u32_store, EmbedAtomicU32StoreCfg, &count, 0u);
    }
    __syncthreads();
    for (unsigned int step = 0u; step < ATOMIC_ROUNDS; step += 1u)
    {
        (void)EMBED_CALL(embed_atomic_u32_fetch_add, EmbedAtomicU32FetchAddCfg, &count, 1u);
    }
    __syncthreads();
    if (threadIdx.x == 0u)
    {
        counts[blockIdx.x] = EMBED_CALL(embed_atomic_u32_load, EmbedAtomicU32LoadCfg, &count);
    }
}
#endif

// every thread of the grid tries every place, taking it by a swap from 0 to its own number plus one, and counts the
// places it won into its own entry
PLATFORM_DEVICE_KERNEL(atomic_claim_kernel, embed_atomic_u32 *slots, unsigned int *won)
#if defined(__CUDACC__)
{
    const unsigned int thread = (blockIdx.x * blockDim.x) + threadIdx.x;
    unsigned int taken = 0u;
    for (unsigned int at = 0u; at < ATOMIC_SLOTS; at += 1u)
    {
        embed_u32 free_slot = 0u;
        if (EMBED_CALL(embed_atomic_u32_swap_if, EmbedAtomicU32SwapIfCfg, &slots[at], &free_slot, thread + 1u))
        {
            taken += 1u;
        }
    }
    won[thread] = taken;
}
#endif

// the global case: true where the grid ran
static bool atomic_global(void)
{
    embed_atomic_u32 *count = nullptr;
    embed_atomic_u64 *wide = nullptr;
    bool ran = (platform_device_room_taken(EMBED_SIZEOF(*count), platform_place_g_program_owner, 1, (void **)&count)) &&
               (platform_device_room_taken(EMBED_SIZEOF(*wide), platform_place_g_program_owner, 1, (void **)&wide)) &&
               (platform_device_filled(count, (unsigned char)(0), EMBED_SIZEOF(*count))) &&
               (platform_device_filled(wide, (unsigned char)(0), EMBED_SIZEOF(*wide)));
    if (ran)
    {
        PLATFORM_DEVICE_LAUNCH(atomic_global_kernel, ATOMIC_BLOCKS, ATOMIC_BLOCK_THREADS, 0u, count, wide);
        ran = platform_device_waited();
    }
    embed_atomic_u32 counted = EMBED_ATOMIC_INIT(0u);
    embed_atomic_u64 counted_wide = EMBED_ATOMIC_INIT(0u);
    ran = ran && (platform_device_crossed_out(&counted, count, EMBED_SIZEOF(counted))) &&
          (platform_device_crossed_out(&counted_wide, wide, EMBED_SIZEOF(counted_wide)));
    atomic_check(ran, "the grid adding to two counters in global memory runs to its end");
    atomic_check(EMBED_CALL(embed_atomic_u32_load, EmbedAtomicU32LoadCfg, &counted) ==
                     (ATOMIC_BLOCKS * ATOMIC_BLOCK_THREADS * ATOMIC_ROUNDS),
                 "every add the grid made to the 32-bit counter is counted");
    atomic_check(EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &counted_wide) ==
                     ((embed_u64)ATOMIC_BLOCKS * ATOMIC_BLOCK_THREADS * ATOMIC_ROUNDS * 3u),
                 "every add the grid made to the 64-bit counter is counted");
    platform_device_given(count, platform_place_g_program_owner);
    platform_device_given(wide, platform_place_g_program_owner);
    return ran;
}

// the shared case: true where the grid ran
static bool atomic_shared(void)
{
    unsigned int *counts = nullptr;
    bool ran = platform_device_room_taken(ATOMIC_BLOCKS * EMBED_SIZEOF(*counts), platform_place_g_program_owner, 1,
                                          (void **)&counts);
    if (ran)
    {
        PLATFORM_DEVICE_LAUNCH(atomic_shared_kernel, ATOMIC_BLOCKS, ATOMIC_BLOCK_THREADS, 0u, counts);
        ran = platform_device_waited();
    }
    unsigned int counted[ATOMIC_BLOCKS] = {0u};
    ran = ran && (platform_device_crossed_out(counted, counts, EMBED_SIZEOF(counted)));
    atomic_check(ran, "each block adding to its counter in shared memory runs to its end");
    unsigned int whole = 0u;
    for (unsigned int block = 0u; block < ATOMIC_BLOCKS; block += 1u)
    {
        whole += (counted[block] == (ATOMIC_BLOCK_THREADS * ATOMIC_ROUNDS)) ? 1u : 0u;
    }
    atomic_check(whole == ATOMIC_BLOCKS, "every block counts every add its threads made");
    platform_device_given(counts, platform_place_g_program_owner);
    return ran;
}

// the claiming case: true where the grid ran
static bool atomic_claim(void)
{
    const unsigned int threads = ATOMIC_BLOCKS * ATOMIC_BLOCK_THREADS;
    embed_atomic_u32 *slots = nullptr;
    unsigned int *won = nullptr;
    bool ran =
        (platform_device_room_taken(ATOMIC_SLOTS * EMBED_SIZEOF(*slots), platform_place_g_program_owner, 1,
                                    (void **)&slots)) &&
        (platform_device_room_taken(threads * EMBED_SIZEOF(*won), platform_place_g_program_owner, 1, (void **)&won)) &&
        (platform_device_filled(slots, (unsigned char)(0), ATOMIC_SLOTS * EMBED_SIZEOF(*slots)));
    if (ran)
    {
        PLATFORM_DEVICE_LAUNCH(atomic_claim_kernel, ATOMIC_BLOCKS, ATOMIC_BLOCK_THREADS, 0u, slots, won);
        ran = platform_device_waited();
    }
    static unsigned int taken[ATOMIC_BLOCKS * ATOMIC_BLOCK_THREADS];
    static embed_atomic_u32 holders[ATOMIC_SLOTS];
    ran = ran && (platform_device_crossed_out(taken, won, EMBED_SIZEOF(taken))) &&
          (platform_device_crossed_out(holders, slots, EMBED_SIZEOF(holders)));
    atomic_check(ran, "the grid claiming slots by compare-and-swap runs to its end");
    unsigned int whole = 0u;
    for (unsigned int thread = 0u; thread < threads; thread += 1u)
    {
        whole += taken[thread];
    }
    atomic_check(whole == ATOMIC_SLOTS, "the slots won add up to the slots, each claimed once");
    unsigned int held = 0u;
    for (unsigned int at = 0u; at < ATOMIC_SLOTS; at += 1u)
    {
        const embed_u32 holder = EMBED_CALL(embed_atomic_u32_load, EmbedAtomicU32LoadCfg, &holders[at]);
        held += ((holder >= 1u) && (holder <= threads)) ? 1u : 0u;
    }
    atomic_check(held == ATOMIC_SLOTS, "every slot holds one thread's number");
    platform_device_given(slots, platform_place_g_program_owner);
    platform_device_given(won, platform_place_g_program_owner);
    return ran;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    // the host arm of this C++ unit: the same operations once
    embed_atomic_u32 host = EMBED_ATOMIC_INIT(5u);
    embed_u32 expected = 5u;
    const bool swapped = EMBED_CALL(embed_atomic_u32_swap_if, EmbedAtomicU32SwapIfCfg, &host, &expected, 7u);
    const embed_u32 before = EMBED_CALL(embed_atomic_u32_fetch_add, EmbedAtomicU32FetchAddCfg, &host, 1u);
    atomic_check(swapped && (before == 7u) && (EMBED_CALL(embed_atomic_u32_load, EmbedAtomicU32LoadCfg, &host) == 8u),
                 "the host arm swaps, adds and reads a word in a C++ unit");
    atomic_check((EMBED_SIZEOF(embed_atomic_u32) == 4u) && (EMBED_SIZEOF(embed_atomic_u64) == 8u),
                 "the words are 32 and 64 bits on the host");
    (void)atomic_global();
    (void)atomic_shared();
    (void)atomic_claim();
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "test exit ");
        mmgr_line_decimal_signed(output_line, (s_failed == 0u) ? 0 : 1);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}

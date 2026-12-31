// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// The kernels of a source on the host, with no device. The host pass of a suite includes this file, then
// host_kernel_begun.h, the wrapper of its source, and host_kernel_ended.h. The kernels between the two compile as plain
// C++, and a launch runs each of its threads in turn. A job kernel runs as a grid of one thread, whose sync has nothing
// to wait for. A kernel whose threads meet at __syncthreads needs a function of the suite in its place.
//
// The order of the includes decides what the source calls. A suite thus holds clang-format off around them.
//
// A suite sets HOST_KERNEL_STORE_WORDS before the include. That is the room of the cells of its device, in words of 64
// bits.
#ifndef HOST_KERNEL_H
#define HOST_KERNEL_H

#include "memoria_operor/memoria_operor.h"
#include "platform/platform_device.h"
#include "unity.h"

// the runner of a suite includes this file too, and takes no cell
#if !defined(HOST_KERNEL_STORE_WORDS)
#define HOST_KERNEL_STORE_WORDS 1u
#endif

struct HostKernelPlace
{
    unsigned int x;
};

struct HostKernelState
{
    HostKernelPlace block;
    HostKernelPlace thread;
    HostKernelPlace threads;
    unsigned long long store_words;
    // the cells that the source asked for, and the calls that gave them back
    unsigned int cells;
    unsigned int given;
    // the cell that the device refuses, counted from 1, or 0 for none
    unsigned int cell_refused;
    unsigned int launches;
    // the launch that the driver refuses, counted from 1, or 0 for none
    unsigned int launch_refused;
    int job;
    int refused;
};

static HostKernelState s_host_kernel;
static unsigned long long s_host_kernel_store[HOST_KERNEL_STORE_WORDS];

struct HostKernelGrid
{
    unsigned long long thread_rank() const
    {
        return 0ULL;
    }
    unsigned long long size() const
    {
        return 1ULL;
    }
    void sync() const
    {
    }
};

static inline void host_kernel_reset(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_host_kernel, .bytes = EMBED_SIZEOF(s_host_kernel), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_host_kernel_store, .bytes = EMBED_SIZEOF(s_host_kernel_store), .val = 0);
}

// the driver refuses a launch of no block, and the next wait fails
template <typename Kernel, typename... Arguments>
static void host_kernel_launched(Kernel kernel, unsigned int blocks, unsigned int threads, Arguments... arguments)
{
    HostKernelState *const state = &s_host_kernel;
    state->launches += 1u;
    if ((blocks == 0u) || (state->launches == state->launch_refused))
    {
        state->refused = 1;
        return;
    }
    const unsigned int each = (state->job != 0) ? 1u : threads;
    state->threads.x = each;
    for (state->block.x = 0u; state->block.x < blocks; state->block.x += 1u)
    {
        for (state->thread.x = 0u; state->thread.x < each; state->thread.x += 1u)
        {
            kernel(arguments...);
        }
    }
}

static inline int host_kernel_waited(void)
{
    return (s_host_kernel.refused == 0) ? 1 : 0;
}

template <typename Launch> static int host_kernel_job_ran(Launch launch)
{
    s_host_kernel.job = 1;
    launch(1u);
    s_host_kernel.job = 0;
    return host_kernel_waited();
}

template <typename Word> static Word host_kernel_least(Word *cell, Word value)
{
    const Word was = *cell;
    *cell = (value < was) ? value : was;
    return was;
}

template <typename Word> static Word host_kernel_most(Word *cell, Word value)
{
    const Word was = *cell;
    *cell = (value > was) ? value : was;
    return was;
}

template <typename Word> static Word host_kernel_added(Word *cell, Word value)
{
    const Word was = *cell;
    *cell = was + value;
    return was;
}

static inline int host_kernel_room(const void *from, unsigned long long bytes, void **cell)
{
    HostKernelState *const state = &s_host_kernel;
    state->cells += 1u;
    if (state->cells == state->cell_refused)
    {
        return 0;
    }
    const unsigned long long words = (bytes / 8ULL) + (((bytes % 8ULL) != 0ULL) ? 1ULL : 0ULL);
    TEST_ASSERT_LESS_OR_EQUAL_UINT64(HOST_KERNEL_STORE_WORDS - state->store_words, words);
    *cell = &s_host_kernel_store[state->store_words];
    state->store_words += words;
    if ((from != EMBED_NULL) && (bytes != 0ULL))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = *cell, .src = from, .bytes = (embed_word)bytes);
    }
    return 1;
}

static inline int host_kernel_crossed(void *into, const void *from, unsigned long long bytes)
{
    if (bytes != 0ULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = into, .src = from, .bytes = (embed_word)bytes);
    }
    return 1;
}

static inline int host_kernel_cleared(void *cell, unsigned long long bytes)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = cell, .bytes = (embed_word)bytes, .val = 0);
    return 1;
}

#endif

// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_max_tree_select.cu: the order of the selected voxels, sorted by the kernels against the host order, with no
// device. The host pass of the suite compiles the kernels as plain C++ and runs each thread of a launch in turn. The
// threads of the count kernel meet at a barrier, and a function of the suite counts in its place. The device pass
// compiles the source alone.
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"
#include "platform/platform_device.h"
#include "src/cu/engine/engine_config.h"
#include "src/cu/engine/nbody/max_tree/max_tree.h"
#include "src/cu/engine/nbody/max_tree/max_tree_device_internal.h"
#include "unity.h"

#if defined(__CUDACC__)
#include "engine/nbody/max_tree/max_tree_select_wrap.cu"
#else

// three blocks of voxels, the last of them part full
#define SELECT_TEST_DEPTH 5u
#define SELECT_TEST_HEIGHT 9u
#define SELECT_TEST_WIDTH 13u
#define SELECT_TEST_VOXELS (SELECT_TEST_DEPTH * SELECT_TEST_HEIGHT * SELECT_TEST_WIDTH)
#define SELECT_TEST_STORE_WORDS 16384u

struct SelectTestPlace
{
    unsigned int x;
};

static SelectTestPlace s_block;
static SelectTestPlace s_thread;
static const SelectTestPlace s_threads = {MAX_TREE_BLOCK};

static unsigned long long s_store[SELECT_TEST_STORE_WORDS];
static unsigned long long s_store_words;
static unsigned int s_cells;
static unsigned int s_given;
// the cell that the device refuses, counted from 1, or 0 for none
static unsigned int s_cell_refused;
static int s_refused;
// the crossing out that swaps the first two words of its cell, counted from 1, or 0 for none
static int s_swapped;

static int select_test_room(const void *from, unsigned long long bytes, void **cell)
{
    s_cells += 1u;
    if (s_cells == s_cell_refused)
    {
        return 0;
    }
    *cell = &s_store[s_store_words];
    s_store_words += (bytes + 7ULL) / 8ULL;
    TEST_ASSERT_LESS_OR_EQUAL_UINT64(SELECT_TEST_STORE_WORDS, s_store_words);
    if (from != EMBED_NULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = *cell, .src = from, .bytes = (embed_word)bytes);
    }
    return 1;
}

static int select_test_copied(void *into, const void *from, unsigned long long bytes)
{
    if (bytes != 0ULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = into, .src = from, .bytes = (embed_word)bytes);
    }
    return 1;
}

// the driver refuses a launch of no block, and the next wait fails
static int select_test_blocks(unsigned int blocks)
{
    s_refused = (blocks == 0u) ? 1 : s_refused;
    return (blocks != 0u) ? 1 : 0;
}

template <typename Kernel, typename... Arguments>
static void select_test_launched(Kernel kernel, unsigned int blocks, Arguments... arguments)
{
    if (select_test_blocks(blocks) == 0)
    {
        return;
    }
    for (s_block.x = 0u; s_block.x < blocks; s_block.x += 1u)
    {
        for (s_thread.x = 0u; s_thread.x < MAX_TREE_BLOCK; s_thread.x += 1u)
        {
            kernel(arguments...);
        }
    }
}

// The voxels of each block of the order, counted by the byte of their key. A greater byte has a lower bucket
static void select_test_counted(unsigned int blocks, const unsigned int *residual, unsigned int *order,
                                unsigned int selected, unsigned int at, unsigned int *counts)
{
    if (select_test_blocks(blocks) == 0)
    {
        return;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = counts,
               .bytes = (embed_word)blocks * MAX_TREE_BUCKETS * EMBED_SIZEOF(unsigned int), .val = 0);
    for (unsigned int index = 0u; index < selected; index += 1u)
    {
        const unsigned char *const key =
            (const unsigned char *)&residual[(embed_word)order[index] * ENGINE_RESIDUAL_LIMBS];
        counts[((index / MAX_TREE_BLOCK) * MAX_TREE_BUCKETS) + (255u - key[at])] += 1u;
    }
}

static int select_test_waited(void)
{
    return (s_refused == 0) ? 1 : 0;
}

static int select_test_crossed_out(void *into, const void *from, unsigned long long bytes)
{
    (void)select_test_copied(into, from, bytes);
    if (s_swapped == 1)
    {
        unsigned int *const words = (unsigned int *)into;
        const unsigned int first = words[0];
        words[0] = words[1];
        words[1] = first;
    }
    s_swapped -= (s_swapped > 0) ? 1 : 0;
    return 1;
}

#pragma push_macro("PLATFORM_DEVICE_KERNEL")
#pragma push_macro("PLATFORM_DEVICE_LAUNCH")
#undef PLATFORM_DEVICE_KERNEL
#undef PLATFORM_DEVICE_LAUNCH
#define PLATFORM_DEVICE_KERNEL(name_, ...) extern "C" void name_(__VA_ARGS__)
#define SELECT_TEST_max_tree_select_kernel(blocks_, ...)                                                               \
    select_test_launched(max_tree_select_kernel, (blocks_), __VA_ARGS__)
#define SELECT_TEST_max_tree_gather_kernel(blocks_, ...)                                                               \
    select_test_launched(max_tree_gather_kernel, (blocks_), __VA_ARGS__)
#define SELECT_TEST_max_tree_scatter_kernel(blocks_, ...)                                                              \
    select_test_launched(max_tree_scatter_kernel, (blocks_), __VA_ARGS__)
#define SELECT_TEST_max_tree_count_kernel(blocks_, ...) select_test_counted((blocks_), __VA_ARGS__)
#define PLATFORM_DEVICE_LAUNCH(kernel_, blocks_, threads_, shared_bytes_, ...)                                         \
    SELECT_TEST_##kernel_((blocks_), __VA_ARGS__)
#define __CUDACC__
#define __shared__ static
#define __syncthreads() ((void)0)
#define atomicAdd(cell_, value_) (*(cell_) += (value_))
#define blockIdx s_block
#define blockDim s_threads
#define threadIdx s_thread
#define platform_device_waited() select_test_waited()
#define tessera_job_cells_in(cells_, from_, bytes_, cell_) select_test_room((from_), (bytes_), (cell_))
#define tessera_job_cells_room(cells_, bytes_, cell_) select_test_room(EMBED_NULL, (bytes_), (cell_))
#define tessera_job_cells_given(cells_) (s_given += 1u)
#define tessera_job_crossed_into(cell_, from_, bytes_) select_test_copied((cell_), (from_), (bytes_))
#define tessera_job_crossed_out(into_, cell_, bytes_) select_test_crossed_out((into_), (cell_), (bytes_))
#include "engine/nbody/max_tree/max_tree_select_wrap.cu"
#undef tessera_job_crossed_out
#undef tessera_job_crossed_into
#undef tessera_job_cells_given
#undef tessera_job_cells_room
#undef tessera_job_cells_in
#undef platform_device_waited
#undef threadIdx
#undef blockDim
#undef blockIdx
#undef atomicAdd
#undef __syncthreads
#undef __shared__
#undef __CUDACC__
#pragma pop_macro("PLATFORM_DEVICE_LAUNCH")
#pragma pop_macro("PLATFORM_DEVICE_KERNEL")

static unsigned int s_residual[SELECT_TEST_VOXELS * ENGINE_RESIDUAL_LIMBS];
static EngineError s_error;

static int agrees(void)
{
    return max_tree_order_agrees(s_residual, SELECT_TEST_DEPTH, SELECT_TEST_HEIGHT, SELECT_TEST_WIDTH, &s_error);
}

void setUp(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_store, .bytes = EMBED_SIZEOF(s_store), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_residual, .bytes = EMBED_SIZEOF(s_residual), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_error, .bytes = EMBED_SIZEOF(s_error), .val = 0);
    s_store_words = 0ULL;
    s_cells = 0u;
    s_given = 0u;
    s_cell_refused = 0u;
    s_refused = 0;
    s_swapped = 0;
    // Each lane has a value of its low limb and one other limb. One lane in five is 0, and one in seven is negative.
    // The few values of the other limb make lanes that differ in the low limb alone, and equal lanes
    unsigned int word = 12345u;
    for (unsigned int voxel = 0u; voxel < SELECT_TEST_VOXELS; voxel += 1u)
    {
        unsigned int *const limbs = &s_residual[voxel * ENGINE_RESIDUAL_LIMBS];
        word = (word * 1103515245u) + 12345u;
        if ((voxel % 5u) != 0u)
        {
            limbs[0] = (word >> 16u) % 97u;
            limbs[(word >> 8u) % ENGINE_RESIDUAL_LIMBS] += (word >> 20u) % 3u;
        }
        if ((voxel % 7u) == 0u)
        {
            limbs[ENGINE_RESIDUAL_LIMBS - 1u] |= 0x80000000u;
        }
    }
}

void tearDown(void)
{
}

void test_the_kernels_sort_the_voxels_as_the_host(void)
{
    TEST_ASSERT_EQUAL_INT(1, agrees());
    TEST_ASSERT_EQUAL_UINT(7u, s_cells);
    TEST_ASSERT_EQUAL_UINT(1u, s_given);
}

void test_a_lattice_with_one_selected_voxel_agrees(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_residual, .bytes = EMBED_SIZEOF(s_residual), .val = 0);
    s_residual[(SELECT_TEST_VOXELS - 1u) * ENGINE_RESIDUAL_LIMBS] = 1u;
    TEST_ASSERT_EQUAL_INT(1, agrees());
}

void test_a_lattice_with_no_selected_voxel_agrees(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_residual, .bytes = EMBED_SIZEOF(s_residual), .val = 0);
    TEST_ASSERT_EQUAL_INT(1, agrees());
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_NONE, (int)s_error.type);
    TEST_ASSERT_EQUAL_UINT(1u, s_given);
}

void test_an_order_that_differs_in_two_voxels_does_not_agree(void)
{
    // the admission crosses out, then the counts of each byte of a key, then the order
    s_swapped = (int)MAX_TREE_KEY_BYTES + 2;
    TEST_ASSERT_EQUAL_INT(0, agrees());
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_LOGIC, (int)s_error.type);
    TEST_ASSERT_EQUAL_UINT(1u, s_given);
}

void test_each_cell_that_the_device_refuses_is_an_error(void)
{
    for (unsigned int cell = 1u; cell <= 7u; cell += 1u)
    {
        setUp();
        s_cell_refused = cell;
        TEST_ASSERT_EQUAL_INT(0, agrees());
        TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_RESOURCE, (int)s_error.type);
        TEST_ASSERT_EQUAL_UINT(cell, s_cells);
        TEST_ASSERT_EQUAL_UINT(1u, s_given);
    }
}

void test_a_launch_that_fails_is_an_error(void)
{
    s_refused = 1;
    TEST_ASSERT_EQUAL_INT(0, agrees());
    TEST_ASSERT_NOT_EQUAL_INT((int)ENGINE_ERROR_NONE, (int)s_error.type);
    TEST_ASSERT_EQUAL_UINT(1u, s_given);
}

void test_a_request_that_lacks_a_part_is_refused(void)
{
    TEST_ASSERT_EQUAL_INT(0, max_tree_order_agrees(s_residual, 1u, 1u, 1u, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(0, max_tree_order_agrees(EMBED_NULL, 1u, 1u, 1u, &s_error));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
    setUp();
    TEST_ASSERT_EQUAL_INT(0, max_tree_order_agrees(s_residual, 1u, 0u, 1u, &s_error));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
    TEST_ASSERT_EQUAL_UINT(0u, s_cells);
}

#endif

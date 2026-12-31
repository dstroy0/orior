// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_max_tree_device_slide.cu: the levels where the probes part, over a lattice of one row, with no device. The host
// pass of the suite compiles the gather kernel as plain C++ and runs each of its threads in turn. The suite labels the
// row itself. The device pass compiles the source alone.
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"
#include "platform/platform_device.h"
#include "src/cu/engine/engine_config.h"
#include "src/cu/engine/nbody/max_tree/max_tree.h"
#include "src/cu/engine/nbody/max_tree/max_tree_device_internal.h"
#include "unity.h"

#if defined(__CUDACC__)
#include "engine/nbody/max_tree/max_tree_device_slide_wrap.cu"
#else

#define SLIDE_TEST_VOXELS 8u
#define SLIDE_TEST_TOP 5u
#define SLIDE_TEST_PROBES 5u
#define SLIDE_TEST_STORE_WORDS 64u
#define SLIDE_TEST_CELLS 6u
#define SLIDE_TEST_ABSENT MAX_TREE_ABSENT

struct SlideTestPlace
{
    unsigned int x;
};

static SlideTestPlace s_block;
static SlideTestPlace s_thread;
static const SlideTestPlace s_threads = {MAX_TREE_BLOCK};

static unsigned long long s_store[SLIDE_TEST_STORE_WORDS];
static unsigned long long s_store_words;
static unsigned int s_cells;
static unsigned int s_given;
// the cell that the device refuses, counted from 1, or 0 for none
static unsigned int s_cell_refused;
static int s_waited;
static int s_labeled;

static int slide_test_room(unsigned long long bytes, void **cell)
{
    s_cells += 1u;
    if (s_cells == s_cell_refused)
    {
        return 0;
    }
    *cell = &s_store[s_store_words];
    s_store_words += (bytes + 7ULL) / 8ULL;
    TEST_ASSERT_LESS_OR_EQUAL_UINT64(SLIDE_TEST_STORE_WORDS, s_store_words);
    return 1;
}

static int slide_test_copied(void *into, const void *from, unsigned long long bytes)
{
    if (bytes != 0ULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = into, .src = from, .bytes = (embed_word)bytes);
    }
    return 1;
}

static int slide_test_cleared(void *cell, unsigned long long bytes)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = cell, .bytes = (embed_word)bytes, .val = 0);
    return 1;
}

static void slide_test_started(const unsigned int *code, unsigned int voxels, unsigned int level, unsigned char *ranges,
                               unsigned int *parent)
{
    for (unsigned int voxel = 0u; voxel < voxels; voxel += 1u)
    {
        ranges[voxel] = (code[voxel] >= level) ? 1u : 0u;
        parent[voxel] = (code[voxel] >= level) ? voxel : MAX_TREE_ABSENT;
    }
}

// each run of the row gets the label of its first voxel
static int slide_test_labeled(const unsigned char *ranges, unsigned int voxels, unsigned int *parent)
{
    for (unsigned int voxel = 1u; voxel < voxels; voxel += 1u)
    {
        if ((ranges[voxel] != 0u) && (ranges[voxel - 1u] != 0u))
        {
            parent[voxel] = parent[voxel - 1u];
        }
    }
    return s_labeled;
}

static void slide_test_rooted(const unsigned char *ranges, const unsigned int *label, unsigned int voxels,
                              unsigned int *roots)
{
    for (unsigned int voxel = 0u; voxel < voxels; voxel += 1u)
    {
        *roots += ((ranges[voxel] != 0u) && (label[voxel] == voxel)) ? 1u : 0u;
    }
}

#pragma push_macro("PLATFORM_DEVICE_KERNEL")
#pragma push_macro("PLATFORM_DEVICE_LAUNCH")
#undef PLATFORM_DEVICE_KERNEL
#undef PLATFORM_DEVICE_LAUNCH
#define PLATFORM_DEVICE_KERNEL(name_, ...) extern "C" void name_(__VA_ARGS__)
#define SLIDE_TEST_max_tree_cc_start_kernel(blocks_, ...) slide_test_started(__VA_ARGS__)
#define SLIDE_TEST_max_tree_roots_kernel(blocks_, ...) slide_test_rooted(__VA_ARGS__)
#define SLIDE_TEST_max_tree_slide_gather_kernel(blocks_, ...)                                                          \
    TEST_ASSERT_NOT_EQUAL_UINT(0u, (blocks_));                                                                         \
    for (s_block.x = 0u; s_block.x < (blocks_); s_block.x += 1u)                                                       \
    {                                                                                                                  \
        for (s_thread.x = 0u; s_thread.x < MAX_TREE_BLOCK; s_thread.x += 1u)                                           \
        {                                                                                                              \
            max_tree_slide_gather_kernel(__VA_ARGS__);                                                                 \
        }                                                                                                              \
    }                                                                                                                  \
    (void)0
#define PLATFORM_DEVICE_LAUNCH(kernel_, blocks_, threads_, shared_bytes_, ...)                                         \
    SLIDE_TEST_##kernel_((blocks_), __VA_ARGS__)
#define __CUDACC__
#define blockIdx s_block
#define blockDim s_threads
#define threadIdx s_thread
#define platform_device_waited() (s_waited)
#define max_tree_cc(ranges_, depth_, height_, width_, parent_, moved_, error_)                                         \
    slide_test_labeled((ranges_), (depth_) * (height_) * (width_), (parent_))
#define tessera_job_cells_room(cells_, bytes_, cell_) slide_test_room((bytes_), (cell_))
#define tessera_job_cells_given(cells_) (s_given += 1u)
#define tessera_job_crossed_into(cell_, from_, bytes_) slide_test_copied((cell_), (from_), (bytes_))
#define tessera_job_crossed_out(into_, cell_, bytes_) slide_test_copied((into_), (cell_), (bytes_))
#define tessera_job_cleared(cell_, bytes_) slide_test_cleared((cell_), (bytes_))
#include "engine/nbody/max_tree/max_tree_device_slide_wrap.cu"
#undef tessera_job_cleared
#undef tessera_job_crossed_out
#undef tessera_job_crossed_into
#undef tessera_job_cells_given
#undef tessera_job_cells_room
#undef max_tree_cc
#undef platform_device_waited
#undef threadIdx
#undef blockDim
#undef blockIdx
#undef __CUDACC__
#pragma pop_macro("PLATFORM_DEVICE_LAUNCH")
#pragma pop_macro("PLATFORM_DEVICE_KERNEL")

// the row, and the components at each level from the top level down to the first
static unsigned int s_code[SLIDE_TEST_VOXELS] = {5u, 3u, 1u, 4u, 4u, 2u, 5u, 1u};
static int s_counts[SLIDE_TEST_TOP];
static const unsigned int s_voxels[SLIDE_TEST_PROBES] = {0u, 1u, 4u, 6u, 2u};
static const unsigned int s_ends[2] = {0u, 6u};
static MaxTreeSlideStep s_steps[SLIDE_TEST_TOP + 1u];
static unsigned int s_partitions[(SLIDE_TEST_TOP + 1u) * SLIDE_TEST_PROBES];
static unsigned int s_step_count;
static unsigned int s_top_level;
static unsigned int s_threshold;
static unsigned int s_labelings;
static EngineError s_error;
static MaxTreeSlideRequest s_request;

void setUp(void)
{
    const int counts[SLIDE_TEST_TOP] = {2, 3, 3, 2, 1};
    MaxTreeResident *const resident = &g_max_tree_resident;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = resident, .bytes = EMBED_SIZEOF(*resident), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_counts, .src = counts, .bytes = EMBED_SIZEOF(s_counts));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_store, .bytes = EMBED_SIZEOF(s_store), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_steps, .bytes = EMBED_SIZEOF(s_steps), .val = 0x55);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_partitions, .bytes = EMBED_SIZEOF(s_partitions), .val = 0x55);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_error, .bytes = EMBED_SIZEOF(s_error), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_request, .bytes = EMBED_SIZEOF(s_request), .val = 0);
    resident->voxels = SLIDE_TEST_VOXELS;
    resident->last_depth = 1u;
    resident->last_height = 1u;
    resident->last_width = SLIDE_TEST_VOXELS;
    resident->code = s_code;
    resident->counts = s_counts;
    resident->top = SLIDE_TEST_TOP;
    resident->threshold = 4u;
    s_request.probe_voxels = s_voxels;
    s_request.probe_count = SLIDE_TEST_PROBES;
    s_request.steps = s_steps;
    s_request.partitions = s_partitions;
    s_request.step_capacity = SLIDE_TEST_TOP;
    s_request.step_count = &s_step_count;
    s_request.top_level = &s_top_level;
    s_request.threshold = &s_threshold;
    s_request.labelings = &s_labelings;
    s_request.error = &s_error;
    s_step_count = 77u;
    s_store_words = 0ULL;
    s_cells = 0u;
    s_given = 0u;
    s_cell_refused = 0u;
    s_waited = 1;
    s_labeled = 1;
}

void tearDown(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &g_max_tree_resident, .bytes = EMBED_SIZEOF(g_max_tree_resident),
               .val = 0);
}

void test_each_level_that_parts_the_probes_is_a_step(void)
{
    // the steps go from the top level down, and each row is the first probe of the component of each probe
    const unsigned int partitions[SLIDE_TEST_TOP][SLIDE_TEST_PROBES] = {
        {0u, SLIDE_TEST_ABSENT, SLIDE_TEST_ABSENT, 3u, SLIDE_TEST_ABSENT},
        {0u, SLIDE_TEST_ABSENT, 2u, 3u, SLIDE_TEST_ABSENT},
        {0u, 0u, 2u, 3u, SLIDE_TEST_ABSENT},
        {0u, 0u, 2u, 2u, SLIDE_TEST_ABSENT},
        {0u, 0u, 0u, 0u, 0u}};
    TEST_ASSERT_EQUAL_INT64(0, max_tree_slide(&s_request));
    TEST_ASSERT_EQUAL_UINT(SLIDE_TEST_TOP, s_step_count);
    for (unsigned int step = 0u; step < SLIDE_TEST_TOP; step += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(SLIDE_TEST_TOP - step, s_steps[step].level);
        TEST_ASSERT_EQUAL_UINT((unsigned int)s_counts[step], s_steps[step].components);
        TEST_ASSERT_EQUAL_UINT_ARRAY(partitions[step], &s_partitions[step * SLIDE_TEST_PROBES], SLIDE_TEST_PROBES);
    }
    TEST_ASSERT_EQUAL_HEX(0x55555555u, s_partitions[SLIDE_TEST_TOP * SLIDE_TEST_PROBES]);
    TEST_ASSERT_EQUAL_UINT(SLIDE_TEST_TOP, s_top_level);
    TEST_ASSERT_EQUAL_UINT(4u, s_threshold);
    TEST_ASSERT_EQUAL_UINT(SLIDE_TEST_TOP, s_labelings);
    TEST_ASSERT_EQUAL_UINT(SLIDE_TEST_CELLS, s_cells);
    TEST_ASSERT_EQUAL_UINT(1u, s_given);
}

void test_levels_that_part_no_probe_are_no_steps(void)
{
    s_request.probe_voxels = s_ends;
    s_request.probe_count = 2u;
    TEST_ASSERT_EQUAL_INT64(0, max_tree_slide(&s_request));
    TEST_ASSERT_EQUAL_UINT(2u, s_step_count);
    TEST_ASSERT_EQUAL_UINT(5u, s_steps[0].level);
    TEST_ASSERT_EQUAL_UINT(1u, s_steps[1].level);
    TEST_ASSERT_EQUAL_UINT(0u, s_partitions[0]);
    TEST_ASSERT_EQUAL_UINT(1u, s_partitions[1]);
    TEST_ASSERT_EQUAL_UINT(0u, s_partitions[2]);
    TEST_ASSERT_EQUAL_UINT(0u, s_partitions[3]);
}

void test_a_request_of_no_probe_has_no_step(void)
{
    s_request.probe_voxels = EMBED_NULL;
    s_request.probe_count = 0u;
    TEST_ASSERT_EQUAL_INT64(0, max_tree_slide(&s_request));
    TEST_ASSERT_EQUAL_UINT(0u, s_step_count);
}

void test_the_outputs_that_a_caller_can_leave_out(void)
{
    s_request.partitions = EMBED_NULL;
    s_request.top_level = EMBED_NULL;
    s_request.threshold = EMBED_NULL;
    s_request.labelings = EMBED_NULL;
    TEST_ASSERT_EQUAL_INT64(0, max_tree_slide(&s_request));
    TEST_ASSERT_EQUAL_UINT(SLIDE_TEST_TOP, s_step_count);
}

static void failed(EngineErrorType type)
{
    TEST_ASSERT_EQUAL_INT64(MAX_TREE_ERROR, max_tree_slide(&s_request));
    TEST_ASSERT_EQUAL_INT((int)type, (int)s_error.type);
    TEST_ASSERT_EQUAL_UINT(77u, s_step_count);
}

void test_more_steps_than_the_room_are_an_error(void)
{
    s_request.step_capacity = SLIDE_TEST_TOP - 1u;
    failed(ENGINE_ERROR_REQUEST);
    TEST_ASSERT_EQUAL_HEX(0x55555555u, s_steps[SLIDE_TEST_TOP - 1u].level);
    TEST_ASSERT_EQUAL_UINT(1u, s_given);
}

void test_roots_that_differ_from_the_components_are_an_error(void)
{
    s_counts[2] = 4;
    failed(ENGINE_ERROR_LOGIC);
    TEST_ASSERT_EQUAL_UINT(1u, s_given);
}

void test_each_cell_that_the_device_refuses_is_an_error(void)
{
    for (unsigned int cell = 1u; cell <= SLIDE_TEST_CELLS; cell += 1u)
    {
        setUp();
        s_cell_refused = cell;
        failed(ENGINE_ERROR_RESOURCE);
        TEST_ASSERT_EQUAL_UINT(cell, s_cells);
        TEST_ASSERT_EQUAL_UINT(1u, s_given);
    }
}

void test_a_device_that_fails_is_an_error(void)
{
    s_waited = 0;
    TEST_ASSERT_EQUAL_INT64(MAX_TREE_ERROR, max_tree_slide(&s_request));
    TEST_ASSERT_EQUAL_UINT(1u, s_given);
    setUp();
    s_labeled = 0;
    TEST_ASSERT_EQUAL_INT64(MAX_TREE_ERROR, max_tree_slide(&s_request));
    TEST_ASSERT_EQUAL_UINT(1u, s_given);
}

static void refused(void)
{
    failed(ENGINE_ERROR_REQUEST);
    TEST_ASSERT_EQUAL_UINT(0u, s_cells);
    setUp();
}

void test_a_request_that_lacks_a_part_is_refused(void)
{
    const unsigned int past[1] = {SLIDE_TEST_VOXELS};
    TEST_ASSERT_EQUAL_INT64(MAX_TREE_ERROR, max_tree_slide(EMBED_NULL));
    s_request.error = EMBED_NULL;
    TEST_ASSERT_EQUAL_INT64(MAX_TREE_ERROR, max_tree_slide(&s_request));
    setUp();
    s_request.steps = EMBED_NULL;
    refused();
    s_request.step_count = EMBED_NULL;
    refused();
    s_request.probe_voxels = EMBED_NULL;
    refused();
    s_request.probe_voxels = past;
    s_request.probe_count = 1u;
    refused();
    g_max_tree_resident.code = EMBED_NULL;
    refused();
    g_max_tree_resident.top = 0u;
    refused();
    g_max_tree_resident.last_depth = 0u;
    refused();
}

#endif

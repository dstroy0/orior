// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_max_tree_label.cu: the faces that max_tree_bind chooses, against the tree of the host, with no device. The host
// pass runs the kernels of the contraction and of the labels as host_kernel.h gives them. The device pass compiles the
// source alone.
#include "compute/tessera/tessera_job.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"
#include "platform/platform_device.h"
#include "src/cu/engine/engine_config.h"
#include "src/cu/engine/nbody/max_tree/max_tree.h"
#include "unity.h"

#if defined(__CUDACC__)
#include "engine/nbody/max_tree/max_tree_label_wrap.cu"
#else

#define LABEL_TEST_DEPTH 5u
#define LABEL_TEST_HEIGHT 9u
#define LABEL_TEST_WIDTH 13u
#define LABEL_TEST_VOXELS (LABEL_TEST_DEPTH * LABEL_TEST_HEIGHT * LABEL_TEST_WIDTH)
#define LABEL_TEST_LEVELS 4u
#define LABEL_TEST_CELLS 10u

#define HOST_KERNEL_STORE_WORDS 16384u
#include "host_kernel/host_kernel.h"

extern "C"
{
#include "src/cu/engine/nbody/max_tree/max_tree_internal.h"
}

// The contraction of the suite. It can lose the first face that it chose
static int label_test_contract(const unsigned int *residual, unsigned int depth, unsigned int height,
                               unsigned int width, unsigned char *faces, unsigned int *belongs,
                               unsigned long long *strongest, unsigned int *partner, unsigned char *bound,
                               unsigned int *moved, EngineError *error);
static int s_loses;

// the order of these lines decides what the source calls, and a sort breaks it
// clang-format off
#include "host_kernel/host_kernel_begun.h"
#define max_tree_contract label_test_contracted
#include "engine/nbody/max_tree/max_tree_contract_wrap.cu"
#undef max_tree_contract
#define max_tree_contract label_test_contract
#include "engine/nbody/max_tree/max_tree_label_wrap.cu"
#undef max_tree_contract
#include "host_kernel/host_kernel_ended.h"
// clang-format on

static int label_test_contract(const unsigned int *residual, unsigned int depth, unsigned int height,
                               unsigned int width, unsigned char *faces, unsigned int *belongs,
                               unsigned long long *strongest, unsigned int *partner, unsigned char *bound,
                               unsigned int *moved, EngineError *error)
{
    const int ok =
        label_test_contracted(residual, depth, height, width, faces, belongs, strongest, partner, bound, moved, error);
    for (unsigned int face = 0u; (s_loses != 0) && (face < (LABEL_TEST_VOXELS * 3u)); face += 1u)
    {
        s_loses = (bound[face] != 0u) ? 0 : 1;
        bound[face] = 0u;
    }
    return ok;
}

static unsigned int s_residual[LABEL_TEST_VOXELS * ENGINE_RESIDUAL_LIMBS];
static unsigned char s_bound[(LABEL_TEST_VOXELS * 3u) + 1u];
static unsigned int s_levels[LABEL_TEST_LEVELS];
static unsigned int s_rounds;
static unsigned int s_equal;
static unsigned long long s_bound_time;
static unsigned long long s_proved_time;
static MaxTree s_tree;
static EngineError s_error;
static MaxTreeBindRequest s_request;

void setUp(void)
{
    host_kernel_reset();
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_residual, .bytes = EMBED_SIZEOF(s_residual), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_bound, .bytes = EMBED_SIZEOF(s_bound), .val = 0x55);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_error, .bytes = EMBED_SIZEOF(s_error), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_request, .bytes = EMBED_SIZEOF(s_request), .val = 0);
    // Each lane has a value of its low limb and one other limb. One lane in five is 0, and one in seven is negative.
    // The few values make many equal lanes
    unsigned int word = 54321u;
    for (unsigned int voxel = 0u; voxel < LABEL_TEST_VOXELS; voxel += 1u)
    {
        unsigned int *const limbs = &s_residual[voxel * ENGINE_RESIDUAL_LIMBS];
        word = (word * 1103515245u) + 12345u;
        if ((voxel % 5u) != 0u)
        {
            limbs[0] = (word >> 16u) % 23u;
            limbs[(word >> 8u) % ENGINE_RESIDUAL_LIMBS] += (word >> 20u) % 2u;
        }
        if ((voxel % 7u) == 0u)
        {
            limbs[ENGINE_RESIDUAL_LIMBS - 1u] |= 0x80000000u;
        }
    }
    max_tree_release(&s_tree);
    TEST_ASSERT_GREATER_THAN_INT64(
        0, max_tree_build(s_residual, LABEL_TEST_DEPTH, LABEL_TEST_HEIGHT, LABEL_TEST_WIDTH, &s_tree));
    // the strongest voxel, two between, and the weakest
    s_levels[0] = s_tree.order[0];
    s_levels[1] = s_tree.order[s_tree.admitted / 3u];
    s_levels[2] = s_tree.order[(s_tree.admitted * 2u) / 3u];
    s_levels[3] = s_tree.order[s_tree.admitted - 1u];
    s_request.residual = s_residual;
    s_request.depth = LABEL_TEST_DEPTH;
    s_request.height = LABEL_TEST_HEIGHT;
    s_request.width = LABEL_TEST_WIDTH;
    s_request.levels = s_levels;
    s_request.level_count = LABEL_TEST_LEVELS;
    s_request.bound = s_bound;
    s_request.rounds = &s_rounds;
    s_request.levels_equal = &s_equal;
    s_request.bound_microseconds = &s_bound_time;
    s_request.proved_microseconds = &s_proved_time;
    s_request.error = &s_error;
    s_rounds = 77u;
    s_equal = 77u;
    s_loses = 0;
}

void tearDown(void)
{
    max_tree_release(&s_tree);
}

void test_the_chosen_faces_give_the_tree_of_the_host(void)
{
    MaxTree bound_tree;
    unsigned int roots = 0u;
    const long chosen = max_tree_bind(&s_request);
    for (unsigned int at = 0u; at < s_tree.admitted; at += 1u)
    {
        roots += (s_tree.parent[s_tree.order[at]] == s_tree.order[at]) ? 1u : 0u;
    }
    // the faces are a forest, with one tree for each component
    TEST_ASSERT_EQUAL_INT64((long)(s_tree.admitted - roots), chosen);
    TEST_ASSERT_EQUAL_INT64((long)s_tree.admitted, max_tree_build_bound(s_residual, LABEL_TEST_DEPTH, LABEL_TEST_HEIGHT,
                                                                        LABEL_TEST_WIDTH, s_bound, &bound_tree));
    const int equal = max_tree_equal(&s_tree, &bound_tree);
    max_tree_release(&bound_tree);
    TEST_ASSERT_EQUAL_INT(1, equal);
    TEST_ASSERT_EQUAL_UINT(LABEL_TEST_LEVELS, s_equal);
    TEST_ASSERT_GREATER_THAN_UINT(0u, s_rounds);
    TEST_ASSERT_EQUAL_HEX(0x55u, s_bound[LABEL_TEST_VOXELS * 3u]);
    TEST_ASSERT_EQUAL_UINT(LABEL_TEST_CELLS, s_host_kernel.cells);
    TEST_ASSERT_EQUAL_UINT(1u, s_host_kernel.given);
}

void test_a_bind_of_no_level_gives_the_same_faces(void)
{
    static unsigned char s_first[LABEL_TEST_VOXELS * 3u];
    const long chosen = max_tree_bind(&s_request);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_first, .src = s_bound, .bytes = EMBED_SIZEOF(s_first));
    setUp();
    s_request.levels = EMBED_NULL;
    s_request.level_count = 0u;
    s_request.rounds = EMBED_NULL;
    s_request.levels_equal = EMBED_NULL;
    s_request.bound_microseconds = EMBED_NULL;
    s_request.proved_microseconds = EMBED_NULL;
    TEST_ASSERT_EQUAL_INT64(chosen, max_tree_bind(&s_request));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(s_first, s_bound, LABEL_TEST_VOXELS * 3u);
}

void test_a_lattice_with_no_voxel_above_zero_has_no_face(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_residual, .bytes = EMBED_SIZEOF(s_residual), .val = 0);
    TEST_ASSERT_EQUAL_INT64(0, max_tree_bind(&s_request));
    TEST_ASSERT_EQUAL_UINT(0u, s_rounds);
    TEST_ASSERT_EACH_EQUAL_UINT8(0u, s_bound, LABEL_TEST_VOXELS * 3u);
}

void test_a_lost_face_leaves_a_level_that_differs(void)
{
    s_loses = 1;
    TEST_ASSERT_EQUAL_INT64(MAX_TREE_ERROR, max_tree_bind(&s_request));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_LOGIC, (int)s_error.type);
    TEST_ASSERT_LESS_THAN_UINT(LABEL_TEST_LEVELS, s_equal);
}

void test_each_cell_and_each_launch_that_the_device_refuses_is_an_error(void)
{
    for (unsigned int cell = 1u; cell <= LABEL_TEST_CELLS; cell += 1u)
    {
        setUp();
        s_host_kernel.cell_refused = cell;
        TEST_ASSERT_EQUAL_INT64(MAX_TREE_ERROR, max_tree_bind(&s_request));
        TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_RESOURCE, (int)s_error.type);
        TEST_ASSERT_EQUAL_UINT(1u, s_host_kernel.given);
    }
    // the contraction, then a range, two labelings and a difference for each level
    for (unsigned int launch = 1u; launch <= (1u + (4u * LABEL_TEST_LEVELS)); launch += 1u)
    {
        setUp();
        s_host_kernel.launch_refused = launch;
        TEST_ASSERT_EQUAL_INT64(MAX_TREE_ERROR, max_tree_bind(&s_request));
        TEST_ASSERT_NOT_EQUAL_INT((int)ENGINE_ERROR_NONE, (int)s_error.type);
        TEST_ASSERT_EQUAL_UINT(launch, s_host_kernel.launches);
        TEST_ASSERT_EQUAL_UINT(1u, s_host_kernel.given);
    }
}

// the call refuses the request before it takes a cell
static void refused(void)
{
    TEST_ASSERT_EQUAL_INT64(MAX_TREE_ERROR, max_tree_bind(&s_request));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
    TEST_ASSERT_EQUAL_UINT(0u, s_host_kernel.cells);
    setUp();
}

void test_a_level_past_the_lattice_is_refused(void)
{
    s_levels[LABEL_TEST_LEVELS - 1u] = LABEL_TEST_VOXELS;
    refused();
    s_levels[0] = MAX_TREE_ABSENT;
    refused();
}

void test_extents_past_the_count_of_a_word_are_refused(void)
{
    // the product is 2^64 + 4
    s_request.depth = 968973220u;
    s_request.height = 49477u;
    s_request.width = 384773u;
    s_request.level_count = 0u;
    refused();
}

void test_the_host_refuses_extents_past_the_count_of_a_word(void)
{
    MaxTree tree;
    TEST_ASSERT_EQUAL_INT64(MAX_TREE_ERROR, max_tree_build(s_residual, 968973220u, 49477u, 384773u, &tree));
}

void test_a_request_that_lacks_a_part_is_refused(void)
{
    TEST_ASSERT_EQUAL_INT64(MAX_TREE_ERROR, max_tree_bind(EMBED_NULL));
    s_request.error = EMBED_NULL;
    TEST_ASSERT_EQUAL_INT64(MAX_TREE_ERROR, max_tree_bind(&s_request));
    setUp();
    s_request.residual = EMBED_NULL;
    refused();
    s_request.bound = EMBED_NULL;
    refused();
    s_request.levels = EMBED_NULL;
    refused();
    s_request.height = 0u;
    refused();
}

#endif

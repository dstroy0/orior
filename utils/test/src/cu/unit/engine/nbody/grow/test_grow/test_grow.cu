// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_grow.cu: the two calls of the grow program. The call grow_leaves copies each body into the columns of the
// leaves, in cells of the persistent tier. The call grow_group_voxels puts the voxels of each leaf together in voxel
// order. It also gives where each leaf starts.
#include "engine/nbody/grow/grow_wrap.cu"
#include "memoria_operor/memoria_operor.h"
#include "unity.h"

#define GROW_TEST_BODIES 3u
#define GROW_TEST_VOXELS 8u
#define GROW_TEST_LABELS 8u
#define GROW_TEST_LEAVES 2u

static EngineBody s_bodies[GROW_TEST_BODIES];
static EngineLeaves s_leaves;
static EngineError s_error;

// the labels of eight voxels: label 3 is the peak of leaf 0, label 5 the peak of leaf 1, and labels 0 and 7 are no leaf
static const unsigned int s_labels[GROW_TEST_VOXELS] = {0u, 5u, 5u, 3u, 0u, 3u, 5u, 7u};
static const unsigned int s_peaks[GROW_TEST_LEAVES] = {3u, 5u};
static int s_leaf_at_peak[GROW_TEST_LABELS];
static unsigned int s_start[GROW_TEST_LEAVES + 2u];
static unsigned int s_grouped[GROW_TEST_VOXELS];
static EngineGroupRequest s_group;

void setUp(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_bodies, .bytes = EMBED_SIZEOF(s_bodies), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_leaves, .bytes = EMBED_SIZEOF(s_leaves), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_error, .bytes = EMBED_SIZEOF(s_error), .val = 0);
    for (unsigned int body = 0u; body < GROW_TEST_BODIES; body += 1u)
    {
        s_bodies[body].peak = 10u + body;
        s_bodies[body].mass = 20u + body;
        s_bodies[body].touches = 30u + body;
        for (unsigned int axis = 0u; axis < 3u; axis += 1u)
        {
            s_bodies[body].sums[axis] = 100ULL * (body + 1u) + axis;
        }
        for (unsigned int moment = 0u; moment < 6u; moment += 1u)
        {
            s_bodies[body].moments[moment] = 1000ULL * (body + 1u) + moment;
        }
    }
    for (unsigned int label = 0u; label < GROW_TEST_LABELS; label += 1u)
    {
        s_leaf_at_peak[label] = -1;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_start, .bytes = EMBED_SIZEOF(s_start), .val = 0x5a);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_grouped, .bytes = EMBED_SIZEOF(s_grouped), .val = 0x5a);
    s_group.voxels = GROW_TEST_VOXELS;
    s_group.labels = s_labels;
    s_group.peaks = s_peaks;
    s_group.leaf_count = GROW_TEST_LEAVES;
    s_group.leaf_at_peak = s_leaf_at_peak;
    s_group.start = s_start;
    s_group.grouped = s_grouped;
}

void tearDown(void)
{
    platform_cell_released(s_leaves.peaks, platform_place_g_program_owner);
    platform_cell_released(s_leaves.sizes, platform_place_g_program_owner);
    platform_cell_released(s_leaves.sums, platform_place_g_program_owner);
    platform_cell_released(s_leaves.moments, platform_place_g_program_owner);
    platform_cell_released(s_leaves.touches, platform_place_g_program_owner);
    platform_cell_released(s_leaves.joined, platform_place_g_program_owner);
}

void test_a_call_with_no_error_record_is_refused(void)
{
    TEST_ASSERT_EQUAL_INT64(GROW_ERROR, grow_leaves(s_bodies, GROW_TEST_BODIES, &s_leaves, EMBED_NULL));
    TEST_ASSERT_NULL(s_leaves.peaks);
}

void test_a_call_with_no_leaves_is_a_request_error(void)
{
    TEST_ASSERT_EQUAL_INT64(GROW_ERROR, grow_leaves(s_bodies, GROW_TEST_BODIES, EMBED_NULL, &s_error));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
    TEST_ASSERT_EQUAL_INT((int)ENGINE_MODULE_GROW, (int)s_error.module);
}

void test_bodies_missing_with_a_count_is_a_request_error(void)
{
    TEST_ASSERT_EQUAL_INT64(GROW_ERROR, grow_leaves(EMBED_NULL, GROW_TEST_BODIES, &s_leaves, &s_error));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
    TEST_ASSERT_NULL(s_leaves.peaks);
}

void test_no_bodies_and_a_count_of_zero_give_empty_leaves(void)
{
    TEST_ASSERT_EQUAL_INT64(0, grow_leaves(EMBED_NULL, 0u, &s_leaves, &s_error));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_NONE, (int)s_error.type);
    TEST_ASSERT_EQUAL_UINT(0u, s_leaves.leaf_count);
    TEST_ASSERT_NOT_NULL(s_leaves.peaks);
    TEST_ASSERT_NOT_NULL(s_leaves.joined);
}

void test_each_body_becomes_a_leaf_with_its_columns(void)
{
    TEST_ASSERT_EQUAL_INT64((long)GROW_TEST_BODIES, grow_leaves(s_bodies, GROW_TEST_BODIES, &s_leaves, &s_error));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_NONE, (int)s_error.type);
    TEST_ASSERT_EQUAL_UINT(GROW_TEST_BODIES, s_leaves.leaf_count);
    TEST_ASSERT_EQUAL_UINT(0u, s_leaves.joined_count);
    for (unsigned int leaf = 0u; leaf < GROW_TEST_BODIES; leaf += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(10u + leaf, s_leaves.peaks[leaf]);
        TEST_ASSERT_EQUAL_UINT(20u + leaf, s_leaves.sizes[leaf]);
        TEST_ASSERT_EQUAL_UINT(30u + leaf, s_leaves.touches[leaf]);
        for (unsigned int axis = 0u; axis < 3u; axis += 1u)
        {
            TEST_ASSERT_EQUAL_UINT64(100ULL * (leaf + 1u) + axis, s_leaves.sums[leaf * 3u + axis]);
        }
        for (unsigned int moment = 0u; moment < 6u; moment += 1u)
        {
            TEST_ASSERT_EQUAL_UINT64(1000ULL * (leaf + 1u) + moment, s_leaves.moments[leaf * 6u + moment]);
        }
    }
}

void test_the_voxels_of_each_leaf_stand_together_in_voxel_order(void)
{
    static const unsigned int grouped[5] = {3u, 5u, 1u, 2u, 6u};
    grow_group_voxels(&s_group);
    TEST_ASSERT_EQUAL_UINT_ARRAY(grouped, s_grouped, 5u);
}

void test_each_leaf_starts_where_the_leaf_before_it_ends(void)
{
    grow_group_voxels(&s_group);
    TEST_ASSERT_EQUAL_UINT(0u, s_start[0]);
    TEST_ASSERT_EQUAL_UINT(2u, s_start[1]);
    TEST_ASSERT_EQUAL_UINT(5u, s_start[2]);
}

void test_a_voxel_whose_label_is_no_peak_joins_no_leaf(void)
{
    grow_group_voxels(&s_group);
    TEST_ASSERT_EQUAL_UINT(0x5a5a5a5au, s_grouped[5]);
    TEST_ASSERT_EQUAL_UINT(0x5a5a5a5au, s_grouped[7]);
}

void test_the_map_from_peak_to_leaf_is_empty_again_after_the_call(void)
{
    grow_group_voxels(&s_group);
    for (unsigned int label = 0u; label < GROW_TEST_LABELS; label += 1u)
    {
        TEST_ASSERT_EQUAL_INT(-1, s_leaf_at_peak[label]);
    }
}

void test_an_empty_volume_gives_every_leaf_a_start_of_zero(void)
{
    s_group.voxels = 0u;
    grow_group_voxels(&s_group);
    TEST_ASSERT_EQUAL_UINT(0u, s_start[0]);
    TEST_ASSERT_EQUAL_UINT(0u, s_start[1]);
    TEST_ASSERT_EQUAL_UINT(0u, s_start[2]);
}

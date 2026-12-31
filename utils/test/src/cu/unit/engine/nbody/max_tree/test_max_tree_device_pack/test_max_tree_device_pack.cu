// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_max_tree_device_pack.cu: the layout of a packed body, and the pack of the bodies of the last grade, on the
// host. The macros below stand in for the device: the suite gives the count of the bits that a kernel would lose.
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"
#include "platform/platform_device.h"
#include "src/cu/engine/engine_config.h"
#include "src/cu/engine/nbody/max_tree/max_tree.h"
#include "src/cu/engine/nbody/max_tree/max_tree_device_internal.h"
#include "unity.h"

static unsigned long long s_cell[1];
static unsigned long long s_lost;
static unsigned long long s_copied;
static unsigned int s_rooms;
static unsigned int s_given;
static unsigned int s_blocks;
static unsigned int s_sample;
static unsigned int s_frame;
static int s_room;
static int s_waited;

static int pack_test_room(void **cell)
{
    s_rooms += 1u;
    *cell = s_cell;
    return s_room;
}

static int pack_test_copied(unsigned long long bytes)
{
    s_copied = bytes;
    return 1;
}

static void pack_test_launch(unsigned int blocks, unsigned int sample, unsigned int frame)
{
    s_blocks = blocks;
    s_sample = sample;
    s_frame = frame;
}

static int pack_test_crossed_out(unsigned long long *into)
{
    *into = s_lost;
    return 1;
}

#undef PLATFORM_DEVICE_LAUNCH
#define PLATFORM_DEVICE_LAUNCH(kernel_, blocks_, threads_, shared_, bodies_, count_, layout_, sample_, frame_,         \
                               magnitudes_, lost_)                                                                     \
    pack_test_launch((blocks_), (sample_), (frame_))
#define platform_device_waited() (s_waited)
#define tessera_job_cells_room(cells_, bytes_, cell_) pack_test_room(cell_)
#define tessera_job_cells_given(cells_) (s_given += 1u)
#define tessera_job_movable_copied_out(into_, cell_, bytes_) pack_test_copied(bytes_)
#define tessera_job_crossed_out(into_, cell_, bytes_) pack_test_crossed_out(into_)
#include "engine/nbody/max_tree/max_tree_device_pack_wrap.cu"
#undef tessera_job_crossed_out
#undef tessera_job_movable_copied_out
#undef tessera_job_cells_given
#undef tessera_job_cells_room
#undef platform_device_waited

static MaxTreeLayout s_layout;
static unsigned int s_magnitudes[1];
static unsigned long long s_mismatches;
static EngineError s_error;
static MaxTreePackRequest s_request;

void setUp(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &g_max_tree_resident, .bytes = EMBED_SIZEOF(g_max_tree_resident),
               .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_error, .bytes = EMBED_SIZEOF(s_error), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_request, .bytes = EMBED_SIZEOF(s_request), .val = 0);
    g_max_tree_resident.voxels = 8u;
    g_max_tree_resident.last_bodies = 257u;
    s_request.layout = &s_layout;
    s_request.sample = 3u;
    s_request.frame = 4u;
    s_request.device_magnitudes = s_magnitudes;
    s_request.mismatches = &s_mismatches;
    s_request.error = &s_error;
    s_mismatches = 77ULL;
    s_lost = 0ULL;
    s_copied = 0ULL;
    s_rooms = 0u;
    s_given = 0u;
    s_blocks = 0u;
    s_room = 1;
    s_waited = 1;
}

void tearDown(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &g_max_tree_resident, .bytes = EMBED_SIZEOF(g_max_tree_resident),
               .val = 0);
}

void test_each_field_has_the_bits_of_its_largest_value(void)
{
    max_tree_layout(2u, 4u, 8u, 5u, 1u, &s_layout);
    // 64 voxels, whose places reach 1, 3 and 7
    TEST_ASSERT_EQUAL_UINT(7u, s_layout.bits[MAX_TREE_FIELD_MOMENT_ZZ]);
    TEST_ASSERT_EQUAL_UINT(10u, s_layout.bits[MAX_TREE_FIELD_MOMENT_YY]);
    TEST_ASSERT_EQUAL_UINT(12u, s_layout.bits[MAX_TREE_FIELD_MOMENT_XX]);
    TEST_ASSERT_EQUAL_UINT(8u, s_layout.bits[MAX_TREE_FIELD_MOMENT_ZY]);
    TEST_ASSERT_EQUAL_UINT(9u, s_layout.bits[MAX_TREE_FIELD_MOMENT_ZX]);
    TEST_ASSERT_EQUAL_UINT(11u, s_layout.bits[MAX_TREE_FIELD_MOMENT_YX]);
    TEST_ASSERT_EQUAL_UINT(7u, s_layout.bits[MAX_TREE_FIELD_SUM_Z]);
    TEST_ASSERT_EQUAL_UINT(8u, s_layout.bits[MAX_TREE_FIELD_SUM_Y]);
    TEST_ASSERT_EQUAL_UINT(9u, s_layout.bits[MAX_TREE_FIELD_SUM_X]);
    TEST_ASSERT_EQUAL_UINT(6u, s_layout.bits[MAX_TREE_FIELD_PEAK]);
    TEST_ASSERT_EQUAL_UINT(7u, s_layout.bits[MAX_TREE_FIELD_MASS]);
    TEST_ASSERT_EQUAL_UINT((ENGINE_RESIDUAL_LIMBS * 32u) - 1u, s_layout.bits[MAX_TREE_FIELD_LEVEL]);
    TEST_ASSERT_EQUAL_UINT(3u, s_layout.bits[MAX_TREE_FIELD_FRAME]);
    TEST_ASSERT_EQUAL_UINT(1u, s_layout.bits[MAX_TREE_FIELD_SAMPLE]);
}

void test_the_fields_lie_end_to_end_in_whole_limbs(void)
{
    max_tree_layout(2u, 4u, 8u, 5u, 9u, &s_layout);
    unsigned int at = 0u;
    for (unsigned int field = 0u; field < MAX_TREE_FIELDS; field += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(at, s_layout.offset[field]);
        at += s_layout.bits[field];
    }
    TEST_ASSERT_EQUAL_UINT(at, s_layout.total_bits);
    TEST_ASSERT_TRUE(((s_layout.limbs * 32u) >= at) && (((s_layout.limbs - 1u) * 32u) < at));
}

void test_an_empty_extent_has_a_bit_for_each_field(void)
{
    max_tree_layout(0u, 0u, 0u, 0u, 0u, &s_layout);
    TEST_ASSERT_EQUAL_UINT(1u, s_layout.bits[MAX_TREE_FIELD_MOMENT_ZZ]);
    TEST_ASSERT_EQUAL_UINT(1u, s_layout.bits[MAX_TREE_FIELD_PEAK]);
    TEST_ASSERT_EQUAL_UINT(1u, s_layout.bits[MAX_TREE_FIELD_SAMPLE]);
}

void test_a_moment_that_can_pass_a_word_has_the_whole_word(void)
{
    // 2^22 + 1 voxels in one row. The bound is 2^66 + 2^44, which a word holds as 2^44
    max_tree_layout(1u, 1u, 0x400001u, 1u, 1u, &s_layout);
    TEST_ASSERT_EQUAL_UINT(64u, s_layout.bits[MAX_TREE_FIELD_MOMENT_XX]);
    TEST_ASSERT_EQUAL_UINT(1u, s_layout.bits[MAX_TREE_FIELD_MOMENT_YX]);
    TEST_ASSERT_EQUAL_UINT(45u, s_layout.bits[MAX_TREE_FIELD_SUM_X]);
}

void test_the_pack_launches_a_thread_for_each_body(void)
{
    TEST_ASSERT_EQUAL_INT64(257, max_tree_pack(&s_request));
    TEST_ASSERT_EQUAL_UINT(2u, s_blocks);
    TEST_ASSERT_EQUAL_UINT(3u, s_sample);
    TEST_ASSERT_EQUAL_UINT(4u, s_frame);
    TEST_ASSERT_EQUAL_UINT64(257ULL * EMBED_SIZEOF(EngineBody), s_copied);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_mismatches);
    TEST_ASSERT_EQUAL_UINT(1u, s_given);
}

void test_a_grade_of_no_body_has_no_launch(void)
{
    g_max_tree_resident.last_bodies = 0u;
    TEST_ASSERT_EQUAL_INT64(0, max_tree_pack(&s_request));
    TEST_ASSERT_EQUAL_UINT(1u, s_rooms);
    TEST_ASSERT_EQUAL_UINT(0u, s_blocks);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_mismatches);
}

void test_a_pack_that_loses_a_bit_is_an_error_with_its_count(void)
{
    s_lost = 5ULL;
    TEST_ASSERT_EQUAL_INT64(MAX_TREE_ERROR, max_tree_pack(&s_request));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_LOGIC, (int)s_error.type);
    TEST_ASSERT_EQUAL_UINT64(5ULL, s_mismatches);
    TEST_ASSERT_EQUAL_UINT(1u, s_given);
}

void test_a_device_that_refuses_is_an_error_and_the_cells_go_back(void)
{
    s_waited = 0;
    TEST_ASSERT_EQUAL_INT64(MAX_TREE_ERROR, max_tree_pack(&s_request));
    s_room = 0;
    TEST_ASSERT_EQUAL_INT64(MAX_TREE_ERROR, max_tree_pack(&s_request));
    TEST_ASSERT_EQUAL_UINT(2u, s_given);
}

void test_a_request_that_lacks_a_part_is_refused(void)
{
    TEST_ASSERT_EQUAL_INT64(MAX_TREE_ERROR, max_tree_pack(EMBED_NULL));
    s_request.layout = EMBED_NULL;
    TEST_ASSERT_EQUAL_INT64(MAX_TREE_ERROR, max_tree_pack(&s_request));
    s_request.layout = &s_layout;
    s_request.device_magnitudes = EMBED_NULL;
    TEST_ASSERT_EQUAL_INT64(MAX_TREE_ERROR, max_tree_pack(&s_request));
    s_request.device_magnitudes = s_magnitudes;
    s_request.mismatches = EMBED_NULL;
    TEST_ASSERT_EQUAL_INT64(MAX_TREE_ERROR, max_tree_pack(&s_request));
    s_request.mismatches = &s_mismatches;
    g_max_tree_resident.voxels = 0u;
    TEST_ASSERT_EQUAL_INT64(MAX_TREE_ERROR, max_tree_pack(&s_request));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
    TEST_ASSERT_EQUAL_UINT(0u, s_rooms);
    s_request.error = EMBED_NULL;
    TEST_ASSERT_EQUAL_INT64(MAX_TREE_ERROR, max_tree_pack(&s_request));
}

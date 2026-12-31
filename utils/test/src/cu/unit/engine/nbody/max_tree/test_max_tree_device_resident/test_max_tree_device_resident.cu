// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_max_tree_device_resident.cu: the paths of max_tree_device_resident.cu that take no cell of the device. These
// are the bytes of the cells, the calls that the cells already answer, the release of an empty state and the stage
// report. The two macros below give the source a line of this suite in place of the output line of the platform.
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"
#include "unity.h"

#define RESIDENT_TEST_TEXT_BYTES 1024u

static char s_text[RESIDENT_TEST_TEXT_BYTES];
static VerbaLinea s_line;

static VerbaLinea *resident_test_line(void)
{
    return &s_line;
}

#define platform_line_out() resident_test_line()
#define platform_line_out_ended() ((void)0)
#include "engine/nbody/max_tree/max_tree_device_resident_wrap.cu"
#undef platform_line_out
#undef platform_line_out_ended

static EngineError s_error;

// the text that max_tree_profile_report writes
static const char *reported(void)
{
    max_tree_profile_report();
    (void)mmgr_line_finish(&s_line);
    return s_text;
}

// an empty state, and a run that does not time its stages
void setUp(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &g_max_tree_resident, .bytes = EMBED_SIZEOF(g_max_tree_resident),
               .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_error, .bytes = EMBED_SIZEOF(s_error), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_max_tree_stage_us, .bytes = EMBED_SIZEOF(s_max_tree_stage_us),
               .val = 0);
    g_max_tree_profile = 0;
    s_line = mmgr_line_over(s_text, EMBED_SIZEOF(s_text));
}

void tearDown(void)
{
}

void test_no_voxel_needs_no_byte(void)
{
    TEST_ASSERT_EQUAL_UINT64(0ULL, max_tree_objects_bytes(0u, 5u));
}

void test_the_bytes_are_those_of_each_cell_and_of_the_larger_scratch(void)
{
    // 300 voxels fill two chunks of 256 and five words of 64
    static const unsigned long long payload[] = {
        1200ULL, 1200ULL, 1200ULL, 1200ULL, 1200ULL, 300ULL, 1200ULL, 2400ULL, 1200ULL, 900ULL,
        300ULL,  1200ULL, 1208ULL, 1208ULL, 4ULL,    4ULL,   12ULL,   4ULL,    8ULL,    40ULL};
    unsigned long long expected = 0ULL;
    for (unsigned int cell = 0u; cell < (EMBED_SIZEOF(payload) / EMBED_SIZEOF(payload[0])); cell += 1u)
    {
        expected += platform_cell_bytes(payload[cell]);
    }
    const unsigned long long sorted = platform_device_sorted_bytes(300ULL);
    const unsigned long long most = platform_device_most_bytes(300ULL);
    expected += (sorted > most) ? sorted : most;
    expected += 2ULL * platform_cell_bytes(8ULL * EMBED_SIZEOF(EngineBody));
    TEST_ASSERT_EQUAL_UINT64(expected, max_tree_objects_bytes(300u, 7u));
}

void test_one_voxel_takes_the_scratch_of_the_maximum(void)
{
    // a sort of one key takes no cell
    TEST_ASSERT_EQUAL_UINT64(0ULL, platform_device_sorted_bytes(1ULL));
    TEST_ASSERT_TRUE(max_tree_objects_bytes(1u, 0u) > platform_device_most_bytes(1ULL));
}

void test_more_bodies_need_more_bytes_in_two_cells(void)
{
    const unsigned long long few = max_tree_objects_bytes(300u, 0u);
    const unsigned long long many = max_tree_objects_bytes(300u, 99u);
    TEST_ASSERT_EQUAL_UINT64(
        2ULL * (platform_cell_bytes(100ULL * EMBED_SIZEOF(EngineBody)) - platform_cell_bytes(EMBED_SIZEOF(EngineBody))),
        many - few);
}

void test_cells_that_contain_the_voxels_answer_the_call(void)
{
    g_max_tree_resident.voxel_capacity = 10u;
    TEST_ASSERT_EQUAL_INT(1, max_tree_reserve(10u, &s_error));
    TEST_ASSERT_EQUAL_UINT64(10ULL, g_max_tree_resident.voxels);
    TEST_ASSERT_EQUAL_INT(1, max_tree_reserve(4u, &s_error));
    TEST_ASSERT_EQUAL_UINT64(4ULL, g_max_tree_resident.voxels);
    TEST_ASSERT_EQUAL_UINT64(10ULL, g_max_tree_resident.voxel_capacity);
}

void test_more_voxels_than_the_cells_contain_are_refused(void)
{
    g_max_tree_resident.voxel_capacity = 10u;
    g_max_tree_resident.voxels = 4u;
    TEST_ASSERT_EQUAL_INT(0, max_tree_reserve(11u, &s_error));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_RESOURCE, (int)s_error.type);
    TEST_ASSERT_EQUAL_INT((int)ENGINE_MODULE_MAX_TREE, (int)s_error.module);
    TEST_ASSERT_EQUAL_UINT64(4ULL, g_max_tree_resident.voxels);
    TEST_ASSERT_EQUAL_UINT64(10ULL, g_max_tree_resident.voxel_capacity);
}

void test_no_voxel_is_refused_where_cells_are_held(void)
{
    g_max_tree_resident.voxel_capacity = 10u;
    TEST_ASSERT_EQUAL_INT(0, max_tree_reserve(0u, &s_error));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_RESOURCE, (int)s_error.type);
}

void test_the_cell_of_the_bodies_has_room_for_one_more_than_the_call_names(void)
{
    g_max_tree_resident.body_capacity = 8u;
    TEST_ASSERT_EQUAL_INT(1, max_tree_bodies_reserve(7u, &s_error));
    TEST_ASSERT_EQUAL_UINT64(8ULL, g_max_tree_resident.body_capacity);
}

void test_the_room_of_a_job_is_the_voxels_and_the_bodies(void)
{
    g_max_tree_resident.voxel_capacity = 10u;
    g_max_tree_resident.body_capacity = 8u;
    TEST_ASSERT_EQUAL_INT(1, max_tree_objects_reserve(10u, 7u, &s_error));
    // refused voxels end the call before the bodies
    TEST_ASSERT_EQUAL_INT(0, max_tree_objects_reserve(11u, 7u, &s_error));
}

void test_a_release_clears_the_state_and_keeps_the_choice_to_retain_frames(void)
{
    g_max_tree_resident.voxels = 4u;
    g_max_tree_resident.voxel_capacity = 10u;
    g_max_tree_resident.last_bodies = 3u;
    g_max_tree_resident.retaining_frames = 1;
    max_tree_resident_release();
    TEST_ASSERT_EQUAL_UINT64(0ULL, g_max_tree_resident.voxels);
    TEST_ASSERT_EQUAL_UINT64(0ULL, g_max_tree_resident.voxel_capacity);
    TEST_ASSERT_EQUAL_UINT64(0ULL, g_max_tree_resident.last_bodies);
    TEST_ASSERT_EQUAL_INT(1, g_max_tree_resident.retaining_frames);
}

void test_the_first_call_to_retain_frames_releases_and_the_next_does_not(void)
{
    g_max_tree_resident.voxel_capacity = 10u;
    TEST_ASSERT_EQUAL_INT(1, max_tree_retain_frames());
    TEST_ASSERT_EQUAL_INT(1, g_max_tree_resident.retaining_frames);
    TEST_ASSERT_EQUAL_UINT64(0ULL, g_max_tree_resident.voxel_capacity);
    g_max_tree_resident.voxel_capacity = 10u;
    TEST_ASSERT_EQUAL_INT(1, max_tree_retain_frames());
    TEST_ASSERT_EQUAL_UINT64(10ULL, g_max_tree_resident.voxel_capacity);
}

void test_a_run_that_times_no_stage_adds_no_time_and_reports_nothing(void)
{
    unsigned long long mark = 77ULL;
    max_tree_stage(2u, &mark);
    g_max_tree_profile = -1;
    max_tree_stage(2u, &mark);
    TEST_ASSERT_EQUAL_UINT64(77ULL, mark);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_max_tree_stage_us[2]);
    TEST_ASSERT_EQUAL_STRING("", reported());
}

void test_the_report_has_a_line_for_each_stage_in_whole_milliseconds(void)
{
    g_max_tree_profile = 1;
    s_max_tree_stage_us[0] = 1999ULL;
    s_max_tree_stage_us[8] = 12345678ULL;
    TEST_ASSERT_EQUAL_STRING("    codes             1 ms\n"
                             "    contract          0 ms\n"
                             "    levels            0 ms\n"
                             "    label             0 ms\n"
                             "    peak              0 ms\n"
                             "    mark              0 ms\n"
                             "    census            0 ms\n"
                             "    download          0 ms\n"
                             "    grade         12345 ms\n",
                             reported());
}

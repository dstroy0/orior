// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_residual_survey.cu: the counts of residual_survey.cu over frames of a few voxels, and the text of its report.
// The two macros below give the source a line of this suite in place of the output line of the platform.
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"
#include "unity.h"

#define SURVEY_TEST_TEXT_BYTES 2048u
#define SURVEY_TEST_VOXELS 4u
#define SURVEY_TEST_NONE 0xFFFFFFFFFFFFFFFFULL

static char s_text[SURVEY_TEST_TEXT_BYTES];
static VerbaLinea s_line;

static VerbaLinea *survey_test_line(void)
{
    return &s_line;
}

#define platform_line_out() survey_test_line()
#define platform_line_out_ended() ((void)0)
#include "engine/analysis/residual_survey/residual_survey_wrap.cu"
#undef platform_line_out
#undef platform_line_out_ended

static unsigned int s_residual[SURVEY_TEST_VOXELS * ENGINE_RESIDUAL_LIMBS];

// one limb of one voxel of the frame
static void limb_set(unsigned int voxel, unsigned int limb, unsigned int value)
{
    s_residual[(voxel * ENGINE_RESIDUAL_LIMBS) + limb] = value;
}

// the text that survey_report writes
static const char *reported(void)
{
    survey_report();
    (void)mmgr_line_finish(&s_line);
    return s_text;
}

// a survey that is on and has no frame, and a frame of levels 5, 5, 0 and one negative voxel
void setUp(void)
{
    s_survey = 1u;
    s_survey_frames = 0ULL;
    s_survey_positive = 0ULL;
    s_survey_voxels = 0ULL;
    s_survey_reached = 0u;
    s_survey_distinct_frames = 0ULL;
    s_survey_distinct_sum = 0ULL;
    s_survey_distinct_least = SURVEY_TEST_NONE;
    s_survey_distinct_max = 0ULL;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_survey_rungs, .bytes = EMBED_SIZEOF(s_survey_rungs), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_residual, .bytes = EMBED_SIZEOF(s_residual), .val = 0);
    limb_set(0u, 0u, 5u);
    limb_set(1u, 0u, 5u);
    limb_set(3u, ENGINE_RESIDUAL_LIMBS - 1u, 0x80000000u);
    s_line = mmgr_line_over(s_text, EMBED_SIZEOF(s_text));
}

void tearDown(void)
{
}

void test_the_survey_reads_nothing_before_it_is_on(void)
{
    s_survey = 0u;
    survey_residual(s_residual, SURVEY_TEST_VOXELS);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_survey_frames);
    survey_on();
    survey_residual(s_residual, SURVEY_TEST_VOXELS);
    TEST_ASSERT_EQUAL_UINT64(1ULL, s_survey_frames);
}

void test_a_negative_voxel_has_no_level(void)
{
    survey_residual(s_residual, SURVEY_TEST_VOXELS);
    TEST_ASSERT_EQUAL_UINT64(4ULL, s_survey_voxels);
    TEST_ASSERT_EQUAL_UINT64(3ULL, s_survey_positive);
    TEST_ASSERT_EQUAL_UINT(1u, s_survey_reached);
}

void test_equal_levels_count_as_one(void)
{
    survey_residual(s_residual, SURVEY_TEST_VOXELS);
    TEST_ASSERT_EQUAL_UINT64(2ULL, s_survey_distinct_sum);
    TEST_ASSERT_EQUAL_UINT64(2ULL, s_survey_distinct_least);
    TEST_ASSERT_EQUAL_UINT64(2ULL, s_survey_distinct_max);
}

void test_each_level_lands_on_its_golden_rung(void)
{
    survey_residual(s_residual, SURVEY_TEST_VOXELS);
    TEST_ASSERT_EQUAL_UINT64(1ULL, s_survey_rungs[0]);
    TEST_ASSERT_EQUAL_UINT64(2ULL, s_survey_rungs[band_of(5ULL)]);
}

void test_a_level_is_read_from_the_two_highest_limbs_of_the_frame(void)
{
    limb_set(0u, 2u, 1u);
    limb_set(0u, 1u, 7u);
    survey_residual(s_residual, SURVEY_TEST_VOXELS);
    TEST_ASSERT_EQUAL_UINT(3u, s_survey_reached);
    TEST_ASSERT_EQUAL_UINT64(1ULL, s_survey_rungs[band_of((1ULL << 32u) | 7ULL)]);
    // limb 0 lies below the two highest limbs. Voxel 1 thus reads as the level 0, as voxel 2 does
    TEST_ASSERT_EQUAL_UINT64(2ULL, s_survey_rungs[0]);
}

void test_the_least_and_the_most_come_from_separate_frames(void)
{
    survey_residual(s_residual, SURVEY_TEST_VOXELS);
    limb_set(1u, 0u, 9u);
    survey_residual(s_residual, SURVEY_TEST_VOXELS);
    TEST_ASSERT_EQUAL_UINT64(5ULL, s_survey_distinct_sum);
    TEST_ASSERT_EQUAL_UINT64(2ULL, s_survey_distinct_least);
    TEST_ASSERT_EQUAL_UINT64(3ULL, s_survey_distinct_max);
}

void test_a_survey_with_no_frame_reports_nothing(void)
{
    TEST_ASSERT_EQUAL_STRING("", reported());
}

void test_the_report_of_one_frame(void)
{
    survey_residual(s_residual, SURVEY_TEST_VOXELS);
    TEST_ASSERT_EQUAL_STRING("\n  RESIDUAL SURVEY over 1 frames, 4 voxels:\n"
                             "    positive voxels               3  (75.0% of all)\n"
                             "    limbs the residual reaches    1 of 9  (32 bits of 288)\n"
                             "    distinct levels a frame contains least 2, max 2, mean 2\n"
                             "    golden rungs occupied         2\n"
                             "    voxels by rung, where a count banded flood would step:\n"
                             "      rung 0   from 0                       1 voxels   33.33%\n"
                             "      rung 5   from 5                       2 voxels   66.66%\n",
                             reported());
}

void test_a_survey_of_no_voxels_reports_nothing(void)
{
    survey_residual(s_residual, 0u);
    TEST_ASSERT_EQUAL_STRING("", reported());
}

void test_a_frame_with_no_level_is_not_in_the_mean(void)
{
    static const unsigned int s_empty[ENGINE_RESIDUAL_LIMBS] = {0u};
    survey_residual(s_empty, 1u);
    survey_residual(s_residual, SURVEY_TEST_VOXELS);
    TEST_ASSERT_EQUAL_STRING("\n  RESIDUAL SURVEY over 2 frames, 5 voxels:\n"
                             "    positive voxels               4  (80.0% of all)\n"
                             "    limbs the residual reaches    1 of 9  (32 bits of 288)\n"
                             "    distinct levels a frame contains least 2, max 2, mean 2\n"
                             "    golden rungs occupied         2\n"
                             "    voxels by rung, where a count banded flood would step:\n"
                             "      rung 0   from 0                       1 voxels   25.00%\n"
                             "      rung 5   from 5                       2 voxels   50.00%\n",
                             reported());
}

void test_a_survey_with_no_level_reports_no_least(void)
{
    static const unsigned int s_empty[ENGINE_RESIDUAL_LIMBS] = {0u};
    survey_residual(s_empty, 1u);
    TEST_ASSERT_EQUAL_STRING("\n  RESIDUAL SURVEY over 1 frames, 1 voxels:\n"
                             "    positive voxels               1  (100.0% of all)\n"
                             "    limbs the residual reaches    0 of 9  (0 bits of 288)\n"
                             "    distinct levels a frame contains least 0, max 0, mean 0\n"
                             "    golden rungs occupied         0\n"
                             "    voxels by rung, where a count banded flood would step:\n",
                             reported());
}

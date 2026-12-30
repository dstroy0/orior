// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_fingerprint.cu: the program of fingerprint.cu, which gives a member's mass band and the band of each of its six
// second moments about its center. Each axis scales by its voxel over the common unit of the three voxels.
#include "engine/nbody/fingerprint/fingerprint_wrap.cu"
#include "memoria_operor/memoria_operor.h"
#include "unity.h"

static EngineRecordStep s_program[FINGERPRINT_STEPS];
static unsigned int s_outputs[FINGERPRINT_OUTPUTS];
static FingerprintRequest s_request;

// the first step of each moment, after the mass, the sums, the seconds, the scales, the one, the band and the square
#define FINGERPRINT_TEST_MOMENT(moment_) (16u + (6u * (moment_)))

void setUp(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_program, .bytes = EMBED_SIZEOF(s_program), .val = 0x5a);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_outputs, .bytes = EMBED_SIZEOF(s_outputs), .val = 0);
    s_request.mass_field = 7u;
    for (unsigned int axis = 0u; axis < 3u; axis += 1u)
    {
        s_request.sum_field[axis] = 20u + axis;
    }
    for (unsigned int moment = 0u; moment < FINGERPRINT_MOMENTS; moment += 1u)
    {
        s_request.moment_field[moment] = 40u + moment;
    }
    s_request.voxel_pm[0] = 4000ULL;
    s_request.voxel_pm[1] = 6000ULL;
    s_request.voxel_pm[2] = 10000ULL;
}

void tearDown(void)
{
}

void test_the_program_fills_every_step(void)
{
    TEST_ASSERT_EQUAL_UINT(52u, FINGERPRINT_STEPS);
    TEST_ASSERT_EQUAL_INT64((long)FINGERPRINT_STEPS, fingerprint_program(&s_request, s_program, s_outputs));
}

void test_a_voxel_of_zero_is_refused_and_the_program_stays(void)
{
    for (unsigned int axis = 0u; axis < 3u; axis += 1u)
    {
        FingerprintRequest request = s_request;
        request.voxel_pm[axis] = 0ULL;
        TEST_ASSERT_EQUAL_INT64(FINGERPRINT_ERROR, fingerprint_program(&request, s_program, s_outputs));
        TEST_ASSERT_EQUAL_HEX8(0x5a, ((const unsigned char *)s_program)[0]);
    }
}

void test_the_fields_are_read_in_order(void)
{
    (void)fingerprint_program(&s_request, s_program, s_outputs);
    TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_FIELD, (int)s_program[0].operation);
    TEST_ASSERT_EQUAL_UINT(7u, s_program[0].left);
    for (unsigned int axis = 0u; axis < 3u; axis += 1u)
    {
        TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_FIELD, (int)s_program[1u + axis].operation);
        TEST_ASSERT_EQUAL_UINT(20u + axis, s_program[1u + axis].left);
    }
    for (unsigned int moment = 0u; moment < FINGERPRINT_MOMENTS; moment += 1u)
    {
        TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_FIELD, (int)s_program[4u + moment].operation);
        TEST_ASSERT_EQUAL_UINT(40u + moment, s_program[4u + moment].left);
    }
}

void test_each_axis_scales_by_its_voxel_over_the_common_unit(void)
{
    (void)fingerprint_program(&s_request, s_program, s_outputs);
    static const unsigned int scale[3] = {2u, 3u, 5u};
    for (unsigned int axis = 0u; axis < 3u; axis += 1u)
    {
        TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_CONSTANT, (int)s_program[10u + axis].operation);
        TEST_ASSERT_EQUAL_UINT(scale[axis], s_program[10u + axis].left);
        TEST_ASSERT_EQUAL_UINT(0u, s_program[10u + axis].right);
    }
}

void test_a_scale_past_one_word_carries_its_high_word(void)
{
    s_request.voxel_pm[0] = 5ULL << 33u;
    s_request.voxel_pm[1] = 1ULL;
    s_request.voxel_pm[2] = 1ULL;
    (void)fingerprint_program(&s_request, s_program, s_outputs);
    TEST_ASSERT_EQUAL_UINT(0u, s_program[10].left);
    TEST_ASSERT_EQUAL_UINT(10u, s_program[10].right);
}

void test_the_mass_band_is_the_first_output(void)
{
    (void)fingerprint_program(&s_request, s_program, s_outputs);
    TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_CONSTANT, (int)s_program[13].operation);
    TEST_ASSERT_EQUAL_UINT(1u, s_program[13].left);
    TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_LADDER, (int)s_program[14].operation);
    TEST_ASSERT_EQUAL_UINT(0u, s_program[14].left);
    TEST_ASSERT_EQUAL_UINT(13u, s_program[14].right);
    TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_PRODUCT, (int)s_program[15].operation);
    TEST_ASSERT_EQUAL_UINT(0u, s_program[15].left);
    TEST_ASSERT_EQUAL_UINT(0u, s_program[15].right);
    TEST_ASSERT_EQUAL_UINT(14u, s_outputs[0]);
}

void test_each_moment_is_the_band_of_its_scaled_central_moment(void)
{
    (void)fingerprint_program(&s_request, s_program, s_outputs);
    static const unsigned int first_axis[FINGERPRINT_MOMENTS] = {0u, 1u, 2u, 0u, 0u, 1u};
    static const unsigned int second_axis[FINGERPRINT_MOMENTS] = {0u, 1u, 2u, 1u, 2u, 2u};
    for (unsigned int moment = 0u; moment < FINGERPRINT_MOMENTS; moment += 1u)
    {
        const unsigned int first = FINGERPRINT_TEST_MOMENT(moment);
        TEST_ASSERT_EQUAL_UINT(0u, s_program[first].left);
        TEST_ASSERT_EQUAL_UINT(4u + moment, s_program[first].right);
        TEST_ASSERT_EQUAL_UINT(1u + first_axis[moment], s_program[first + 1u].left);
        TEST_ASSERT_EQUAL_UINT(1u + second_axis[moment], s_program[first + 1u].right);
        TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_DIFFERENCE, (int)s_program[first + 2u].operation);
        TEST_ASSERT_EQUAL_UINT(10u + first_axis[moment], s_program[first + 3u].right);
        TEST_ASSERT_EQUAL_UINT(10u + second_axis[moment], s_program[first + 4u].right);
        TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_LADDER, (int)s_program[first + 5u].operation);
        TEST_ASSERT_EQUAL_UINT(first + 4u, s_program[first + 5u].left);
        TEST_ASSERT_EQUAL_UINT(15u, s_program[first + 5u].right);
        TEST_ASSERT_EQUAL_UINT(first + 5u, s_outputs[1u + moment]);
    }
}

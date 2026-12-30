// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_contact_side.cu: the two programs of contact_side.cu. The difference program gives the scaled difference of two
// members' weighted sums on each axis. The sign program gives the dot of a difference before and after, and whether
// the two sit on the same side or crossed.
#include "engine/nbody/contact_side/contact_side_wrap.cu"
#include "memoria_operor/memoria_operor.h"
#include "unity.h"

static EngineRecordStep s_program[CONTACT_SIDE_DIFFERENCE_STEPS];
static unsigned int s_outputs[CONTACT_SIDE_DIFFERENCE_OUTPUTS];
static ContactSideDifferenceRequest s_difference;
static ContactSideSignRequest s_sign;

void setUp(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_program, .bytes = EMBED_SIZEOF(s_program), .val = 0x5a);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_outputs, .bytes = EMBED_SIZEOF(s_outputs), .val = 0);
    s_difference.mass_field = 6u;
    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
    {
        s_difference.sum_field[axis] = 10u + axis;
        s_sign.difference_field[axis] = 30u + axis;
    }
    s_difference.voxel_pm[0] = 300ULL;
    s_difference.voxel_pm[1] = 500ULL;
    s_difference.voxel_pm[2] = 700ULL;
}

void tearDown(void)
{
}

void test_the_difference_program_fills_every_step(void)
{
    TEST_ASSERT_EQUAL_UINT(23u, CONTACT_SIDE_DIFFERENCE_STEPS);
    TEST_ASSERT_EQUAL_INT64((long)CONTACT_SIDE_DIFFERENCE_STEPS,
                            contact_side_difference_program(&s_difference, s_program, s_outputs));
}

void test_a_voxel_of_zero_is_refused_and_the_program_stays(void)
{
    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
    {
        ContactSideDifferenceRequest request = s_difference;
        request.voxel_pm[axis] = 0ULL;
        TEST_ASSERT_EQUAL_INT64(CONTACT_SIDE_ERROR, contact_side_difference_program(&request, s_program, s_outputs));
        TEST_ASSERT_EQUAL_HEX8(0x5a, ((const unsigned char *)s_program)[0]);
    }
}

void test_the_masses_are_read_from_both_members(void)
{
    (void)contact_side_difference_program(&s_difference, s_program, s_outputs);
    TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_FIELD, (int)s_program[0].operation);
    TEST_ASSERT_EQUAL_UINT(6u, s_program[0].left);
    TEST_ASSERT_EQUAL_UINT(CONTACT_SIDE_ONE, s_program[0].member);
    TEST_ASSERT_EQUAL_UINT(6u, s_program[1].left);
    TEST_ASSERT_EQUAL_UINT(CONTACT_SIDE_OTHER, s_program[1].member);
}

void test_each_axis_crosses_each_sum_with_the_other_mass_and_scales_the_difference(void)
{
    (void)contact_side_difference_program(&s_difference, s_program, s_outputs);
    static const unsigned int scale[ENGINE_AXES] = {3u, 5u, 7u};
    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
    {
        const unsigned int first = 2u + (7u * axis);
        TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_CONSTANT, (int)s_program[first].operation);
        TEST_ASSERT_EQUAL_UINT(scale[axis], s_program[first].left);
        TEST_ASSERT_EQUAL_UINT(10u + axis, s_program[first + 1u].left);
        TEST_ASSERT_EQUAL_UINT(CONTACT_SIDE_ONE, s_program[first + 1u].member);
        TEST_ASSERT_EQUAL_UINT(10u + axis, s_program[first + 2u].left);
        TEST_ASSERT_EQUAL_UINT(CONTACT_SIDE_OTHER, s_program[first + 2u].member);
        TEST_ASSERT_EQUAL_UINT(first + 1u, s_program[first + 3u].left);
        TEST_ASSERT_EQUAL_UINT(1u, s_program[first + 3u].right);
        TEST_ASSERT_EQUAL_UINT(first + 2u, s_program[first + 4u].left);
        TEST_ASSERT_EQUAL_UINT(0u, s_program[first + 4u].right);
        TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_DIFFERENCE, (int)s_program[first + 5u].operation);
        TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_PRODUCT, (int)s_program[first + 6u].operation);
        TEST_ASSERT_EQUAL_UINT(first + 5u, s_program[first + 6u].left);
        TEST_ASSERT_EQUAL_UINT(first, s_program[first + 6u].right);
        TEST_ASSERT_EQUAL_UINT(first + 6u, s_outputs[axis]);
    }
}

void test_the_sign_program_fills_every_step(void)
{
    TEST_ASSERT_EQUAL_UINT(18u, CONTACT_SIDE_SIGN_STEPS);
    TEST_ASSERT_EQUAL_INT64((long)CONTACT_SIDE_SIGN_STEPS, contact_side_sign_program(&s_sign, s_program, s_outputs));
}

void test_the_dot_sums_each_axis_before_times_after(void)
{
    (void)contact_side_sign_program(&s_sign, s_program, s_outputs);
    TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_CONSTANT, (int)s_program[0].operation);
    TEST_ASSERT_EQUAL_UINT(1u, s_program[0].left);
    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
    {
        const unsigned int first = (axis == 0u) ? 1u : (4u * axis);
        TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_FIELD_SIGNED, (int)s_program[first].operation);
        TEST_ASSERT_EQUAL_UINT(30u + axis, s_program[first].left);
        TEST_ASSERT_EQUAL_UINT(CONTACT_SIDE_BEFORE, s_program[first].member);
        TEST_ASSERT_EQUAL_UINT(CONTACT_SIDE_AFTER, s_program[first + 1u].member);
        TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_PRODUCT, (int)s_program[first + 2u].operation);
    }
    TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_SUM, (int)s_program[7].operation);
    TEST_ASSERT_EQUAL_UINT(3u, s_program[7].left);
    TEST_ASSERT_EQUAL_UINT(6u, s_program[7].right);
    TEST_ASSERT_EQUAL_UINT(7u, s_program[11].left);
    TEST_ASSERT_EQUAL_UINT(10u, s_program[11].right);
    TEST_ASSERT_EQUAL_UINT(11u, s_outputs[CONTACT_SIDE_DOT]);
}

void test_the_side_gives_same_and_crossed_from_one_compare(void)
{
    (void)contact_side_sign_program(&s_sign, s_program, s_outputs);
    TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_COMPARE, (int)s_program[13].operation);
    TEST_ASSERT_EQUAL_UINT(12u, s_program[13].left);
    TEST_ASSERT_EQUAL_UINT(0u, s_program[13].right);
    TEST_ASSERT_EQUAL_UINT(15u, s_outputs[CONTACT_SIDE_SAME]);
    TEST_ASSERT_EQUAL_UINT(13u, s_program[15].left);
    TEST_ASSERT_EQUAL_UINT(14u, s_program[15].right);
    TEST_ASSERT_EQUAL_UINT(17u, s_outputs[CONTACT_SIDE_CROSSED]);
    TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_DIFFERENCE, (int)s_program[16].operation);
    TEST_ASSERT_EQUAL_UINT(13u, s_program[17].left);
    TEST_ASSERT_EQUAL_UINT(16u, s_program[17].right);
}

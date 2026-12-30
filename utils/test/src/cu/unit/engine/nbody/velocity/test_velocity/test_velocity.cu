// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_velocity.cu: the program of velocity.cu over an earlier, a later and a lag member. For each axis it takes the
// change of the mass-weighted sum, compares it with the lag times both masses, and gives 1 where they agree.
#include "engine/nbody/velocity/velocity_wrap.cu"
#include "memoria_operor/memoria_operor.h"
#include "unity.h"

static EngineRecordStep s_program[VELOCITY_STEPS];
static unsigned int s_outputs[VELOCITY_OUTPUTS];

// the first step of each axis, after the two masses, the one and the product of the masses
#define VELOCITY_TEST_AXIS(axis_) (4u + (VELOCITY_PER_AXIS * (axis_)))

void setUp(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_program, .bytes = EMBED_SIZEOF(s_program), .val = 0x5a);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_outputs, .bytes = EMBED_SIZEOF(s_outputs), .val = 0);
    VelocityRequest request;
    request.mass_field = 9u;
    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
    {
        request.sum_field[axis] = 20u + axis;
        request.lag_field[axis] = 30u + axis;
    }
    (void)velocity_program(&request, s_program, s_outputs);
}

void tearDown(void)
{
}

void test_the_program_fills_every_step(void)
{
    TEST_ASSERT_EQUAL_UINT(42u, VELOCITY_STEPS);
    VelocityRequest request;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &request, .bytes = EMBED_SIZEOF(request), .val = 0);
    TEST_ASSERT_EQUAL_INT64((long)VELOCITY_STEPS, velocity_program(&request, s_program, s_outputs));
}

void test_the_masses_are_read_from_the_earlier_and_later_members_and_multiplied(void)
{
    TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_FIELD, (int)s_program[0].operation);
    TEST_ASSERT_EQUAL_UINT(9u, s_program[0].left);
    TEST_ASSERT_EQUAL_UINT(VELOCITY_EARLIER, s_program[0].member);
    TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_FIELD, (int)s_program[1].operation);
    TEST_ASSERT_EQUAL_UINT(9u, s_program[1].left);
    TEST_ASSERT_EQUAL_UINT(VELOCITY_LATER, s_program[1].member);
    TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_CONSTANT, (int)s_program[2].operation);
    TEST_ASSERT_EQUAL_UINT(1u, s_program[2].left);
    TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_PRODUCT, (int)s_program[3].operation);
    TEST_ASSERT_EQUAL_UINT(0u, s_program[3].left);
    TEST_ASSERT_EQUAL_UINT(1u, s_program[3].right);
    TEST_ASSERT_EQUAL_UINT(3u, s_outputs[VELOCITY_DENOMINATOR]);
}

void test_each_axis_takes_the_change_of_its_weighted_sum(void)
{
    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
    {
        const unsigned int first = VELOCITY_TEST_AXIS(axis);
        TEST_ASSERT_EQUAL_UINT(20u + axis, s_program[first].left);
        TEST_ASSERT_EQUAL_UINT(VELOCITY_EARLIER, s_program[first].member);
        TEST_ASSERT_EQUAL_UINT(20u + axis, s_program[first + 1u].left);
        TEST_ASSERT_EQUAL_UINT(VELOCITY_LATER, s_program[first + 1u].member);
        // the later sum times the earlier mass, less the earlier sum times the later mass
        TEST_ASSERT_EQUAL_UINT(first + 1u, s_program[first + 2u].left);
        TEST_ASSERT_EQUAL_UINT(0u, s_program[first + 2u].right);
        TEST_ASSERT_EQUAL_UINT(first, s_program[first + 3u].left);
        TEST_ASSERT_EQUAL_UINT(1u, s_program[first + 3u].right);
        TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_DIFFERENCE, (int)s_program[first + 4u].operation);
        TEST_ASSERT_EQUAL_UINT(first + 4u, s_outputs[VELOCITY_CHANGE + axis]);
    }
}

void test_each_axis_compares_the_change_with_the_lag_times_both_masses(void)
{
    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
    {
        const unsigned int first = VELOCITY_TEST_AXIS(axis);
        TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_FIELD_SIGNED, (int)s_program[first + 5u].operation);
        TEST_ASSERT_EQUAL_UINT(30u + axis, s_program[first + 5u].left);
        TEST_ASSERT_EQUAL_UINT(VELOCITY_LAG, s_program[first + 5u].member);
        TEST_ASSERT_EQUAL_UINT(3u, s_program[first + 6u].right);
        TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_ABSOLUTE, (int)s_program[first + 8u].operation);
        TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_COMPARE, (int)s_program[first + 9u].operation);
        TEST_ASSERT_EQUAL_UINT(3u, s_program[first + 9u].left);
        TEST_ASSERT_EQUAL_UINT(first + 8u, s_program[first + 9u].right);
        TEST_ASSERT_EQUAL_UINT(first + 11u, s_outputs[VELOCITY_AGREES + axis]);
    }
}

void test_the_last_two_steps_multiply_the_agreement_of_every_axis(void)
{
    const unsigned int both = VELOCITY_TEST_AXIS(ENGINE_AXES);
    TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_PRODUCT, (int)s_program[both].operation);
    TEST_ASSERT_EQUAL_UINT(s_outputs[VELOCITY_AGREES], s_program[both].left);
    TEST_ASSERT_EQUAL_UINT(s_outputs[VELOCITY_AGREES + 1u], s_program[both].right);
    TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_PRODUCT, (int)s_program[both + 1u].operation);
    TEST_ASSERT_EQUAL_UINT(both, s_program[both + 1u].left);
    TEST_ASSERT_EQUAL_UINT(s_outputs[VELOCITY_AGREES + 2u], s_program[both + 1u].right);
    TEST_ASSERT_EQUAL_UINT(VELOCITY_STEPS - 1u, s_outputs[VELOCITY_ALL_AGREE]);
}

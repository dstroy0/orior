// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_residual.cu: the program of residual.cu. Both terms take the comb, the smooth and its spaced pairs, and then the
// save. The background then takes its smooth and its pairs, and the last step subtracts it at its gain.
#include "engine/analysis/residual/residual_wrap.cu"
#include "memoria_operor/memoria_operor.h"
#include "unity.h"

static EngineStep s_program[RESIDUAL_STEPS];
static EngineError s_error;
static EngineResidualRequest s_request;

// the step of the save, after the comb, the smooth and the spaced pairs of both terms
#define RESIDUAL_TEST_SAVE (2u + ENGINE_SPACINGS)

void setUp(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_program, .bytes = EMBED_SIZEOF(s_program), .val = 0x5a);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_error, .bytes = EMBED_SIZEOF(s_error), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_request, .bytes = EMBED_SIZEOF(s_request), .val = 0);
    s_request.error = &s_error;
    s_request.comb[0] = 1u;
    s_request.comb[1] = 5u;
    s_request.comb[2] = 2u;
    s_request.smooth_orders[0] = 3u;
    s_request.smooth_orders[1] = 1u;
    s_request.smooth_orders[2] = 2u;
    s_request.background_orders[0] = 4u;
    s_request.background_orders[1] = 2u;
    s_request.background_orders[2] = 6u;
    s_request.smooth_spaced[0][1] = 2u;
    s_request.background_spaced[2][3] = 1u;
    s_request.background_spaced[1][0] = 4u;
}

void tearDown(void)
{
}

void test_the_program_fills_every_step(void)
{
    TEST_ASSERT_EQUAL_UINT(69u, RESIDUAL_STEPS);
    TEST_ASSERT_EQUAL_INT64((long)RESIDUAL_STEPS, residual_program(&s_request, s_program));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_NONE, (int)s_error.type);
}

void test_both_terms_take_the_comb_and_the_smooth_before_the_save(void)
{
    (void)residual_program(&s_request, s_program);
    TEST_ASSERT_EQUAL_INT((int)ENGINE_COMB, (int)s_program[0].operation);
    TEST_ASSERT_EQUAL_UINT(1u, s_program[0].orders[0]);
    TEST_ASSERT_EQUAL_UINT(5u, s_program[0].orders[1]);
    TEST_ASSERT_EQUAL_UINT(2u, s_program[0].orders[2]);
    TEST_ASSERT_EQUAL_INT((int)ENGINE_SMOOTH, (int)s_program[1].operation);
    TEST_ASSERT_EQUAL_UINT(3u, s_program[1].orders[0]);
    TEST_ASSERT_EQUAL_UINT(1u, s_program[1].orders[1]);
    TEST_ASSERT_EQUAL_UINT(2u, s_program[1].orders[2]);
    TEST_ASSERT_EQUAL_INT((int)ENGINE_SAVE, (int)s_program[RESIDUAL_TEST_SAVE].operation);
}

void test_each_spacing_is_a_step_of_its_own_in_order(void)
{
    (void)residual_program(&s_request, s_program);
    for (unsigned int spacing = 0u; spacing < ENGINE_SPACINGS; spacing += 1u)
    {
        const EngineStep *const smooth = &s_program[2u + spacing];
        TEST_ASSERT_EQUAL_INT((int)ENGINE_SPACED, (int)smooth->operation);
        TEST_ASSERT_EQUAL_UINT(spacing, smooth->shift);
        const EngineStep *const background = &s_program[RESIDUAL_TEST_SAVE + 2u + spacing];
        TEST_ASSERT_EQUAL_INT((int)ENGINE_SPACED, (int)background->operation);
        TEST_ASSERT_EQUAL_UINT(spacing, background->shift);
    }
    TEST_ASSERT_EQUAL_UINT(2u, s_program[3].orders[0]);
    TEST_ASSERT_EQUAL_UINT(0u, s_program[3].orders[1]);
    TEST_ASSERT_EQUAL_UINT(4u, s_program[RESIDUAL_TEST_SAVE + 2u].orders[1]);
    TEST_ASSERT_EQUAL_UINT(1u, s_program[RESIDUAL_TEST_SAVE + 5u].orders[2]);
}

void test_the_background_takes_its_smooth_after_the_save(void)
{
    (void)residual_program(&s_request, s_program);
    const EngineStep *const background = &s_program[RESIDUAL_TEST_SAVE + 1u];
    TEST_ASSERT_EQUAL_INT((int)ENGINE_SMOOTH, (int)background->operation);
    TEST_ASSERT_EQUAL_UINT(4u, background->orders[0]);
    TEST_ASSERT_EQUAL_UINT(2u, background->orders[1]);
    TEST_ASSERT_EQUAL_UINT(6u, background->orders[2]);
}

void test_the_gain_is_the_background_orders_and_two_bits_a_pair(void)
{
    (void)residual_program(&s_request, s_program);
    const EngineStep *const last = &s_program[RESIDUAL_STEPS - 1u];
    TEST_ASSERT_EQUAL_INT((int)ENGINE_SCALE_SUBTRACT, (int)last->operation);
    TEST_ASSERT_EQUAL_UINT(22u, last->shift);
}

void test_a_request_without_an_error_record_is_refused(void)
{
    TEST_ASSERT_EQUAL_INT64(RESIDUAL_ERROR, residual_program(EMBED_NULL, s_program));
    s_request.error = EMBED_NULL;
    TEST_ASSERT_EQUAL_INT64(RESIDUAL_ERROR, residual_program(&s_request, s_program));
    TEST_ASSERT_EQUAL_HEX8(0x5a, ((const unsigned char *)s_program)[0]);
}

void test_a_missing_program_is_a_request_error_of_the_residual(void)
{
    TEST_ASSERT_EQUAL_INT64(RESIDUAL_ERROR, residual_program(&s_request, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
    TEST_ASSERT_EQUAL_INT((int)ENGINE_MODULE_RESIDUAL, (int)s_error.module);
}

void test_an_odd_background_order_is_refused_and_the_program_stays(void)
{
    s_request.background_orders[1] = 3u;
    TEST_ASSERT_EQUAL_INT64(RESIDUAL_ERROR, residual_program(&s_request, s_program));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
    TEST_ASSERT_EQUAL_HEX8(0x5a, ((const unsigned char *)s_program)[0]);
}

void test_a_gain_past_one_word_is_refused(void)
{
    s_request.background_spaced[0][0] = 0x80000000u;
    TEST_ASSERT_EQUAL_INT64(RESIDUAL_ERROR, residual_program(&s_request, s_program));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
}

// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_key_schedule.cu: the two layouts of key_schedule.cu. The layout of a key has the sweeps, the weights and the
// bits of a lane. The layout of a record program has the steps, the register file, the tables and the outputs
#include "engine/analysis/key_schedule/key_schedule_wrap.cu"
#include "unity.h"

#define KEY_TEST_TERMS 40u
#define KEY_TEST_LIMBS 14u
#define KEY_TEST_STEPS 4u
// the least count of outputs of 8193 bits that passes a 31-bit count
#define KEY_TEST_OUTPUTS 262113u

static EngineKeyTerm s_term[KEY_TEST_TERMS];
static unsigned int s_limbs[KEY_TEST_LIMBS];
static EngineKey s_key;
static EngineKeyLayout s_layout;

static EngineRecordTerm s_step[KEY_TEST_STEPS];
static unsigned int s_output[KEY_TEST_OUTPUTS];
static EngineRecordTable s_table[2];
static unsigned int s_table_values[12];
static EngineRecordKey s_program;
static EngineRecordLayout s_record;
static unsigned int s_field_offset[2];
static unsigned int s_in_limbs[ENGINE_RECORD_MEMBERS_MAX];
static KeyScheduleRecordRequest s_request;

static EngineError s_error;

static void row_set(EngineKeyRow *row, unsigned long long taps, unsigned long long limbs, unsigned long long first,
                    unsigned long long growth_bits)
{
    row->taps = taps;
    row->limbs = limbs;
    row->first = first;
    row->growth_bits = growth_bits;
}

static void step_set(unsigned int step, EngineRecordOperation operation, unsigned int left, unsigned int right,
                     unsigned int bits)
{
    s_step[step].operation = operation;
    s_step[step].left = left;
    s_step[step].right = right;
    s_step[step].bits = bits;
}

static void error_is(EngineErrorType type, const void *object)
{
    TEST_ASSERT_EQUAL_INT((int)type, (int)s_error.type);
    TEST_ASSERT_EQUAL_INT((int)ENGINE_MODULE_KEY_SCHEDULE, (int)s_error.module);
    TEST_ASSERT_EQUAL_PTR(object, (const void *)s_error.evacaddr);
}

// each term has rows of 3, 5 and 1 taps, and the row of 5 taps has two limbs. The program is a chain of four steps of
// one limb, and its output is the last
void setUp(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_term, .bytes = EMBED_SIZEOF(s_term), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_layout, .bytes = EMBED_SIZEOF(s_layout), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_step, .bytes = EMBED_SIZEOF(s_step), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_program, .bytes = EMBED_SIZEOF(s_program), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_record, .bytes = EMBED_SIZEOF(s_record), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_error, .bytes = EMBED_SIZEOF(s_error), .val = 0);
    for (unsigned int term = 0u; term < KEY_TEST_TERMS; term += 1u)
    {
        row_set(&s_term[term].row[0], 3ULL, 1ULL, 0ULL, 4ULL);
        row_set(&s_term[term].row[1], 5ULL, 2ULL, 3ULL, 40ULL);
        row_set(&s_term[term].row[2], 1ULL, 1ULL, 13ULL, 4ULL);
    }
    for (unsigned int limb = 0u; limb < KEY_TEST_LIMBS; limb += 1u)
    {
        s_limbs[limb] = 100u + limb;
    }
    s_key.terms = 1u;
    s_key.term = s_term;
    s_key.limbs = s_limbs;
    s_key.limb_count = KEY_TEST_LIMBS;

    step_set(0u, ENGINE_RECORD_FIELD, 1u, 0u, 8u);
    step_set(1u, ENGINE_RECORD_SUM, 0u, 0u, 9u);
    step_set(2u, ENGINE_RECORD_SUM, 1u, 1u, 10u);
    step_set(3u, ENGINE_RECORD_SUM, 2u, 2u, 11u);
    s_output[0] = 3u;
    for (unsigned int value = 0u; value < 12u; value += 1u)
    {
        s_table_values[value] = 500u + value;
    }
    // four entries of two limbs, then four of one
    s_table[0].index_bits = 2u;
    s_table[0].out_bits = 33u;
    s_table[0].values = s_table_values;
    s_table[1].index_bits = 2u;
    s_table[1].out_bits = 8u;
    s_table[1].values = s_table_values + 8;
    s_program.steps = KEY_TEST_STEPS;
    s_program.members = 1u;
    s_program.term = s_step;
    s_program.outputs = 1u;
    s_program.output = s_output;
    s_field_offset[0] = 0u;
    s_field_offset[1] = 32u;
    s_in_limbs[0] = 2u;
    s_in_limbs[1] = 0u;
    s_in_limbs[2] = 0u;
    s_request.key = &s_program;
    s_request.field_offset = s_field_offset;
    s_request.fields = 2u;
    s_request.in_limbs = s_in_limbs;
    s_request.reuse = 0;
    s_request.layout = &s_record;
    s_request.error = &s_error;
}

void tearDown(void)
{
    key_schedule_release(&s_layout);
    key_schedule_record_release(&s_record);
}

void test_the_growth_of_a_count_is_the_bits_of_the_count_less_one(void)
{
    TEST_ASSERT_EQUAL_UINT64(0ULL, key_schedule_count_growth_bits(1ULL));
    TEST_ASSERT_EQUAL_UINT64(1ULL, key_schedule_count_growth_bits(2ULL));
    TEST_ASSERT_EQUAL_UINT64(2ULL, key_schedule_count_growth_bits(4ULL));
    TEST_ASSERT_EQUAL_UINT64(3ULL, key_schedule_count_growth_bits(5ULL));
}

void test_a_key_with_nothing_to_lay_out_is_refused(void)
{
    TEST_ASSERT_EQUAL_INT64(KEY_SCHEDULE_ERROR, key_schedule_layout(&s_key, &s_layout, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT64(KEY_SCHEDULE_ERROR, key_schedule_layout(EMBED_NULL, &s_layout, &s_error));
    error_is(ENGINE_ERROR_REQUEST, EMBED_NULL);
    s_key.terms = 0u;
    s_error.type = (EngineErrorType)0;
    TEST_ASSERT_EQUAL_INT64(KEY_SCHEDULE_ERROR, key_schedule_layout(&s_key, &s_layout, &s_error));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
}

void test_the_sweeps_run_over_the_axes_0_2_1_and_widen_as_they_grow(void)
{
    TEST_ASSERT_EQUAL_INT64(65, key_schedule_layout(&s_key, &s_layout, &s_error));
    const DeviceSweep *const sweep = s_layout.term_table[0].sweep;
    TEST_ASSERT_EQUAL_UINT(0u, sweep[0].axis);
    TEST_ASSERT_EQUAL_UINT(2u, sweep[1].axis);
    TEST_ASSERT_EQUAL_UINT(1u, sweep[2].axis);
    // 16 bits grow to 20, 24 and 64
    TEST_ASSERT_EQUAL_UINT(1u, sweep[0].out_limbs);
    TEST_ASSERT_EQUAL_UINT(1u, sweep[1].out_limbs);
    TEST_ASSERT_EQUAL_UINT(2u, sweep[2].out_limbs);
    TEST_ASSERT_EQUAL_UINT(1u, sweep[2].in_limbs);
    TEST_ASSERT_EQUAL_UINT(65u, s_layout.bits);
    TEST_ASSERT_EQUAL_UINT(5u, s_layout.columns);
}

void test_each_sweep_reads_the_planes_that_the_one_before_it_writes(void)
{
    s_key.terms = 2u;
    (void)key_schedule_layout(&s_key, &s_layout, &s_error);
    for (unsigned int term = 0u; term < 2u; term += 1u)
    {
        const DeviceSweep *const sweep = s_layout.term_table[term].sweep;
        TEST_ASSERT_EQUAL_UINT(ENGINE_FROM_ATOM, sweep[0].in_plane);
        TEST_ASSERT_EQUAL_UINT(2u * term, sweep[0].out_plane);
        TEST_ASSERT_EQUAL_UINT(2u * term, sweep[1].in_plane);
        TEST_ASSERT_EQUAL_UINT((2u * term) + 1u, sweep[1].out_plane);
        TEST_ASSERT_EQUAL_UINT((2u * term) + 1u, sweep[2].in_plane);
        TEST_ASSERT_EQUAL_UINT(ENGINE_FROM_ATOM, sweep[2].out_plane);
    }
    TEST_ASSERT_EQUAL_UINT(4u, s_layout.planes);
}

void test_the_weights_are_in_the_order_of_the_sweeps(void)
{
    static const unsigned int expected[KEY_TEST_LIMBS] = {100u, 101u, 102u, 113u, 103u, 104u, 105u,
                                                          106u, 107u, 108u, 109u, 110u, 111u, 112u};
    (void)key_schedule_layout(&s_key, &s_layout, &s_error);
    TEST_ASSERT_EQUAL_UINT64(KEY_TEST_LIMBS, s_layout.weight_count);
    TEST_ASSERT_EQUAL_UINT_ARRAY(expected, s_layout.weights, KEY_TEST_LIMBS);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_layout.term_table[0].sweep[0].weights);
    TEST_ASSERT_EQUAL_UINT64(3ULL, s_layout.term_table[0].sweep[1].weights);
    TEST_ASSERT_EQUAL_UINT64(4ULL, s_layout.term_table[0].sweep[2].weights);
}

void test_the_range_of_an_axis_is_half_the_taps_of_its_widest_row(void)
{
    s_key.terms = 2u;
    s_term[1].row[0].taps = 1ULL;
    (void)key_schedule_layout(&s_key, &s_layout, &s_error);
    TEST_ASSERT_EQUAL_UINT64(1ULL, s_layout.range[0]);
    TEST_ASSERT_EQUAL_UINT64(2ULL, s_layout.range[1]);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_layout.range[2]);
}

void test_the_lane_has_room_for_the_shift_and_for_the_sum_of_the_terms(void)
{
    s_key.terms = 3u;
    s_term[1].shift = 7ULL;
    s_term[1].negative = 1u;
    // 64 bits, a shift of 7, 2 bits for three terms and the sign
    TEST_ASSERT_EQUAL_INT64(74, key_schedule_layout(&s_key, &s_layout, &s_error));
    TEST_ASSERT_EQUAL_UINT(7u, s_layout.term_table[1].shift);
    TEST_ASSERT_EQUAL_UINT(1u, s_layout.term_table[1].negative);
    TEST_ASSERT_EQUAL_UINT(0u, s_layout.term_table[2].negative);
}

void test_a_row_of_too_many_weights_is_refused(void)
{
    s_term[0].row[1].taps = 1ULL << 29u;
    TEST_ASSERT_EQUAL_INT64(KEY_SCHEDULE_ERROR, key_schedule_layout(&s_key, &s_layout, &s_error));
    error_is(ENGINE_ERROR_REQUEST, &s_term[0].row[1]);
    TEST_ASSERT_NULL(s_layout.term_table);
}

void test_a_row_whose_count_of_weights_passes_a_word_is_refused(void)
{
    // the product is 2^64, which a word holds as 0
    s_term[0].row[1].taps = 1ULL << 32u;
    s_term[0].row[1].limbs = 1ULL << 32u;
    TEST_ASSERT_EQUAL_INT64(KEY_SCHEDULE_ERROR, key_schedule_layout(&s_key, &s_layout, &s_error));
    error_is(ENGINE_ERROR_REQUEST, &s_term[0].row[1]);
}

void test_a_growth_that_brings_the_bits_past_a_word_is_refused(void)
{
    // 16 bits and this growth are 2^64, which a word holds as 0
    s_term[0].row[0].growth_bits = 0ULL - 16ULL;
    TEST_ASSERT_EQUAL_INT64(KEY_SCHEDULE_ERROR, key_schedule_layout(&s_key, &s_layout, &s_error));
    error_is(ENGINE_ERROR_REQUEST, &s_term[0].row[0]);
}

void test_more_planes_than_a_31_bit_count_are_refused(void)
{
    // each term has two planes of almost 2^26 limbs
    s_key.terms = KEY_TEST_TERMS;
    for (unsigned int term = 0u; term < KEY_TEST_TERMS; term += 1u)
    {
        s_term[term].row[0].growth_bits = 0x7FFFF000ULL;
    }
    TEST_ASSERT_EQUAL_INT64(KEY_SCHEDULE_ERROR, key_schedule_layout(&s_key, &s_layout, &s_error));
    error_is(ENGINE_ERROR_REQUEST, &s_key);
}

void test_a_shift_or_a_lane_past_a_31_bit_count_is_refused(void)
{
    s_term[0].shift = 0x80000000ULL;
    TEST_ASSERT_EQUAL_INT64(KEY_SCHEDULE_ERROR, key_schedule_layout(&s_key, &s_layout, &s_error));
    error_is(ENGINE_ERROR_REQUEST, &s_term[0].shift);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_error, .bytes = EMBED_SIZEOF(s_error), .val = 0);
    s_term[0].shift = 0x7FFFFFFFULL;
    TEST_ASSERT_EQUAL_INT64(KEY_SCHEDULE_ERROR, key_schedule_layout(&s_key, &s_layout, &s_error));
    error_is(ENGINE_ERROR_REQUEST, &s_key);
}

void test_a_record_request_that_lacks_a_part_is_refused(void)
{
    TEST_ASSERT_EQUAL_INT64(KEY_SCHEDULE_ERROR, key_schedule_record_layout(EMBED_NULL));
    s_request.error = EMBED_NULL;
    TEST_ASSERT_EQUAL_INT64(KEY_SCHEDULE_ERROR, key_schedule_record_layout(&s_request));
    s_request.error = &s_error;
    s_program.members = ENGINE_RECORD_MEMBERS_MAX + 1u;
    TEST_ASSERT_EQUAL_INT64(KEY_SCHEDULE_ERROR, key_schedule_record_layout(&s_request));
    error_is(ENGINE_ERROR_REQUEST, &s_program);
}

void test_a_member_of_no_limb_is_refused(void)
{
    s_program.members = 2u;
    TEST_ASSERT_EQUAL_INT64(KEY_SCHEDULE_ERROR, key_schedule_record_layout(&s_request));
    error_is(ENGINE_ERROR_REQUEST, &s_in_limbs[1]);
}

void test_each_step_has_a_register_of_its_own_with_no_reuse(void)
{
    TEST_ASSERT_EQUAL_INT64(4, key_schedule_record_layout(&s_request));
    for (unsigned int step = 0u; step < KEY_TEST_STEPS; step += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(step, s_record.step_table[step].place);
    }
    TEST_ASSERT_EQUAL_UINT(4u, s_record.steps);
    TEST_ASSERT_EQUAL_UINT(1u, s_record.members);
    TEST_ASSERT_EQUAL_UINT(2u, s_record.in_limbs[0]);
}

void test_a_register_is_used_again_after_its_last_reader(void)
{
    s_request.reuse = 1;
    TEST_ASSERT_EQUAL_INT64(2, key_schedule_record_layout(&s_request));
    TEST_ASSERT_EQUAL_UINT(0u, s_record.step_table[0].place);
    TEST_ASSERT_EQUAL_UINT(1u, s_record.step_table[1].place);
    TEST_ASSERT_EQUAL_UINT(0u, s_record.step_table[2].place);
    TEST_ASSERT_EQUAL_UINT(1u, s_record.step_table[3].place);
}

void test_a_field_takes_its_offset_and_its_bits(void)
{
    (void)key_schedule_record_layout(&s_request);
    TEST_ASSERT_EQUAL_UINT(32u, s_record.step_table[0].left);
    TEST_ASSERT_EQUAL_UINT(8u, s_record.step_table[0].right);
    TEST_ASSERT_EQUAL_UINT(1u, s_record.step_table[0].limbs);
}

void test_a_field_past_the_limbs_of_its_member_is_refused(void)
{
    s_step[0].bits = 32u;
    TEST_ASSERT_EQUAL_INT64(4, key_schedule_record_layout(&s_request));
    key_schedule_record_release(&s_record);
    s_step[0].bits = 33u;
    TEST_ASSERT_EQUAL_INT64(KEY_SCHEDULE_ERROR, key_schedule_record_layout(&s_request));
    error_is(ENGINE_ERROR_REQUEST, &s_step[0]);
    TEST_ASSERT_NULL(s_record.step_table);
}

void test_a_constant_has_its_low_word_left_and_its_high_word_right(void)
{
    step_set(0u, ENGINE_RECORD_CONSTANT, 0u, 0u, 40u);
    s_step[0].constant = 0x0000001200000034ULL;
    (void)key_schedule_record_layout(&s_request);
    TEST_ASSERT_EQUAL_UINT(0x34u, s_record.step_table[0].left);
    TEST_ASSERT_EQUAL_UINT(0x12u, s_record.step_table[0].right);
    TEST_ASSERT_EQUAL_UINT(2u, s_record.step_table[0].limbs);
    TEST_ASSERT_EQUAL_UINT(2u, s_record.step_table[1].left_limbs);
}

void test_a_wrap_has_its_width_and_the_limbs_of_the_register_that_it_reads(void)
{
    step_set(1u, ENGINE_RECORD_WRAP, 0u, 0u, 6u);
    s_step[1].constant = 6ULL;
    (void)key_schedule_record_layout(&s_request);
    TEST_ASSERT_EQUAL_UINT(6u, s_record.step_table[1].wrap_bits);
    TEST_ASSERT_EQUAL_UINT(1u, s_record.step_table[1].left_limbs);
}

void test_a_table_step_has_the_place_of_its_table_among_the_words(void)
{
    s_program.tables = 2u;
    s_program.table = s_table;
    s_program.table_values = s_table_values;
    s_program.table_word_count = 12ULL;
    step_set(1u, ENGINE_RECORD_TABLE, 0u, 1u, 8u);
    TEST_ASSERT_EQUAL_INT64(4, key_schedule_record_layout(&s_request));
    TEST_ASSERT_EQUAL_UINT(8u, s_record.step_table[1].table_offset);
    TEST_ASSERT_EQUAL_UINT(2u, s_record.step_table[1].index_bits);
    TEST_ASSERT_EQUAL_UINT64(12ULL, s_record.table_word_count);
    TEST_ASSERT_EQUAL_UINT_ARRAY(s_table_values, s_record.table_values, 12u);
}

void test_a_step_that_names_no_table_of_the_program_is_refused(void)
{
    step_set(1u, ENGINE_RECORD_TABLE, 0u, 0u, 8u);
    TEST_ASSERT_EQUAL_INT64(KEY_SCHEDULE_ERROR, key_schedule_record_layout(&s_request));
    error_is(ENGINE_ERROR_REQUEST, &s_step[1]);
}

void test_an_output_has_its_sign_and_follows_the_one_before_it(void)
{
    s_program.outputs = 2u;
    s_output[0] = 3u;
    s_output[1] = 1u;
    (void)key_schedule_record_layout(&s_request);
    s_output[1] = 0u;
    TEST_ASSERT_EQUAL_UINT(0u, s_record.step_table[3].out_offset);
    TEST_ASSERT_EQUAL_UINT(12u, s_record.step_table[3].out_bits);
    TEST_ASSERT_EQUAL_UINT(12u, s_record.step_table[1].out_offset);
    TEST_ASSERT_EQUAL_UINT(10u, s_record.step_table[1].out_bits);
    TEST_ASSERT_EQUAL_UINT(22u, s_record.out_bits);
    TEST_ASSERT_EQUAL_UINT(1u, s_record.out_limbs);
}

void test_a_register_file_past_its_limbs_is_refused_with_and_with_no_reuse(void)
{
    step_set(0u, ENGINE_RECORD_CONSTANT, 0u, 0u, 32u * ENGINE_RECORD_LIMBS_MAX);
    s_program.steps = 1u;
    s_output[0] = 0u;
    TEST_ASSERT_EQUAL_INT64((long)ENGINE_RECORD_LIMBS_MAX, key_schedule_record_layout(&s_request));
    key_schedule_record_release(&s_record);
    s_program.steps = 2u;
    TEST_ASSERT_EQUAL_INT64(KEY_SCHEDULE_ERROR, key_schedule_record_layout(&s_request));
    error_is(ENGINE_ERROR_REQUEST, &s_program);
    s_request.reuse = 1;
    TEST_ASSERT_EQUAL_INT64(KEY_SCHEDULE_ERROR, key_schedule_record_layout(&s_request));
}

void test_outputs_past_a_31_bit_count_are_refused(void)
{
    step_set(0u, ENGINE_RECORD_CONSTANT, 0u, 0u, 32u * ENGINE_RECORD_LIMBS_MAX);
    s_program.steps = 1u;
    s_output[0] = 0u;
    s_program.outputs = KEY_TEST_OUTPUTS;
    TEST_ASSERT_EQUAL_INT64(KEY_SCHEDULE_ERROR, key_schedule_record_layout(&s_request));
    error_is(ENGINE_ERROR_REQUEST, s_output);
}

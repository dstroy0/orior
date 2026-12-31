// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_tower_rotation.cu: a turn of two axes as three lifting steps. The tower of the host turns whole lines of pairs,
// and the record steps of key math turn one pair
#include "engine/analysis/tower/tower_rotation_wrap.cu"
#include "engine/analysis/keymath/keymath.h"
#include "unity.h"

#define ROTATION_TEST_PAIRS 64u
#define ROTATION_TEST_VALUES (2u * ROTATION_TEST_PAIRS)
#define ROTATION_TEST_STEPS 64u
#define ROTATION_TEST_TURNS 9u

static const unsigned long long LINE[4] = {1ULL, 1ULL, 1ULL, ROTATION_TEST_VALUES};

// the tangent of half the angle of each turn: small and large angles on both sides, and both quarter turns
static const int TURNS[ROTATION_TEST_TURNS][2] = {{1, 1}, {-1, 1},   {1, 2},     {-1, 3},       {2, 5},
                                                  {5, 7}, {-12, 13}, {1, 32768}, {32767, 32768}};

static TowerLiftingStep s_rules[TOWER_ROTATION_STEPS];
static int s_values[ROTATION_TEST_VALUES];
static int s_source[ROTATION_TEST_VALUES];
static int s_scratch[4u * ROTATION_TEST_VALUES * TOWER_HOST_BLOCK];
static EngineRecordStep s_steps[ROTATION_TEST_STEPS];
static long long s_register[ROTATION_TEST_STEPS];
static EngineError s_error;
static unsigned int s_seed;

void setUp(void)
{
    s_error = EngineError{};
    s_seed = 0x165667B1u;
}

void tearDown(void)
{
}

// a value of the seeded sequence, from -bound to bound
static int drawn(int bound)
{
    s_seed ^= s_seed << 13u;
    s_seed ^= s_seed >> 17u;
    s_seed ^= s_seed << 5u;
    // Explicit casts: the remainder is at most twice the bound, which an int holds here
    return (int)(s_seed % ((2u * (unsigned int)bound) + 1u)) - bound;
}

static long rules_of(int part, int whole, unsigned int shift)
{
    TowerRotationRequest request;
    request.part = part;
    request.whole = whole;
    request.shift = shift;
    request.rules = s_rules;
    request.error = &s_error;
    return tower_rotation(&request);
}

// the source drawn, with each pair of neighbors turned by the rules in s_rules, into s_values
static void line_turned(int bound)
{
    unsigned int floors = 0u;
    TEST_ASSERT_TRUE(tower_host_scratch_ints(LINE) <= (EMBED_SIZEOF(s_scratch) / EMBED_SIZEOF(s_scratch[0])));
    for (unsigned int at = 0u; at < ROTATION_TEST_VALUES; at += 1u)
    {
        s_source[at] = drawn(bound);
        s_values[at] = s_source[at];
    }
    TEST_ASSERT_EQUAL_INT(0, tower_host_lift_by(LINE, s_rules, TOWER_ROTATION_STEPS, 1u, s_values, s_scratch, &floors));
    TEST_ASSERT_EQUAL_UINT(1u, floors);
}

void test_a_quarter_turn_is_exact(void)
{
    TEST_ASSERT_EQUAL_INT(0, rules_of(7, 7, 12u));
    line_turned(1000000);
    for (unsigned int pair = 0u; pair < ROTATION_TEST_PAIRS; pair += 1u)
    {
        TEST_ASSERT_EQUAL_INT(-s_source[(2u * pair) + 1u], s_values[pair]);
        TEST_ASSERT_EQUAL_INT(s_source[2u * pair], s_values[ROTATION_TEST_PAIRS + pair]);
    }
    TEST_ASSERT_EQUAL_INT(0, rules_of(-1, 1, 30u));
    line_turned(1000000);
    for (unsigned int pair = 0u; pair < ROTATION_TEST_PAIRS; pair += 1u)
    {
        TEST_ASSERT_EQUAL_INT(s_source[(2u * pair) + 1u], s_values[pair]);
        TEST_ASSERT_EQUAL_INT(-s_source[2u * pair], s_values[ROTATION_TEST_PAIRS + pair]);
    }
}

// the rules run backwards give back each value, at coarse weights too
void test_each_turn_is_undone_exactly(void)
{
    unsigned int undone = 0u;
    for (unsigned int turn = 0u; turn < ROTATION_TEST_TURNS; turn += 1u)
    {
        for (unsigned int shift = 1u; shift <= TOWER_RULE_SHIFT_MAX; shift += 1u)
        {
            // a small turn has no weight at a small shift
            if (rules_of(TURNS[turn][0], TURNS[turn][1], shift) != 0)
            {
                continue;
            }
            line_turned(100000000);
            TEST_ASSERT_EQUAL_INT(0, tower_host_lower_by(LINE, s_rules, TOWER_ROTATION_STEPS, 1u, s_values, s_scratch));
            TEST_ASSERT_EQUAL_INT_ARRAY(s_source, s_values, ROTATION_TEST_VALUES);
            undone += 1u;
        }
    }
    // each turn has its weights at each shift, but the one of 1 / 32768, which has them from a shift of 14 on
    TEST_ASSERT_EQUAL_UINT((8u * 30u) + 17u, undone);
}

// For a tangent of p / q, both values of the exact turn have the whole p^2 + q^2 under them. The check compares
// integers over that whole, and no value here rounds
void test_each_turn_is_within_three_of_the_exact_turn(void)
{
    for (unsigned int turn = 0u; turn < ROTATION_TEST_TURNS; turn += 1u)
    {
        const long long part = TURNS[turn][0];
        const long long whole = TURNS[turn][1];
        const long long square = (part * part) + (whole * whole);
        const long long along = (whole * whole) - (part * part);
        const long long across = 2LL * part * whole;
        for (unsigned int shift = 15u; shift <= 28u; shift += 1u)
        {
            TEST_ASSERT_EQUAL_INT(0, rules_of(TURNS[turn][0], TURNS[turn][1], shift));
            line_turned(1 << (shift - 4u));
            for (unsigned int pair = 0u; pair < ROTATION_TEST_PAIRS; pair += 1u)
            {
                const long long x = s_source[2u * pair];
                const long long y = s_source[(2u * pair) + 1u];
                const long long off_x = (square * s_values[pair]) - ((along * x) - (across * y));
                const long long off_y = (square * s_values[ROTATION_TEST_PAIRS + pair]) - ((across * x) + (along * y));
                TEST_ASSERT_TRUE((off_x < (3LL * square)) && (off_x > (-3LL * square)));
                TEST_ASSERT_TRUE((off_y < (3LL * square)) && (off_y > (-3LL * square)));
            }
        }
    }
}

// the steps from `first` to `count` run in their order on the registers
static void steps_run(unsigned int first, unsigned int count)
{
    for (unsigned int at = first; at < count; at += 1u)
    {
        const EngineRecordStep *const step = &s_steps[at];
        if (step->operation == ENGINE_RECORD_CONSTANT)
        {
            // Explicit casts put the two words of the constant together
            s_register[at] = (long long)(((unsigned long long)step->right << 32u) | step->left);
            continue;
        }
        const long long left = s_register[step->left];
        const long long right = s_register[step->right];
        switch (step->operation)
        {
        case ENGINE_RECORD_PRODUCT:
            s_register[at] = left * right;
            break;
        case ENGINE_RECORD_SUM:
            s_register[at] = left + right;
            break;
        case ENGINE_RECORD_DIFFERENCE:
            s_register[at] = left - right;
            break;
        case ENGINE_RECORD_AND:
            s_register[at] = left & right;
            break;
        case ENGINE_RECORD_EXACT_QUOTIENT:
            TEST_ASSERT_EQUAL_INT64(0, left % right);
            s_register[at] = left / right;
            break;
        default:
            TEST_FAIL_MESSAGE("a step that no turn has");
            break;
        }
    }
}

// key math turns a pair as the tower of the host does, gives it back, and encodes the program
void test_key_math_turns_a_pair_and_gives_it_back(void)
{
    static const unsigned long long PAIR[4] = {1ULL, 1ULL, 1ULL, 2ULL};
    static const unsigned int FIELD_BITS[2] = {24u, 24u};
    for (unsigned int turn = 0u; turn < ROTATION_TEST_TURNS; turn += 1u)
    {
        TEST_ASSERT_EQUAL_INT(0, rules_of(TURNS[turn][0], TURNS[turn][1], 20u));
        unsigned int count = 2u;
        const unsigned int in[2] = {0u, 1u};
        unsigned int turned[2] = {0u, 0u};
        unsigned int back[2] = {0u, 0u};
        s_steps[0] = EngineRecordStep{ENGINE_RECORD_FIELD_SIGNED, 0u, 0u, 0u};
        s_steps[1] = EngineRecordStep{ENGINE_RECORD_FIELD_SIGNED, 1u, 0u, 0u};

        TowerRecordRequest request = {};
        for (unsigned int axis = 0u; axis < 4u; axis += 1u)
        {
            request.extent[axis] = PAIR[axis];
        }
        request.rules = s_rules;
        request.rule_count = TOWER_ROTATION_STEPS;
        request.in_registers = in;
        request.out_registers = turned;
        request.steps = s_steps;
        request.step_capacity = ROTATION_TEST_STEPS;
        request.count = &count;
        request.error = &s_error;
        TEST_ASSERT_EQUAL_INT(0, tower_record_lift(&request));
        request.in_registers = turned;
        request.out_registers = back;
        TEST_ASSERT_EQUAL_INT(0, tower_record_lower(&request));

        line_turned(8000000);
        for (unsigned int pair = 0u; pair < ROTATION_TEST_PAIRS; pair += 1u)
        {
            s_register[0] = s_source[2u * pair];
            s_register[1] = s_source[(2u * pair) + 1u];
            steps_run(2u, count);
            TEST_ASSERT_EQUAL_INT64(s_values[pair], s_register[turned[0]]);
            TEST_ASSERT_EQUAL_INT64(s_values[ROTATION_TEST_PAIRS + pair], s_register[turned[1]]);
            TEST_ASSERT_EQUAL_INT64(s_register[0], s_register[back[0]]);
            TEST_ASSERT_EQUAL_INT64(s_register[1], s_register[back[1]]);
        }

        EngineRecordKey key = {};
        KeymathRecordRequest encode = {};
        encode.steps = s_steps;
        encode.count = count;
        encode.field_bits = FIELD_BITS;
        encode.fields = 2u;
        encode.members = 1u;
        encode.outputs = turned;
        encode.output_count = 2u;
        encode.key = &key;
        encode.error = &s_error;
        // the call gives the count of the steps that it encodes
        TEST_ASSERT_EQUAL_INT((long)count, keymath_record_encode(&encode));
        keymath_record_release(&key);
    }
}

void test_a_turn_outside_the_bounds_is_refused(void)
{
    TEST_ASSERT_EQUAL_INT(TOWER_ERROR, rules_of(1, 0, 8u));
    TEST_ASSERT_EQUAL_INT(TOWER_ERROR, rules_of(1, -2, 8u));
    TEST_ASSERT_EQUAL_INT(TOWER_ERROR, rules_of(3, 2, 8u));
    TEST_ASSERT_EQUAL_INT(TOWER_ERROR, rules_of(-3, 2, 8u));
    TEST_ASSERT_EQUAL_INT(TOWER_ERROR, rules_of(1, 32769, 30u));
    TEST_ASSERT_EQUAL_INT(TOWER_ERROR, rules_of(1, 2, 0u));
    TEST_ASSERT_EQUAL_INT(TOWER_ERROR, rules_of(1, 2, TOWER_RULE_SHIFT_MAX + 1u));
    TEST_ASSERT_EQUAL_INT(TOWER_ERROR, tower_rotation(EMBED_NULL));
}

void test_a_turn_with_no_weight_at_its_shift_is_refused(void)
{
    TEST_ASSERT_EQUAL_INT(TOWER_ERROR, rules_of(0, 5, 20u));
    TEST_ASSERT_EQUAL_INT(TOWER_ERROR, rules_of(1, 1000, 8u));
    TEST_ASSERT_EQUAL_INT(0, rules_of(1, 1000, 9u));
}

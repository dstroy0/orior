// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// Proves exact_record, the exact integer's arithmetic as record programs. The test builds each program through the API.
// It runs each program on the device and on the host over random lanes. The two must agree word for word. They must
// also equal the values that the test works out in limbs:
// - base^e of a register base below 2^8 and e below 16, by square and multiply over e's bits;
// - 2^e and 3^e of a register e, by the nibble table, e below 2^8 and below 2^6, and 2^e by its bits, e below 2^8;
// - the outward pair of a quotient, l / r less and more 1, for signed l and r;
// - the two's complement wrap and narrow, and a bit of a signed value;
// - [v > w], [v == w], [v == v] and the larger of the two by select;
// - v 2^s for a signed v below 2^23 in size and s below 2^8, against orior_exact_from_i64 and orior_exact_shift_left;
// - on the host, the fold of known constants: the program knows a value only below 2^62 in size.
// The test is one job on the device's tessera daemon.
#include "../../../../../../includes/base/exact_types/integers/exact_integer.h"
#include "../../../../../../includes/base/exact_types/integers/exact_record/exact_record.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../src/cu/engine/analysis/cycle/cycle.h"
#include "../../../../../../src/cu/engine/analysis/key_schedule/key_schedule.h"
#include "../../../../../../src/cu/engine/analysis/keymath/keymath.h"
#include "memoria_operor/memoria_operor.h"
#include "sim.h"
#include "verba_scribo/verba_linea.h"

#include "../../../../../../includes/platform/platform_device.h"

#define RECORD_TEST_LINE 8192ULL

#define RECORD_TEST_LANES 4096u

// the widest register a case reads back, in limbs: the registers of 3^e by the nibble table and of 2^e below 2^256 are
// 408 and 272 bits wide
#define RECORD_TEST_VALUE_LIMBS 16u

#define RECORD_TEST_OUTPUTS 8u

typedef struct
{
    unsigned long long checks;
    unsigned long long failures;
    VerbaLinea line;
} RecordResults;

// a value read back or worked out: its magnitude's limbs and its sign
typedef struct
{
    unsigned int limb[RECORD_TEST_VALUE_LIMBS];
    int sign;
} RecordValue;

static unsigned long long s_record_state = 0x0E8AC7F00DD0C5EEULL;

// The count pass. While it is on, the loads and the runs on the device take no cell. They add what the device would
// take to the most bytes, and the device's route gives the records of the host
static int s_record_counting = 0;
static unsigned long long s_record_counted = 0ULL;

static void record_count(unsigned long long bytes)
{
    s_record_counted = (bytes > s_record_counted) ? bytes : s_record_counted;
}

static unsigned int record_random(void)
{
    s_record_state ^= s_record_state << 13u;
    s_record_state ^= s_record_state >> 7u;
    s_record_state ^= s_record_state << 17u;
    return (unsigned int)(s_record_state >> 16u);
}

static void record_check(RecordResults *results, int passed, const char *what)
{
    results->checks += 1ULL;
    if (passed == 0)
    {
        results->failures += 1ULL;
        mmgr_line_put(&results->line, "  FAILED: ");
    }
    else
    {
        mmgr_line_put(&results->line, "  ok     ");
    }
    mmgr_line_put(&results->line, what);
    mmgr_line_ch(&results->line, '\n');
}

static void record_small(RecordValue *value, long long small)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = value, .bytes = EMBED_SIZEOF(*value), .val = 0);
    const unsigned long long magnitude = (small < 0) ? (0ULL - (unsigned long long)small) : (unsigned long long)small;
    value->limb[0] = (unsigned int)magnitude;
    value->limb[1] = (unsigned int)(magnitude >> 32u);
    value->sign = (small > 0) - (small < 0);
}

// value *= factor, a single limb
static void record_times(RecordValue *value, unsigned int factor)
{
    unsigned long long carry = 0ULL;
    for (unsigned int at = 0u; at < RECORD_TEST_VALUE_LIMBS; at += 1u)
    {
        carry += (unsigned long long)value->limb[at] * factor;
        value->limb[at] = (unsigned int)carry;
        carry >>= 32u;
    }
    value->sign = (factor == 0u) ? 0 : value->sign;
}

static int record_same(const RecordValue *left, const RecordValue *right)
{
    return (left->sign == right->sign) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = left->limb, .other = right->limb,
                                                      .bytes = EMBED_SIZEOF(left->limb)) == 0);
}

// `bits` of two's complement at bit `offset` of `words`, as a magnitude and a sign. An output wider than the value
// represents reads as sign 2, which equals no worked-out value
static void record_at(const unsigned int *words, unsigned int offset, unsigned int bits, RecordValue *value)
{
    if (bits > 32u * RECORD_TEST_VALUE_LIMBS)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = value, .bytes = EMBED_SIZEOF(*value), .val = 0);
        value->sign = 2;
        return;
    }
    unsigned int raw[RECORD_TEST_VALUE_LIMBS + 1u];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = raw, .bytes = EMBED_SIZEOF(raw), .val = 0);
    for (unsigned int bit = 0u; bit < bits; bit += 1u)
    {
        const unsigned int from = offset + bit;
        raw[bit / 32u] |= ((words[from / 32u] >> (from % 32u)) & 1u) << (bit % 32u);
    }
    const unsigned int negative = (raw[(bits - 1u) / 32u] >> ((bits - 1u) % 32u)) & 1u;
    if (negative != 0u)
    {
        if ((bits % 32u) != 0u)
        {
            raw[(bits - 1u) / 32u] |= ~0u << (bits % 32u);
        }
        for (unsigned int at = (bits + 31u) / 32u; at <= RECORD_TEST_VALUE_LIMBS; at += 1u)
        {
            raw[at] = ~0u;
        }
        unsigned long long carry = 1ULL;
        for (unsigned int at = 0u; at <= RECORD_TEST_VALUE_LIMBS; at += 1u)
        {
            carry += (unsigned long long)(unsigned int)~raw[at];
            raw[at] = (unsigned int)carry;
            carry >>= 32u;
        }
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = value->limb, .src = raw, .bytes = EMBED_SIZEOF(value->limb));
    int any = 0;
    for (unsigned int at = 0u; at < RECORD_TEST_VALUE_LIMBS; at += 1u)
    {
        any = any || (value->limb[at] != 0u);
    }
    value->sign = (negative != 0u) ? -1 : (any ? 1 : 0);
}

typedef struct
{
    EngineRecordKey key;
    EngineRecordLayout layout;
    CycleRecord *record;
} RecordLoaded;

// positions the program out and loads it, its fields read from one-word atoms; 1 where it loaded
static int record_load(ExactRecordProgram *program, const unsigned int *outputs, unsigned int output_count,
                       RecordLoaded *loaded, EngineError *error)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = error, .bytes = EMBED_SIZEOF(*error), .val = 0);
    loaded->record = EMBED_NULL;
    const KeymathRecordRequest encode = {
        program->steps, program->count,  program->field_bits,  program->fields, 1u,   outputs,
        output_count,   program->tables, program->table_count, &loaded->key,    error};
    if ((program->failed != 0) || (keymath_record_encode(&encode) == KEYMATH_ERROR))
    {
        return 0;
    }
    const unsigned int in_limbs[ENGINE_RECORD_MEMBERS_MAX] = {1u, 0u, 0u};
    const KeyScheduleRecordRequest layout = {
        &loaded->key, program->field_offset, program->fields, in_limbs, 1, &loaded->layout, error};
    if (key_schedule_record_layout(&layout) == KEY_SCHEDULE_ERROR)
    {
        keymath_record_release(&loaded->key);
        return 0;
    }
    if (s_record_counting != 0)
    {
        record_count(cycle_record_load_bytes(&loaded->layout));
        return 1;
    }
    if (cycle_record_load(&loaded->layout, &loaded->record, error) == CYCLE_ERROR)
    {
        key_schedule_record_release(&loaded->layout);
        keymath_record_release(&loaded->key);
        return 0;
    }
    return 1;
}

static void record_unload(RecordLoaded *loaded)
{
    cycle_record_release(loaded->record);
    key_schedule_record_release(&loaded->layout);
    keymath_record_release(&loaded->key);
}

// runs the program over the atoms on the device and on the host. It reads each output of each lane from both. The
// call gives 1 where both ran and agree word for word
static int record_run(RecordResults *results, ExactRecordProgram *program, const unsigned int *outputs,
                      unsigned int output_count, const unsigned int *atoms, RecordValue *read, const char *name)
{
    RecordLoaded loaded;
    EngineError error;
    if (record_load(program, outputs, output_count, &loaded, &error) == 0)
    {
        mmgr_line_put(&results->line, "  the program did not load: module ");
        mmgr_line_decimal(&results->line, (unsigned long long)error.module, 1u);
        mmgr_line_put(&results->line, ", site ");
        mmgr_line_decimal(&results->line, (unsigned long long)error.site, 1u);
        mmgr_line_ch(&results->line, '\n');
        record_check(results, 0, name);
        return 0;
    }
    const unsigned int out_limbs = loaded.layout.out_limbs;
    const embed_word words = (embed_word)RECORD_TEST_LANES * out_limbs;
    unsigned int *const host = (unsigned int *)platform_cell_cleared(
        words, EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const device = (unsigned int *)platform_cell_cleared(
        words, EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *device_atoms = EMBED_NULL;
    unsigned int *device_out = EMBED_NULL;
    int ok = (host != EMBED_NULL) && (device != EMBED_NULL);
    if (ok != 0)
    {
        const CycleRecordHostRequest request = {&loaded.layout,
                                                {atoms, EMBED_NULL, EMBED_NULL},
                                                {RECORD_TEST_LANES, 0ULL, 0ULL},
                                                EMBED_NULL,
                                                RECORD_TEST_LANES,
                                                host,
                                                &error};
        ok = cycle_record_run_host(&request) != CYCLE_ERROR;
    }
    if ((ok != 0) && (s_record_counting != 0))
    {
        // the record, the atoms, the records and the cells of the run. The host's records stand in for the device's
        record_count(cycle_record_bytes(&loaded.layout) +
                     platform_cell_bytes(RECORD_TEST_LANES * EMBED_SIZEOF(unsigned int)) +
                     platform_cell_bytes(words * EMBED_SIZEOF(unsigned int)) +
                     cycle_record_run_bytes(out_limbs, RECORD_TEST_LANES));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = device, .src = host, .bytes = words * EMBED_SIZEOF(unsigned int));
    }
    ok = ok && ((s_record_counting != 0) ||
                ((platform_device_room_taken(RECORD_TEST_LANES * EMBED_SIZEOF(unsigned int),
                                             platform_place_g_program_owner, 1, (void **)&device_atoms)) &&
                 (platform_device_room_taken(words * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, 1,
                                             (void **)&device_out)) &&
                 (platform_device_crossed_into(device_atoms, atoms, RECORD_TEST_LANES * EMBED_SIZEOF(unsigned int)))));
    if ((ok != 0) && (s_record_counting == 0))
    {
        const CycleRecordRunRequest run = {loaded.record,
                                           {device_atoms, EMBED_NULL, EMBED_NULL},
                                           {RECORD_TEST_LANES, 0ULL, 0ULL},
                                           EMBED_NULL,
                                           RECORD_TEST_LANES,
                                           device_out,
                                           &error};
        ok = (cycle_record_run(&run) != CYCLE_ERROR) &&
             (platform_device_crossed_out(device, device_out, words * EMBED_SIZEOF(unsigned int)));
    }
    const int same = (ok != 0) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = host, .other = device,
                                              .bytes = words * EMBED_SIZEOF(unsigned int)) == 0);
    if (same == 0)
    {
        embed_word first = words;
        embed_word differ = 0u;
        for (embed_word at = 0u; (ok != 0) && (at < words); at += 1u)
        {
            differ += (host[at] != device[at]) ? 1u : 0u;
            first = ((first == words) && (host[at] != device[at])) ? at : first;
        }
        mmgr_line_put(&results->line, "  run ");
        mmgr_line_decimal(&results->line, (unsigned long long)ok, 1u);
        mmgr_line_put(&results->line, ", error module ");
        mmgr_line_decimal(&results->line, (unsigned long long)error.module, 1u);
        mmgr_line_put(&results->line, " site ");
        mmgr_line_decimal(&results->line, (unsigned long long)error.site, 1u);
        mmgr_line_put(&results->line, " status ");
        mmgr_line_decimal(&results->line, (unsigned long long)(long long)error.status, 1u);
        mmgr_line_put(&results->line, ", words differing ");
        mmgr_line_decimal(&results->line, (unsigned long long)differ, 1u);
        mmgr_line_put(&results->line, " of ");
        mmgr_line_decimal(&results->line, (unsigned long long)words, 1u);
        mmgr_line_put(&results->line, ", first at ");
        mmgr_line_decimal(&results->line, (unsigned long long)first, 1u);
        mmgr_line_ch(&results->line, '\n');
    }
    for (unsigned int lane = 0u; (same != 0) && (lane < RECORD_TEST_LANES); lane += 1u)
    {
        for (unsigned int out = 0u; out < output_count; out += 1u)
        {
            const DeviceRecordStep *const place = &loaded.layout.step_table[outputs[out]];
            record_at(&device[(embed_word)lane * out_limbs], place->out_offset, place->out_bits,
                      &read[((embed_word)lane * output_count) + out]);
        }
    }
    platform_device_given(device_atoms, platform_place_g_program_owner);
    platform_device_given(device_out, platform_place_g_program_owner);
    platform_cell_released(host, platform_place_g_program_owner);
    platform_cell_released(device, platform_place_g_program_owner);
    record_unload(&loaded);
    return same;
}

static RecordValue s_read[RECORD_TEST_LANES * RECORD_TEST_OUTPUTS];
static unsigned int s_atoms[RECORD_TEST_LANES];

// base^e, base and e registers: field 0 the base, 8 bits, field 1 e, 4 bits
static void record_power_case(RecordResults *results)
{
    ExactRecordProgram program;
    exact_record_open(&program);
    const unsigned int base_field = exact_record_field(&program, 8u);
    const unsigned int exponent_field = exact_record_field(&program, 4u);
    const unsigned int base = exact_record_read_unsigned(&program, base_field, 0u);
    const unsigned int exponent = exact_record_read_unsigned(&program, exponent_field, 0u);
    const unsigned int outputs[1] = {exact_record_power(&program, base, exponent, 4u)};
    for (unsigned int lane = 0u; lane < RECORD_TEST_LANES; lane += 1u)
    {
        s_atoms[lane] = record_random() & 0xFFFu;
    }
    const int same = record_run(results, &program, outputs, 1u, s_atoms, s_read, "base^e");
    unsigned int matched = 0u;
    for (unsigned int lane = 0u; (same != 0) && (lane < RECORD_TEST_LANES); lane += 1u)
    {
        RecordValue want;
        record_small(&want, 1);
        for (unsigned int times = 0u; times < (s_atoms[lane] >> 8u); times += 1u)
        {
            record_times(&want, s_atoms[lane] & 0xFFu);
        }
        matched += (unsigned int)record_same(&want, &s_read[lane]);
    }
    record_check(results, (same != 0) && (matched == RECORD_TEST_LANES),
                 "base^e by square and multiply, base below 2^8 and e below 16, device = host = the limbs' product");
    exact_record_close(&program);
}

// base^e for a constant base by the nibble table, e a register of `bits` bits, or 2^e by its bits where base is 0
static void record_power_of_case(RecordResults *results, unsigned int base, unsigned int bits, const char *what)
{
    ExactRecordProgram program;
    exact_record_open(&program);
    const unsigned int exponent_field = exact_record_field(&program, bits);
    const unsigned int exponent = exact_record_read_unsigned(&program, exponent_field, 0u);
    const unsigned int outputs[1] = {(base == 0u) ? exact_record_two_to(&program, exponent, bits)
                                                  : exact_record_power_of(&program, base, exponent, bits)};
    for (unsigned int lane = 0u; lane < RECORD_TEST_LANES; lane += 1u)
    {
        // every exponent in turn, then random ones
        s_atoms[lane] = (lane < (1u << bits)) ? lane : (record_random() & ((1u << bits) - 1u));
    }
    const int same = record_run(results, &program, outputs, 1u, s_atoms, s_read, what);
    unsigned int matched = 0u;
    for (unsigned int lane = 0u; (same != 0) && (lane < RECORD_TEST_LANES); lane += 1u)
    {
        RecordValue want;
        record_small(&want, 1);
        for (unsigned int times = 0u; times < s_atoms[lane]; times += 1u)
        {
            record_times(&want, (base == 0u) ? 2u : base);
        }
        matched += (unsigned int)record_same(&want, &s_read[lane]);
    }
    record_check(results, (same != 0) && (matched == RECORD_TEST_LANES), what);
    exact_record_close(&program);
}

// l / r less and more 1: field 0 l, signed 16 bits, field 1 r, signed 8 bits and never 0
static void record_bracket_case(RecordResults *results)
{
    ExactRecordProgram program;
    exact_record_open(&program);
    const unsigned int left_field = exact_record_field(&program, 16u);
    const unsigned int right_field = exact_record_field(&program, 8u);
    const unsigned int left = exact_record_read(&program, left_field, 0u);
    const unsigned int right = exact_record_read(&program, right_field, 0u);
    const unsigned int outputs[2] = {exact_record_down(&program, left, right), exact_record_up(&program, left, right)};
    for (unsigned int lane = 0u; lane < RECORD_TEST_LANES; lane += 1u)
    {
        unsigned int r = record_random() & 0xFFu;
        r = (r == 0u) ? 1u : r;
        s_atoms[lane] = (record_random() & 0xFFFFu) | (r << 16u);
    }
    const int same = record_run(results, &program, outputs, 2u, s_atoms, s_read, "the outward pair");
    unsigned int matched = 0u;
    for (unsigned int lane = 0u; (same != 0) && (lane < RECORD_TEST_LANES); lane += 1u)
    {
        const long long l = (long long)(short)(s_atoms[lane] & 0xFFFFu);
        const long long r = (long long)(signed char)((s_atoms[lane] >> 16u) & 0xFFu);
        RecordValue down;
        RecordValue up;
        record_small(&down, (l / r) - 1);
        record_small(&up, (l / r) + 1);
        matched +=
            (unsigned int)(record_same(&down, &s_read[2u * lane]) && record_same(&up, &s_read[(2u * lane) + 1u]));
    }
    record_check(results, (same != 0) && (matched == RECORD_TEST_LANES),
                 "down and up: l / r toward zero less and more 1, signed l and r, device = host = C's division");
    exact_record_close(&program);
}

// two's complement and comparison: field 0 v and field 1 w, signed 16 bits each
static void record_compare_case(RecordResults *results)
{
    ExactRecordProgram program;
    exact_record_open(&program);
    const unsigned int v_field = exact_record_field(&program, 16u);
    const unsigned int w_field = exact_record_field(&program, 16u);
    const unsigned int v = exact_record_read(&program, v_field, 0u);
    const unsigned int w = exact_record_read(&program, w_field, 0u);
    const unsigned int above = exact_record_above(&program, v, w);
    unsigned int outputs[7];
    outputs[0] =
        exact_record_wrap(&program, exact_record_product(&program, v, exact_record_constant(&program, 3ULL)), 19u);
    outputs[1] =
        exact_record_narrow(&program, exact_record_sum(&program, v, exact_record_constant(&program, 32768ULL)), 16u);
    outputs[2] = exact_record_bit(&program, v, 5u);
    outputs[3] = above;
    outputs[4] = exact_record_equal(&program, v, w);
    outputs[5] = exact_record_equal(&program, v, v);
    outputs[6] = exact_record_select(&program, above, v, w);
    for (unsigned int lane = 0u; lane < RECORD_TEST_LANES; lane += 1u)
    {
        const unsigned int v_bits = record_random() & 0xFFFFu;
        // w equal to v on one lane in eight
        const unsigned int w_bits = ((lane % 8u) == 0u) ? v_bits : (record_random() & 0xFFFFu);
        s_atoms[lane] = v_bits | (w_bits << 16u);
    }
    const int same = record_run(results, &program, outputs, 7u, s_atoms, s_read, "two's complement and comparison");
    unsigned int matched = 0u;
    for (unsigned int lane = 0u; (same != 0) && (lane < RECORD_TEST_LANES); lane += 1u)
    {
        const long long vv = (long long)(short)(s_atoms[lane] & 0xFFFFu);
        const long long ww = (long long)(short)(s_atoms[lane] >> 16u);
        const long long want[7] = {3LL * vv,
                                   vv + 32768LL,
                                   (long long)((((unsigned long long)vv) >> 5u) & 1ULL),
                                   (vv > ww) ? 1LL : 0LL,
                                   (vv == ww) ? 1LL : 0LL,
                                   1LL,
                                   (vv > ww) ? vv : ww};
        unsigned int all = 1u;
        for (unsigned int out = 0u; out < 7u; out += 1u)
        {
            RecordValue value;
            record_small(&value, want[out]);
            all &= (unsigned int)record_same(&value, &s_read[(7u * lane) + out]);
        }
        matched += all;
    }
    record_check(results, (same != 0) && (matched == RECORD_TEST_LANES),
                 "wrap, narrow, bit, above, equal and select, signed v and w, device = host = C's integers");
    exact_record_close(&program);
}

// The exact integer `exact` as a record value into `value`. The call gives 0 where a limb above the record value is
// not zero, and 1 where the record value holds all of it
static int record_from_exact(const OriorExactInteger *exact, RecordValue *value)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = value, .bytes = EMBED_SIZEOF(*value), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = value->limb, .src = exact->limb, .bytes = EMBED_SIZEOF(value->limb));
    value->sign = (int)exact->sign;
    int held = 1;
    for (unsigned int at = RECORD_TEST_VALUE_LIMBS; at < ORIOR_EXACT_LIMBS; at += 1u)
    {
        held = held && (exact->limb[at] == 0u);
    }
    return held;
}

// The value of v 2^s from orior_exact_from_i64 and orior_exact_shift_left into `value`. The call gives 1 where the
// shift gives ORIOR_EXACT_OK and the record value holds the result
static int record_exact_shifted(long long number, unsigned int bits, RecordValue *value)
{
    OriorExactInteger exact;
    orior_exact_from_i64(number, &exact);
    const int shifted = orior_exact_shift_left(&exact, bits) == ORIOR_EXACT_OK;
    return shifted && record_from_exact(&exact, value);
}

// v 2^s: field 0 v, signed 24 bits, and field 1 s, 8 bits. The device and the host compute the product of v and 2^s by
// the bits of s. The exact integer computes v 2^s by orior_exact_from_i64 and orior_exact_shift_left
static void record_shift_case(RecordResults *results)
{
    static const unsigned int edge_value[6] = {0u, 1u, 0xFFFFFFu, 0x800000u, 0x7FFFFFu, 0x000400u};
    static const unsigned int edge_bits[4] = {0u, 1u, 31u, 255u};
    ExactRecordProgram program;
    exact_record_open(&program);
    const unsigned int value_field = exact_record_field(&program, 24u);
    const unsigned int bits_field = exact_record_field(&program, 8u);
    const unsigned int value = exact_record_read(&program, value_field, 0u);
    const unsigned int bits = exact_record_read_unsigned(&program, bits_field, 0u);
    const unsigned int outputs[1] = {exact_record_product(&program, value, exact_record_two_to(&program, bits, 8u))};
    for (unsigned int lane = 0u; lane < RECORD_TEST_LANES; lane += 1u)
    {
        // each pair of an edge value and an edge shift first, then random pairs
        const int edge = lane < 24u;
        const unsigned int value_bits = edge ? edge_value[lane % 6u] : (record_random() & 0xFFFFFFu);
        const unsigned int shift_bits = edge ? edge_bits[lane / 6u] : (record_random() & 0xFFu);
        s_atoms[lane] = value_bits | (shift_bits << 24u);
    }
    const int same = record_run(results, &program, outputs, 1u, s_atoms, s_read, "v 2^s");
    unsigned int matched = 0u;
    for (unsigned int lane = 0u; (same != 0) && (lane < RECORD_TEST_LANES); lane += 1u)
    {
        // Explicit casts take the 24 bits of v as a signed value. The shift left takes out the high byte of the word.
        // Then the shift right of the signed word gives the sign back to the 24 bits
        const long long number = (long long)((int)(s_atoms[lane] << 8u) >> 8);
        RecordValue want;
        const int computed = record_exact_shifted(number, s_atoms[lane] >> 24u, &want);
        matched += (unsigned int)(computed && record_same(&want, &s_read[lane]));
    }
    record_check(results, (same != 0) && (matched == RECORD_TEST_LANES),
                 "v 2^s, signed v below 2^23 in size and s below 2^8, device = host = orior_exact_shift_left");
    exact_record_close(&program);
}

// orior_exact_from_i64 at the ends of a 64-bit integer, and orior_exact_shift_left at the end of the width, on the
// host. A shift past the width gives ORIOR_EXACT_WILL_NOT_FIT and does not change the value
static void record_exact_ends_case(RecordResults *results)
{
    static const long long ends[6] = {0LL,          1LL, -1LL, 9223372036854775807LL, -9223372036854775807LL - 1LL,
                                      -4294967296LL};
    int matched = 1;
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        OriorExactInteger exact;
        RecordValue want;
        RecordValue given;
        orior_exact_from_i64(ends[at], &exact);
        record_small(&want, ends[at]);
        matched = matched && record_from_exact(&exact, &given) && record_same(&want, &given);
    }
    record_check(results, matched, "orior_exact_from_i64 at 0, 1, -1, the most and the least of 64 bits = the limbs");
    OriorExactInteger one;
    OriorExactInteger top;
    orior_exact_from_i64(1LL, &one);
    orior_exact_from_i64(1LL, &top);
    const int fits = orior_exact_shift_left(&top, ORIOR_EXACT_BITS - 1u) == ORIOR_EXACT_OK;
    int only_top = (top.sign == 1) && (top.limb[ORIOR_EXACT_LIMBS - 1u] == 0x80000000u);
    for (unsigned int at = 0u; at + 1u < ORIOR_EXACT_LIMBS; at += 1u)
    {
        only_top = only_top && (top.limb[at] == 0u);
    }
    OriorExactInteger past = one;
    const int refused = orior_exact_shift_left(&past, ORIOR_EXACT_BITS) == ORIOR_EXACT_WILL_NOT_FIT;
    OriorExactInteger zero;
    orior_exact_zero(&zero);
    const int zero_stays = (orior_exact_shift_left(&zero, ORIOR_EXACT_BITS) == ORIOR_EXACT_OK) && (zero.sign == 0);
    record_check(results, fits && only_top && refused && orior_exact_equal(&past, &one) && zero_stays,
                 "orior_exact_shift_left: 1 by the width less 1 is the top bit, by the width a refusal, 0 stays 0");
}

// The fold of known constants, on the host. The xor of 5 and 3 is the known constant 6. The xor of -1 and 2^62 - 1 is
// -2^62, which is not below 2^62 in size. It is thus a step and not a known value. Its absolute value and the sum of
// that with itself are then steps too
static void record_fold_case(RecordResults *results)
{
    ExactRecordProgram program;
    exact_record_open(&program);
    const unsigned int small = exact_record_step(&program, ENGINE_RECORD_XOR, exact_record_constant(&program, 5ULL),
                                                 exact_record_constant(&program, 3ULL), 0u);
    const unsigned int edge = exact_record_step(&program, ENGINE_RECORD_XOR, exact_record_signed(&program, -1LL),
                                                exact_record_constant(&program, 0x3FFFFFFFFFFFFFFFULL), 0u);
    const unsigned int size = exact_record_absolute(&program, edge);
    const unsigned int twice = exact_record_sum(&program, size, size);
    long long value = 0LL;
    const int small_known = exact_record_known(&program, small, &value) && (value == 6LL);
    const int edge_known = exact_record_known(&program, edge, &value) || exact_record_known(&program, size, &value) ||
                           exact_record_known(&program, twice, &value);
    record_check(results, small_known && !edge_known && (program.failed == 0),
                 "the fold: 5 xor 3 is the known 6, and -1 xor (2^62 - 1), its absolute value and their sum are steps");
    exact_record_close(&program);
}

// the cases that run on the device
static void record_device_cases(RecordResults *results)
{
    record_power_case(results);
    record_power_of_case(results, 2u, 8u, "2^e by the nibble table, e below 2^8, device = host = the limbs' power");
    record_power_of_case(results, 3u, 6u, "3^e by the nibble table, e below 2^6, device = host = the limbs' power");
    record_power_of_case(results, 0u, 8u, "2^e by its bits, e below 2^8, device = host = the limbs' power");
    record_bracket_case(results);
    record_compare_case(results);
    record_shift_case(results);
}

int program_main(int count, char **arguments)
{
    RecordResults results;
    results.checks = 0ULL;
    results.failures = 0ULL;
    results.line.capacity = RECORD_TEST_LINE;
    results.line.out = (char *)platform_cell_taken((embed_word)RECORD_TEST_LINE, platform_place_g_program_owner,
                                                   PLATFORM_TIER_TEMPORARY);
    results.line.at = 0ULL;
    if (results.line.out == EMBED_NULL)
    {
        return 2;
    }
    char job_capacity[SIM_LINE_CAPACITY];
    SimResults job;
    sim_open(&job, job_capacity);
    // the count pass runs the cases on the host first, and the job declares the most that the device holds at once.
    // Its checks and its text go back with it, and the draws start again after it
    RecordResults counting = results;
    s_record_counting = 1;
    record_device_cases(&counting);
    s_record_counting = 0;
    s_record_state = 0x0E8AC7F00DD0C5EEULL;
    results.line.at = 0ULL;
    const int admitted = sim_job_submit(&job, "exact_record_test", count, arguments, s_record_counted);
    if (admitted != 0)
    {
        record_device_cases(&results);
    }
    record_exact_ends_case(&results);
    record_fold_case(&results);
    sim_job_release(&job);
    sim_flush(&job);
    record_check(&results, (admitted != 0) && (job.failures == 0ULL),
                 "tessera: the device's daemon admits the test's job and it releases");

    mmgr_line_put(&results.line, "  exact record test: ");
    mmgr_line_decimal(&results.line, results.checks, 1u);
    mmgr_line_put(&results.line, " checks, ");
    mmgr_line_decimal(&results.line, results.failures, 1u);
    mmgr_line_put(&results.line, " failed\n");
    (void)(mmgr_line_ok(&results.line) &&
           (platform_line_out_put(results.line.out, mmgr_line_finish(&results.line)) == results.line.at));
    platform_cell_released(results.line.out, platform_place_g_program_owner);
    return (results.failures == 0ULL) ? 0 : 1;
}

// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// record_divide_test_run.cu: steps, loading, running and narrow division
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../includes/platform/platform_device.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "record_divide_test_internal.h"

static unsigned long long s_divide_state = 0x5EED0F0D1D1DEULL;

// The count pass. While it is on, a load or a run on the device takes no cell. It adds what the device would take to
// the most bytes, and a run on the device gives the records of the host
static int s_divide_counting = 0;
static unsigned long long s_divide_counted = 0ULL;

void divide_counting_set(int counting)
{
    s_divide_counting = counting;
    s_divide_state = 0x5EED0F0D1D1DEULL;
}

unsigned long long divide_counted(void)
{
    return s_divide_counted;
}

static void divide_count(unsigned long long bytes)
{
    s_divide_counted = (bytes > s_divide_counted) ? bytes : s_divide_counted;
}

unsigned int divide_random(void)
{
    s_divide_state ^= s_divide_state << 13u;
    s_divide_state ^= s_divide_state >> 7u;
    s_divide_state ^= s_divide_state << 17u;
    return (unsigned int)(s_divide_state >> 16u);
}

void divide_check(DivideResults *results, int passed, const char *what)
{
    results->checks += 1ULL;
    if (passed == 0)
    {
        results->failures += 1ULL;
        mmgr_line_put(&results->line, "  FAILED: ");
        mmgr_line_put(&results->line, what);
        mmgr_line_ch(&results->line, '\n');
    }
}

void divide_step(DivideProgram *program, EngineRecordOperation operation, unsigned int left, unsigned int right)
{
    EngineRecordStep *const step = &program->steps[program->count];
    step->operation = operation;
    step->left = left;
    step->right = right;
    step->member = 0u;
    program->count += 1u;
}

int divide_load(DivideProgram *program, DivideLoaded *loaded)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = loaded, .bytes = EMBED_SIZEOF(*loaded), .val = 0);
    const KeymathRecordRequest encode_request = {program->steps,
                                                 program->count,
                                                 program->field_bits,
                                                 program->fields,
                                                 1u,
                                                 program->outputs,
                                                 program->output_count,
                                                 EMBED_NULL,
                                                 0u,
                                                 &loaded->key,
                                                 &loaded->error};
    if (keymath_record_encode(&encode_request) == KEYMATH_ERROR)
    {
        return 0;
    }
    const KeyScheduleRecordRequest layout_request = {
        &loaded->key, program->field_offset, program->fields, program->in_limbs, 0, &loaded->layout, &loaded->error};
    if (key_schedule_record_layout(&layout_request) == KEY_SCHEDULE_ERROR)
    {
        keymath_record_release(&loaded->key);
        return 0;
    }
    if (s_divide_counting != 0)
    {
        divide_count(cycle_record_load_bytes(&loaded->layout));
        loaded->record = EMBED_NULL;
        return 1;
    }
    if (cycle_record_load(&loaded->layout, &loaded->record, &loaded->error) == CYCLE_ERROR)
    {
        key_schedule_record_release(&loaded->layout);
        keymath_record_release(&loaded->key);
        return 0;
    }
    return 1;
}

void divide_free(DivideLoaded *loaded)
{
    cycle_record_release(loaded->record);
    key_schedule_record_release(&loaded->layout);
    keymath_record_release(&loaded->key);
}

// run a loaded program over `count` atoms on the host into host_out and on the device into device_out; each result
// is 1 run, 0 errored
void divide_run(DivideLoaded *loaded, const unsigned int *atoms, unsigned int count, unsigned int *host_out,
                unsigned int *device_out, int *host_ran, int *device_ran)
{
    const unsigned int in_limbs = loaded->layout.in_limbs[0];
    const unsigned int out_limbs = loaded->layout.out_limbs;
    const CycleRecordHostRequest host = {
        &loaded->layout, {atoms, EMBED_NULL, EMBED_NULL}, {count, 0ULL, 0ULL}, EMBED_NULL, count, host_out,
        &loaded->error};
    *host_ran = cycle_record_run_host(&host) != CYCLE_ERROR;
    if (s_divide_counting != 0)
    {
        // the record, the atoms and the records of the run, and the cells of the run
        divide_count(cycle_record_bytes(&loaded->layout) +
                     platform_cell_bytes((unsigned long long)count * in_limbs * EMBED_SIZEOF(unsigned int)) +
                     platform_cell_bytes((unsigned long long)count * out_limbs * EMBED_SIZEOF(unsigned int)) +
                     cycle_record_run_bytes(out_limbs, count));
        if (*host_ran != 0)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = device_out, .src = host_out,
                       .bytes = (embed_word)count * out_limbs * EMBED_SIZEOF(unsigned int));
        }
        *device_ran = *host_ran;
        return;
    }
    unsigned int *device_atoms = EMBED_NULL;
    unsigned int *device_record = EMBED_NULL;
    int ok =
        (platform_device_room_taken((embed_word)count * in_limbs * EMBED_SIZEOF(unsigned int),
                                    platform_place_g_program_owner, 1, (void **)&device_atoms)) &&
        (platform_device_room_taken((embed_word)count * out_limbs * EMBED_SIZEOF(unsigned int),
                                    platform_place_g_program_owner, 1, (void **)&device_record)) &&
        (platform_device_crossed_into(device_atoms, atoms, (embed_word)count * in_limbs * EMBED_SIZEOF(unsigned int)));
    if (ok != 0)
    {
        const CycleRecordRunRequest run = {loaded->record,
                                           {device_atoms, EMBED_NULL, EMBED_NULL},
                                           {count, 0ULL, 0ULL},
                                           EMBED_NULL,
                                           count,
                                           device_record,
                                           &loaded->error};
        ok = cycle_record_run(&run) != CYCLE_ERROR;
        ok = ok && (platform_device_crossed_out(device_out, device_record,
                                                (embed_word)count * out_limbs * EMBED_SIZEOF(unsigned int)));
    }
    platform_device_given(device_atoms, platform_place_g_program_owner);
    platform_device_given(device_record, platform_place_g_program_owner);
    *device_ran = ok;
}

// write value into `bits` of the atom at offset, two's complement when negative
void divide_put(unsigned int *atom, unsigned int offset, unsigned int bits, const OriorExactInteger *value)
{
    unsigned int carry = 1u;
    for (unsigned int bit = 0u; bit < bits; bit += 1u)
    {
        const unsigned int bit_value = (value->limb[bit / 32u] >> (bit % 32u)) & 1u;
        unsigned int written = bit_value;
        if (value->sign < 0)
        {
            const unsigned int flipped = (bit_value ^ 1u) + carry;
            written = flipped & 1u;
            carry = flipped >> 1u;
        }
        const unsigned int to = offset + bit;
        atom[to / 32u] |= written << (to % 32u);
    }
}

// read `bits` at offset as two's complement
void divide_take(const unsigned int *record, unsigned int offset, unsigned int bits, OriorExactInteger *value)
{
    orior_exact_zero(value);
    for (unsigned int bit = 0u; bit < bits; bit += 1u)
    {
        const unsigned int from = offset + bit;
        value->limb[bit / 32u] |= ((record[from / 32u] >> (from % 32u)) & 1u) << (bit % 32u);
    }
    const unsigned int top = bits - 1u;
    const int negative = ((value->limb[top / 32u] >> (top % 32u)) & 1u) != 0u;
    if (negative != 0)
    {
        unsigned long long carry = 1ULL;
        for (unsigned int bit = 0u; bit < bits; bit += 32u)
        {
            const unsigned long long total = (unsigned long long)(~value->limb[bit / 32u] & 0xFFFFFFFFu) + carry;
            value->limb[bit / 32u] = (embed_u32)(total & 0xFFFFFFFFULL);
            carry = total >> 32u;
        }
        const unsigned int left = bits % 32u;
        value->limb[(bits - 1u) / 32u] &= (left == 0u) ? 0xFFFFFFFFu : ((1u << left) - 1u);
    }
    int zero = 1;
    for (unsigned int limb = 0u; limb < ORIOR_EXACT_LIMBS; limb += 1u)
    {
        zero = zero && (value->limb[limb] == 0u);
    }
    value->sign = (zero != 0) ? 0 : ((negative != 0) ? -1 : 1);
}

void divide_settle(OriorExactInteger *value, int sign)
{
    int zero = 1;
    for (unsigned int limb = 0u; limb < ORIOR_EXACT_LIMBS; limb += 1u)
    {
        zero = zero && (value->limb[limb] == 0u);
    }
    value->sign = (zero != 0) ? 0 : sign;
}

// a magnitude below 2^bits, in an edge case picked by `pattern`: random words over a random length, all ones, a
// lone top bit, or a top limb of 0x80000000 over random words
void divide_magnitude(OriorExactInteger *value, unsigned int bits, unsigned int pattern)
{
    orior_exact_zero(value);
    const unsigned int limbs = (bits + 31u) / 32u;
    const unsigned int used = 1u + (divide_random() % limbs);
    for (unsigned int limb = 0u; limb < used; limb += 1u)
    {
        const unsigned int word = divide_random();
        value->limb[limb] = ((pattern % 4u) == 1u) ? 0xFFFFFFFFu : (((pattern % 4u) == 2u) ? 0u : word);
    }
    if ((pattern % 4u) == 2u)
    {
        value->limb[used - 1u] = 0x80000000u;
    }
    if ((pattern % 4u) == 3u)
    {
        value->limb[used - 1u] = 0x80000000u | (divide_random() & 0x7FFFFFFFu);
    }
    const unsigned int spare = (32u * limbs) - bits;
    value->limb[limbs - 1u] &= 0xFFFFFFFFu >> spare;
    divide_settle(value, 1);
}

// the registers of one lane meet the division's identities and agree with the library on the operands
int divide_valid(const OriorExactInteger *numerator, const OriorExactInteger *divisor,
                 const OriorExactInteger *quotient, const OriorExactInteger *remainder, const OriorExactInteger *common)
{
    OriorExactInteger product;
    OriorExactInteger rebuilt;
    int passed = (orior_exact_multiply(quotient, divisor, &product) == ORIOR_EXACT_OK) &&
                 (orior_exact_add(&product, remainder, &rebuilt) == ORIOR_EXACT_OK) &&
                 (orior_exact_equal(&rebuilt, numerator) != 0);
    OriorExactInteger remainder_size = *remainder;
    OriorExactInteger divisor_size = *divisor;
    remainder_size.sign = (remainder->sign != 0) ? 1 : 0;
    divisor_size.sign = 1;
    passed = passed && (orior_exact_compare(&remainder_size, &divisor_size) < 0) &&
             ((remainder->sign == 0) || (remainder->sign == numerator->sign));
    OriorExactInteger integer_part;
    OriorExactInteger rest;
    passed = passed && (common->sign >= 0) &&
             (orior_exact_divide(numerator, common, &integer_part, &rest) == ORIOR_EXACT_OK) && (rest.sign == 0) &&
             (orior_exact_divide(divisor, common, &integer_part, &rest) == ORIOR_EXACT_OK) && (rest.sign == 0);
    OriorExactInteger library;
    passed = passed && (orior_exact_gcd(numerator, divisor, &library) == ORIOR_EXACT_OK) &&
             (orior_exact_equal(&library, common) != 0);
    return passed;
}

// the 64-limb file: signed 160-bit numerators, 128-bit divisors, and 64-bit factors multiplied onto the divisor
// and divided back out exactly
void divide_narrow(DivideResults *results)
{
    DivideProgram program;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &program, .bytes = EMBED_SIZEOF(program), .val = 0);
    program.fields = 3u;
    program.field_bits[0] = 160u;
    program.field_bits[1] = 128u;
    program.field_bits[2] = 64u;
    program.field_offset[0] = 0u;
    program.field_offset[1] = 160u;
    program.field_offset[2] = 288u;
    program.in_limbs[0] = 11u;
    divide_step(&program, ENGINE_RECORD_FIELD_SIGNED, 0u, 0u);
    divide_step(&program, ENGINE_RECORD_FIELD_SIGNED, 1u, 0u);
    divide_step(&program, ENGINE_RECORD_FIELD_SIGNED, 2u, 0u);
    divide_step(&program, ENGINE_RECORD_QUOTIENT, 0u, 1u);
    divide_step(&program, ENGINE_RECORD_REMAINDER, 0u, 1u);
    divide_step(&program, ENGINE_RECORD_GCD, 0u, 1u);
    divide_step(&program, ENGINE_RECORD_PRODUCT, 1u, 2u);
    divide_step(&program, ENGINE_RECORD_EXACT_QUOTIENT, 6u, 1u);
    program.outputs[0] = 3u;
    program.outputs[1] = 4u;
    program.outputs[2] = 5u;
    program.outputs[3] = 7u;
    program.output_count = 4u;
    DivideLoaded loaded;
    if (divide_load(&program, &loaded) == 0)
    {
        divide_check(results, 0, "the narrow division program loads");
        return;
    }
    divide_check(results, loaded.layout.file_limbs <= 64u, "the narrow division program fits the 64-limb file");
    const unsigned int lanes = DIVIDE_TEST_NARROW_LANES;
    const unsigned int in_limbs = program.in_limbs[0];
    const unsigned int out_limbs = loaded.layout.out_limbs;
    unsigned int *const atoms =
        (unsigned int *)platform_cell_cleared((embed_word)lanes * in_limbs, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    OriorExactInteger *const operand =
        (OriorExactInteger *)platform_cell_taken((embed_word)lanes * 3u * EMBED_SIZEOF(OriorExactInteger),
                                                 platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const host_out =
        (unsigned int *)platform_cell_cleared((embed_word)lanes * out_limbs, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const device_out =
        (unsigned int *)platform_cell_cleared((embed_word)lanes * out_limbs, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((atoms == EMBED_NULL) || (operand == EMBED_NULL) || (host_out == EMBED_NULL) || (device_out == EMBED_NULL))
    {
        divide_check(results, 0, "the narrow lanes are allocated");
        platform_cell_released(atoms, platform_place_g_program_owner);
        platform_cell_released(operand, platform_place_g_program_owner);
        platform_cell_released(host_out, platform_place_g_program_owner);
        platform_cell_released(device_out, platform_place_g_program_owner);
        divide_free(&loaded);
        return;
    }
    for (unsigned int lane = 0u; lane < lanes; lane += 1u)
    {
        OriorExactInteger *const numerator = &operand[(3u * lane) + 0u];
        OriorExactInteger *const divisor = &operand[(3u * lane) + 1u];
        OriorExactInteger *const factor = &operand[(3u * lane) + 2u];
        const unsigned int pattern = divide_random();
        divide_magnitude(numerator, 159u, pattern);
        divide_magnitude(divisor, 127u, pattern >> 2u);
        divide_magnitude(factor, 63u, pattern >> 4u);
        const unsigned int form = lane % 8u;
        if (form == 1u)
        {
            // a numerator one small step off a multiple. The guessed quotient digits run near their bounds
            OriorExactInteger small;
            OriorExactInteger product;
            divide_magnitude(&small, 31u, pattern >> 6u);
            orior_exact_zero(factor);
            factor->limb[0] = divide_random() | 1u;
            divide_settle(factor, 1);
            orior_exact_multiply(divisor, &small, &product);
            orior_exact_add(&product, factor, numerator);
            divide_magnitude(factor, 63u, pattern >> 4u);
        }
        else if (form == 2u)
        {
            orior_exact_zero(divisor);
            divisor->limb[0] = 1u;
            divide_settle(divisor, 1);
        }
        else if (form == 3u)
        {
            orior_exact_zero(numerator);
        }
        else if (form == 4u)
        {
            *numerator = *divisor;
        }
        else if (form == 5u)
        {
            divide_magnitude(numerator, 64u, pattern >> 6u);
        }
        else if ((form == 6u) && (lane == 6u))
        {
            // Knuth's add-back step: the guessed digit is one too many
            orior_exact_zero(numerator);
            numerator->limb[2] = 0x80000000u;
            numerator->limb[3] = 0x7FFFFFFFu;
            divide_settle(numerator, 1);
            orior_exact_zero(divisor);
            divisor->limb[0] = 1u;
            divisor->limb[2] = 0x80000000u;
            divide_settle(divisor, 1);
        }
        if (divisor->sign == 0)
        {
            divisor->limb[0] = 1u;
            divide_settle(divisor, 1);
        }
        numerator->sign = ((divide_random() & 1u) != 0u) ? -numerator->sign : numerator->sign;
        divisor->sign = ((divide_random() & 1u) != 0u) ? -divisor->sign : divisor->sign;
        factor->sign = ((divide_random() & 1u) != 0u) ? -factor->sign : factor->sign;
        unsigned int *const atom = &atoms[lane * in_limbs];
        divide_put(atom, 0u, 160u, numerator);
        divide_put(atom, 160u, 128u, divisor);
        divide_put(atom, 288u, 64u, factor);
    }
    int host_ran = 0;
    int device_ran = 0;
    divide_run(&loaded, atoms, lanes, host_out, device_out, &host_ran, &device_ran);
    divide_check(results, (host_ran != 0) && (device_ran != 0), "the narrow program runs on the host and the device");
    divide_check(results,
                 EMBED_CALL(memor.cmp, MemoriaCfg, .src = host_out, .other = device_out,
                            .bytes = (embed_word)lanes * out_limbs * EMBED_SIZEOF(unsigned int)) == 0,
                 "the narrow device records equal the host's word for word");
    int identities = (host_ran != 0);
    int factors = (host_ran != 0);
    const DeviceRecordStep *const table = loaded.layout.step_table;
    for (unsigned int lane = 0u; (identities != 0) && (lane < lanes); lane += 1u)
    {
        const unsigned int *const record = &host_out[lane * out_limbs];
        OriorExactInteger quotient;
        OriorExactInteger remainder;
        OriorExactInteger common;
        OriorExactInteger exact;
        divide_take(record, table[3].out_offset, table[3].out_bits, &quotient);
        divide_take(record, table[4].out_offset, table[4].out_bits, &remainder);
        divide_take(record, table[5].out_offset, table[5].out_bits, &common);
        divide_take(record, table[7].out_offset, table[7].out_bits, &exact);
        identities = divide_valid(&operand[3u * lane], &operand[(3u * lane) + 1u], &quotient, &remainder, &common);
        factors = factors && (orior_exact_equal(&exact, &operand[(3u * lane) + 2u]) != 0);
    }
    divide_check(results, identities,
                 "narrow: numerator = quotient . divisor + remainder, the remainder below the divisor with the "
                 "numerator's sign, and the gcd divides both and equals the library's");
    divide_check(results, factors, "narrow: the exact quotient of divisor . factor by the divisor is the factor");

    // a zero divisor and an inexact division error on both sides
    OriorExactInteger zero;
    orior_exact_zero(&zero);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = atoms, .bytes = (embed_word)in_limbs * EMBED_SIZEOF(unsigned int),
               .val = 0);
    divide_put(atoms, 0u, 160u, &operand[0]);
    divide_put(atoms, 160u, 128u, &zero);
    divide_run(&loaded, atoms, 1u, host_out, device_out, &host_ran, &device_ran);
    divide_check(results, (host_ran == 0) && (device_ran == 0), "a zero divisor errors on the lane, host and device");
    divide_free(&loaded);

    DivideProgram inexact;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &inexact, .bytes = EMBED_SIZEOF(inexact), .val = 0);
    inexact.fields = 2u;
    inexact.field_bits[0] = 64u;
    inexact.field_bits[1] = 64u;
    inexact.field_offset[1] = 64u;
    inexact.in_limbs[0] = 4u;
    divide_step(&inexact, ENGINE_RECORD_FIELD, 0u, 0u);
    divide_step(&inexact, ENGINE_RECORD_FIELD, 1u, 0u);
    divide_step(&inexact, ENGINE_RECORD_EXACT_QUOTIENT, 0u, 1u);
    inexact.outputs[0] = 2u;
    inexact.output_count = 1u;
    if (divide_load(&inexact, &loaded) == 0)
    {
        divide_check(results, 0, "the inexact program loads");
    }
    else
    {
        // 3^40 + 1 over 3^20, then 3^40 over 3^20 = 3^20; and 40 over 24, whose low zeros pass but whose odd parts
        // (5 over 3) do not
        const unsigned int cases[3][4] = {{0x291FE822u, 0xA8B8B452u, 0xCFD41B91u, 0u},
                                          {0x291FE821u, 0xA8B8B452u, 0xCFD41B91u, 0u},
                                          {40u, 0u, 24u, 0u}};
        int error = 1;
        int fits = 1;
        for (unsigned int at = 0u; at < 3u; at += 1u)
        {
            divide_run(&loaded, cases[at], 1u, host_out, device_out, &host_ran, &device_ran);
            if (at == 1u)
            {
                fits = (host_ran != 0) && (device_ran != 0) && (host_out[0] == 0xCFD41B91u) &&
                       (device_out[0] == 0xCFD41B91u) && (host_out[1] == 0u) && (device_out[1] == 0u);
            }
            else
            {
                error = error && (host_ran == 0) && (device_ran == 0);
            }
        }
        divide_check(results, error, "an inexact division errors on the lane, host and device");
        divide_check(results, fits, "3^40 divides exactly by 3^20 to 3^20, host and device");
        divide_free(&loaded);
    }

    DivideProgram forward;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &forward, .bytes = EMBED_SIZEOF(forward), .val = 0);
    forward.fields = 1u;
    forward.field_bits[0] = 32u;
    forward.in_limbs[0] = 1u;
    divide_step(&forward, ENGINE_RECORD_FIELD, 0u, 0u);
    divide_step(&forward, ENGINE_RECORD_QUOTIENT, 0u, 2u);
    divide_step(&forward, ENGINE_RECORD_FIELD, 0u, 0u);
    forward.outputs[0] = 1u;
    forward.output_count = 1u;
    divide_check(results, divide_load(&forward, &loaded) == 0, "a quotient reading a later step errors at encode");
    platform_cell_released(atoms, platform_place_g_program_owner);
    platform_cell_released(operand, platform_place_g_program_owner);
    platform_cell_released(host_out, platform_place_g_program_owner);
    platform_cell_released(device_out, platform_place_g_program_owner);
}

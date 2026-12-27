// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// record_divide_test_main.cu: wide division, constants and main
#include "../../../../../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"
#include "record_divide_test_internal.h"

// the 256-limb file: 2048-bit numerators over 1024-bit divisors, and a 1024-bit factor multiplied on and divided
// back out
static void divide_wide(DivideResults *results)
{
    DivideProgram program;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &program, .bytes = EMBED_SIZEOF(program), .val = 0);
    program.fields = 2u;
    program.field_bits[0] = 2048u;
    program.field_bits[1] = 1024u;
    program.field_offset[1] = 2048u;
    program.in_limbs[0] = 96u;
    divide_step(&program, ENGINE_RECORD_FIELD, 0u, 0u);
    divide_step(&program, ENGINE_RECORD_FIELD, 1u, 0u);
    divide_step(&program, ENGINE_RECORD_QUOTIENT, 0u, 1u);
    divide_step(&program, ENGINE_RECORD_REMAINDER, 0u, 1u);
    divide_step(&program, ENGINE_RECORD_GCD, 0u, 1u);
    program.outputs[0] = 2u;
    program.outputs[1] = 3u;
    program.outputs[2] = 4u;
    program.output_count = 3u;

    DivideProgram exact;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &exact, .bytes = EMBED_SIZEOF(exact), .val = 0);
    exact.fields = 2u;
    exact.field_bits[0] = 1024u;
    exact.field_bits[1] = 1024u;
    exact.field_offset[1] = 1024u;
    exact.in_limbs[0] = 64u;
    divide_step(&exact, ENGINE_RECORD_FIELD, 0u, 0u);
    divide_step(&exact, ENGINE_RECORD_FIELD, 1u, 0u);
    divide_step(&exact, ENGINE_RECORD_PRODUCT, 0u, 1u);
    divide_step(&exact, ENGINE_RECORD_EXACT_QUOTIENT, 2u, 1u);
    exact.outputs[0] = 3u;
    exact.output_count = 1u;

    const unsigned int lanes = DIVIDE_TEST_WIDE_LANES;
    unsigned int *const atoms = (unsigned int *)platform_cell_cleared(
        (embed_word)lanes * 96u, EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    OriorExactInteger *const operand =
        (OriorExactInteger *)platform_cell_taken((embed_word)lanes * 2u * EMBED_SIZEOF(OriorExactInteger),
                                                 platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const host_out = (unsigned int *)platform_cell_cleared(
        (embed_word)lanes * 256u, EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const device_out = (unsigned int *)platform_cell_cleared(
        (embed_word)lanes * 256u, EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    DivideLoaded loaded;
    if ((atoms == EMBED_NULL) || (operand == EMBED_NULL) || (host_out == EMBED_NULL) || (device_out == EMBED_NULL) ||
        (divide_load(&program, &loaded) == 0))
    {
        divide_check(results, 0, "the wide division program loads");
        platform_cell_released(atoms, platform_place_g_program_owner);
        platform_cell_released(operand, platform_place_g_program_owner);
        platform_cell_released(host_out, platform_place_g_program_owner);
        platform_cell_released(device_out, platform_place_g_program_owner);
        return;
    }
    divide_check(results, loaded.layout.file_limbs > 64u, "the wide division program takes the 256-limb file");
    for (unsigned int lane = 0u; lane < lanes; lane += 1u)
    {
        OriorExactInteger *const numerator = &operand[2u * lane];
        OriorExactInteger *const divisor = &operand[(2u * lane) + 1u];
        const unsigned int pattern = divide_random();
        divide_magnitude(numerator, 2048u, pattern);
        divide_magnitude(divisor, 1024u, pattern >> 2u);
        if ((lane % 4u) == 1u)
        {
            // a shared factor. The gcd runs past one step
            OriorExactInteger shared;
            OriorExactInteger product;
            divide_magnitude(&shared, 512u, pattern >> 4u);
            divide_magnitude(divisor, 512u, pattern >> 6u);
            orior_exact_multiply(divisor, &shared, &product);
            *divisor = product;
            divide_magnitude(&product, 1024u, pattern >> 8u);
            orior_exact_multiply(&product, &shared, numerator);
        }
        if (divisor->sign == 0)
        {
            divisor->limb[0] = 1u;
            divide_settle(divisor, 1);
        }
        divide_put(&atoms[lane * 96u], 0u, 2048u, numerator);
        divide_put(&atoms[lane * 96u], 2048u, 1024u, divisor);
    }
    int host_ran = 0;
    int device_ran = 0;
    divide_run(&loaded, atoms, lanes, host_out, device_out, &host_ran, &device_ran);
    const unsigned int out_limbs = loaded.layout.out_limbs;
    divide_check(results, (host_ran != 0) && (device_ran != 0), "the wide program runs on the host and the device");
    divide_check(results,
                 EMBED_CALL(memor.cmp, MemoriaCfg, .src = host_out, .other = device_out,
                            .bytes = (embed_word)lanes * out_limbs * EMBED_SIZEOF(unsigned int)) == 0,
                 "the wide device records equal the host's word for word");
    int identities = (host_ran != 0);
    const DeviceRecordStep *const table = loaded.layout.step_table;
    for (unsigned int lane = 0u; (identities != 0) && (lane < lanes); lane += 1u)
    {
        const unsigned int *const record = &host_out[lane * out_limbs];
        OriorExactInteger quotient;
        OriorExactInteger remainder;
        OriorExactInteger common;
        divide_take(record, table[2].out_offset, table[2].out_bits, &quotient);
        divide_take(record, table[3].out_offset, table[3].out_bits, &remainder);
        divide_take(record, table[4].out_offset, table[4].out_bits, &common);
        identities = divide_valid(&operand[2u * lane], &operand[(2u * lane) + 1u], &quotient, &remainder, &common);
    }
    divide_check(results, identities, "wide: the division identities and the gcd are satisfied on every lane");
    divide_free(&loaded);

    if (divide_load(&exact, &loaded) == 0)
    {
        divide_check(results, 0, "the wide exact program loads");
    }
    else
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = atoms, .bytes = (embed_word)lanes * 96u * EMBED_SIZEOF(unsigned int),
                   .val = 0);
        for (unsigned int lane = 0u; lane < lanes; lane += 1u)
        {
            const unsigned int pattern = divide_random();
            divide_magnitude(&operand[2u * lane], 1024u, pattern);
            divide_magnitude(&operand[(2u * lane) + 1u], 1024u, pattern >> 2u);
            if (operand[(2u * lane) + 1u].sign == 0)
            {
                operand[(2u * lane) + 1u].limb[0] = 1u;
                divide_settle(&operand[(2u * lane) + 1u], 1);
            }
            divide_put(&atoms[lane * 64u], 0u, 1024u, &operand[2u * lane]);
            divide_put(&atoms[lane * 64u], 1024u, 1024u, &operand[(2u * lane) + 1u]);
        }
        divide_run(&loaded, atoms, lanes, host_out, device_out, &host_ran, &device_ran);
        const unsigned int exact_limbs = loaded.layout.out_limbs;
        divide_check(results,
                     (host_ran != 0) && (device_ran != 0) &&
                         (EMBED_CALL(memor.cmp, MemoriaCfg, .src = host_out, .other = device_out,
                                     .bytes = (embed_word)lanes * exact_limbs * EMBED_SIZEOF(unsigned int)) == 0),
                     "the wide exact quotient runs and the device equals the host");
        int factors = (host_ran != 0);
        for (unsigned int lane = 0u; (factors != 0) && (lane < lanes); lane += 1u)
        {
            OriorExactInteger back;
            divide_take(&host_out[lane * exact_limbs], loaded.layout.step_table[3].out_offset,
                        loaded.layout.step_table[3].out_bits, &back);
            factors = orior_exact_equal(&back, &operand[2u * lane]) != 0;
        }
        divide_check(results, factors, "wide: the exact quotient of factor . divisor by the divisor is the factor");
        divide_free(&loaded);
    }
    platform_cell_released(atoms, platform_place_g_program_owner);
    platform_cell_released(operand, platform_place_g_program_owner);
    platform_cell_released(host_out, platform_place_g_program_owner);
    platform_cell_released(device_out, platform_place_g_program_owner);
}

// a constant divisor narrows its quotient by floor(log2 c) bits. Signed 40-bit factors multiplied by 3, 12 and
// 2^32 + 7 divide back exactly; the last is a 3-limb numerator whose 41-bit quotient takes 2 limbs. The device's
// exact quotient must work at the numerator's width and retain only the register's. A signed 64-bit value over
// 2^32 + 7 is a 32-bit quotient in one limb, against the library's.
static void divide_constant(DivideResults *results)
{
    DivideProgram program;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &program, .bytes = EMBED_SIZEOF(program), .val = 0);
    program.fields = 2u;
    program.field_bits[0] = 40u;
    program.field_bits[1] = 64u;
    program.field_offset[1] = 64u;
    program.in_limbs[0] = 4u;
    divide_step(&program, ENGINE_RECORD_FIELD_SIGNED, 0u, 0u);
    divide_step(&program, ENGINE_RECORD_FIELD_SIGNED, 1u, 0u);
    divide_step(&program, ENGINE_RECORD_CONSTANT, 3u, 0u);
    divide_step(&program, ENGINE_RECORD_CONSTANT, 12u, 0u);
    divide_step(&program, ENGINE_RECORD_CONSTANT, 7u, 1u);
    divide_step(&program, ENGINE_RECORD_PRODUCT, 0u, 2u);
    divide_step(&program, ENGINE_RECORD_EXACT_QUOTIENT, 5u, 2u);
    divide_step(&program, ENGINE_RECORD_PRODUCT, 0u, 3u);
    divide_step(&program, ENGINE_RECORD_EXACT_QUOTIENT, 7u, 3u);
    divide_step(&program, ENGINE_RECORD_PRODUCT, 0u, 4u);
    divide_step(&program, ENGINE_RECORD_EXACT_QUOTIENT, 9u, 4u);
    divide_step(&program, ENGINE_RECORD_QUOTIENT, 1u, 4u);
    program.outputs[0] = 6u;
    program.outputs[1] = 8u;
    program.outputs[2] = 10u;
    program.outputs[3] = 11u;
    program.output_count = 4u;
    DivideLoaded loaded;
    if (divide_load(&program, &loaded) == 0)
    {
        divide_check(results, 0, "the constant division program loads");
        return;
    }
    // 40 + 2 bits over 3 (2 bits) retains 41; 40 + 4 over 12 (4 bits) retains 41; 40 + 33 over 2^32 + 7 retains 41 in 2
    // limbs from 73 in 3; 64 over 2^32 + 7 retains 32
    const EngineRecordTerm *const term = loaded.key.term;
    divide_check(results,
                 (term[6].bits == 41u) && (term[8].bits == 41u) && (term[10].bits == 41u) && (term[9].bits == 73u) &&
                     (term[11].bits == 32u),
                 "a constant divisor narrows the quotient by floor(log2 c) bits");
    const unsigned int lanes = DIVIDE_TEST_NARROW_LANES;
    const unsigned int in_limbs = program.in_limbs[0];
    const unsigned int out_limbs = loaded.layout.out_limbs;
    unsigned int *const atoms =
        (unsigned int *)platform_cell_cleared((embed_word)lanes * in_limbs, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    OriorExactInteger *const operand =
        (OriorExactInteger *)platform_cell_taken((embed_word)lanes * 2u * EMBED_SIZEOF(OriorExactInteger),
                                                 platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const host_out =
        (unsigned int *)platform_cell_cleared((embed_word)lanes * out_limbs, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const device_out =
        (unsigned int *)platform_cell_cleared((embed_word)lanes * out_limbs, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((atoms == EMBED_NULL) || (operand == EMBED_NULL) || (host_out == EMBED_NULL) || (device_out == EMBED_NULL))
    {
        divide_check(results, 0, "the constant lanes are allocated");
        platform_cell_released(atoms, platform_place_g_program_owner);
        platform_cell_released(operand, platform_place_g_program_owner);
        platform_cell_released(host_out, platform_place_g_program_owner);
        platform_cell_released(device_out, platform_place_g_program_owner);
        divide_free(&loaded);
        return;
    }
    for (unsigned int lane = 0u; lane < lanes; lane += 1u)
    {
        OriorExactInteger *const factor = &operand[2u * lane];
        OriorExactInteger *const value = &operand[(2u * lane) + 1u];
        const unsigned int pattern = divide_random();
        divide_magnitude(factor, 39u, pattern);
        divide_magnitude(value, 63u, pattern >> 2u);
        factor->sign = ((divide_random() & 1u) != 0u) ? -factor->sign : factor->sign;
        value->sign = ((divide_random() & 1u) != 0u) ? -value->sign : value->sign;
        divide_put(&atoms[lane * in_limbs], 0u, 40u, factor);
        divide_put(&atoms[lane * in_limbs], 64u, 64u, value);
    }
    int host_ran = 0;
    int device_ran = 0;
    divide_run(&loaded, atoms, lanes, host_out, device_out, &host_ran, &device_ran);
    divide_check(results,
                 (host_ran != 0) && (device_ran != 0) &&
                     (EMBED_CALL(memor.cmp, MemoriaCfg, .src = host_out, .other = device_out,
                                 .bytes = (embed_word)lanes * out_limbs * EMBED_SIZEOF(unsigned int)) == 0),
                 "the constant program runs and the device equals the host word for word");
    OriorExactInteger wide;
    orior_exact_zero(&wide);
    wide.limb[0] = 7u;
    wide.limb[1] = 1u;
    wide.sign = 1;
    int factors = (host_ran != 0);
    int quotients = (host_ran != 0);
    const DeviceRecordStep *const table = loaded.layout.step_table;
    for (unsigned int lane = 0u; (host_ran != 0) && (lane < lanes); lane += 1u)
    {
        const unsigned int *const record = &device_out[lane * out_limbs];
        for (unsigned int output = 0u; output < 3u; output += 1u)
        {
            OriorExactInteger back;
            const unsigned int step = program.outputs[output];
            divide_take(record, table[step].out_offset, table[step].out_bits, &back);
            factors = factors && (orior_exact_equal(&back, &operand[2u * lane]) != 0);
        }
        OriorExactInteger quotient;
        OriorExactInteger library;
        OriorExactInteger rest;
        divide_take(record, table[11].out_offset, table[11].out_bits, &quotient);
        quotients = quotients &&
                    (orior_exact_divide(&operand[(2u * lane) + 1u], &wide, &library, &rest) == ORIOR_EXACT_OK) &&
                    (orior_exact_equal(&quotient, &library) != 0);
    }
    divide_check(results, factors, "factor . c divides back exactly by 3, 12 and 2^32 + 7, the last narrowed a limb");
    divide_check(results, quotients, "a 64-bit value over 2^32 + 7 is the library's quotient in 32 bits");
    platform_cell_released(atoms, platform_place_g_program_owner);
    platform_cell_released(operand, platform_place_g_program_owner);
    platform_cell_released(host_out, platform_place_g_program_owner);
    platform_cell_released(device_out, platform_place_g_program_owner);
    divide_free(&loaded);
}

static void divide_cases(DivideResults *results)
{
    divide_narrow(results);
    divide_wide(results);
    divide_constant(results);
}

int program_main(int count, char **arguments)
{
    DivideResults results;
    results.checks = 0ULL;
    results.failures = 0ULL;
    results.line.capacity = DIVIDE_TEST_LINE;
    results.line.out = (char *)platform_cell_taken((embed_word)DIVIDE_TEST_LINE, platform_place_g_program_owner,
                                                   PLATFORM_TIER_TEMPORARY);
    results.line.at = 0ULL;
    if (results.line.out == EMBED_NULL)
    {
        return 2;
    }
    // the count pass runs the cases on the host first, and the job declares the most that the device holds at once.
    // Its checks and its text go back with it
    DivideResults counting = results;
    divide_counting_set(1);
    divide_cases(&counting);
    divide_counting_set(0);
    char job_capacity[SIM_LINE_CAPACITY];
    SimResults job;
    sim_open(&job, job_capacity);
    const int admitted = sim_job_submit(&job, "record_divide_test", count, arguments, divide_counted());
    if (admitted != 0)
    {
        divide_cases(&results);
    }
    sim_job_release(&job);
    sim_flush(&job);
    divide_check(&results, (admitted != 0) && (job.failures == 0ULL),
                 "tessera: the device's daemon admits the test's job and it releases");
    mmgr_line_put(&results.line, "  record divide test: ");
    mmgr_line_decimal(&results.line, results.checks, 1u);
    mmgr_line_put(&results.line, " checks, ");
    mmgr_line_decimal(&results.line, results.failures, 1u);
    mmgr_line_put(&results.line, " failed\n");
    (void)(mmgr_line_ok(&results.line) &&
           (platform_line_out_put(results.line.out, mmgr_line_finish(&results.line)) == results.line.at));
    platform_cell_released(results.line.out, platform_place_g_program_owner);
    return (results.failures == 0ULL) ? 0 : 1;
}

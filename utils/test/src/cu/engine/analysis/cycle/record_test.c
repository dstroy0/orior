// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
//
// The record machine's host oracle on any part (engine_table.md item 11(f) 6, a second target). Programs over every
// record operation are encoded (keymath), arranged (key_schedule) and run by cycle_record_run_host, the exact integer
// library's own steps, with no device and no CUDA toolchain. Each program's inputs come from one xorshift stream:
// every host draws the same atoms, and the test prints a digest of the inputs and of every output word: two parts
// whose lines match run the record machine word for word alike. The device's record tests check the device against this
// same oracle on the x86 host. A part that matches x86 here matches the device too. It also checks that a
// positioned-out program with its registers reused writes the records the unreused one does, and that a zero divisor
// and an inexact division error on the run.
#include "../../../../../../../includes/base/exact_types/integers/exact_integer.h"
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../src/cu/engine/analysis/cycle/cycle.h"
#include "../../../../../../../src/cu/engine/analysis/key_schedule/key_schedule.h"
#include "../../../../../../../src/cu/engine/analysis/keymath/keymath.h"

#include "memoria_operor/memoria_operor.h"

#include "record_programs.h"

typedef struct
{
    unsigned int checks;
    unsigned int failed;
} HostResults;

static void host_check(HostResults *results, int passed, const char *what)
{
    results->checks += 1u;
    results->failed += passed ? 0u : 1u;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put(output_line, passed ? "ok  " : "FAIL");
        mmgr_line_put(output_line, " ");
        mmgr_line_put(output_line, what);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

// the program arranged and run over its members' atoms, with the index where one is given; its records' digest printed.
// 1 where it ran every lane, the records left in *records for the caller to free
static int host_run(HostResults *results, const HostProgram *program, int reuse, unsigned int *const *atoms,
                    const unsigned long long *bodies, const unsigned int *index, unsigned int **records)
{
    *records = NULL;
    HostLoaded loaded;
    if (host_load(program, reuse, &loaded) == 0)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put(output_line, program->name);
            mmgr_line_put(output_line, ": not arranged, module ");
            mmgr_line_decimal_signed(output_line, (int)loaded.error.module);
            mmgr_line_put(output_line, " site ");
            mmgr_line_decimal(output_line, loaded.error.site, 1u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        host_check(results, 0, program->name);
        return 0;
    }
    const unsigned int out_limbs = loaded.layout.out_limbs;
    // The records last past this call, and program_main gives them back. No call below the caller holds that life:
    // the persistent tier
    unsigned int *const out =
        (unsigned int *)platform_cell_cleared((size_t)HOST_TEST_LANES * out_limbs, sizeof(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    CycleRecordHostRequest request;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &request, .bytes = sizeof(request), .val = 0);
    request.layout = &loaded.layout;
    for (unsigned int member = 0u; member < program->members; member += 1u)
    {
        request.in[member] = atoms[member];
        request.bodies[member] = bodies[member];
    }
    request.index = index;
    request.count = HOST_TEST_LANES;
    request.out = out;
    request.error = &loaded.error;
    const long ran = (out != NULL) ? cycle_record_run_host(&request) : CYCLE_ERROR;
    unsigned long long inputs = HOST_TEST_FNV_BASIS;
    for (unsigned int member = 0u; member < program->members; member += 1u)
    {
        inputs ^= host_digest(atoms[member], bodies[member] * loaded.layout.in_limbs[member]);
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put(output_line, program->name);
        mmgr_line_put(output_line, reuse ? " (registers reused)" : "");
        mmgr_line_put(output_line, ": ");
        mmgr_line_decimal(output_line, program->count, 1u);
        mmgr_line_put(output_line, " steps, ");
        mmgr_line_decimal(output_line, out_limbs, 1u);
        mmgr_line_put(output_line, " out limbs, inputs ");
        mmgr_line_hex(output_line, inputs, 16u);
        mmgr_line_put(output_line, ", records ");
        mmgr_line_hex(output_line,
                      (ran == (long)HOST_TEST_LANES) ? host_digest(out, (unsigned long long)HOST_TEST_LANES * out_limbs)
                                                     : 0ULL,
                      16u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    char what[160];
    {
        VerbaLinea buffer_line = mmgr_line_over(what, sizeof(what));
        mmgr_line_put(&buffer_line, program->name);
        mmgr_line_put(&buffer_line, reuse ? " (registers reused)" : "");
        mmgr_line_put(&buffer_line, " runs its ");
        mmgr_line_decimal(&buffer_line, HOST_TEST_LANES, 1u);
        mmgr_line_put(&buffer_line, " lanes on the host");
        (void)mmgr_line_finish(&buffer_line);
    }
    host_check(results, ran == (long)HOST_TEST_LANES, what);
    host_free(&loaded);
    *records = out;
    return ran == (long)HOST_TEST_LANES;
}

// a program the host must error on the atoms given: the whole run errors, a request error of the cycle module
static void host_error(HostResults *results, const HostProgram *program, const unsigned int *atoms, const char *what)
{
    HostLoaded loaded;
    int ok = host_load(program, 0, &loaded);
    unsigned int *const out =
        ok ? (unsigned int *)platform_cell_cleared((size_t)HOST_TEST_LANES * loaded.layout.out_limbs,
                                                   sizeof(unsigned int), platform_place_g_program_owner,
                                                   PLATFORM_TIER_TEMPORARY)
           : NULL;
    if (ok)
    {
        CycleRecordHostRequest request;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &request, .bytes = sizeof(request), .val = 0);
        request.layout = &loaded.layout;
        request.in[0] = atoms;
        request.bodies[0] = HOST_TEST_LANES;
        request.count = HOST_TEST_LANES;
        request.out = out;
        request.error = &loaded.error;
        ok = (out != NULL) && (cycle_record_run_host(&request) == CYCLE_ERROR) &&
             (loaded.error.type == ENGINE_ERROR_REQUEST) && (loaded.error.module == ENGINE_MODULE_CYCLE);
        host_free(&loaded);
    }
    platform_cell_released(out, platform_place_g_program_owner);
    host_check(results, ok, what);
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    HostResults results = {0u, 0u};
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  record host test: ");
        mmgr_line_decimal(output_line, HOST_TEST_LANES, 1u);
        mmgr_line_put(output_line, " lanes a program, ORIOR_EXACT_LIMBS ");
        mmgr_line_decimal(output_line, (unsigned int)ORIOR_EXACT_LIMBS, 1u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    HostProgram program;
    const unsigned long long one_body[1] = {HOST_TEST_LANES};
    unsigned int *records = NULL;

    host_arithmetic(&program);
    unsigned int *atoms[2] = {host_atoms(program.in_limbs[0], HOST_TEST_LANES), NULL};
    int ran = host_run(&results, &program, 0, atoms, one_body, NULL, &records);
    unsigned int *reused = NULL;
    const int reran = host_run(&results, &program, 1, atoms, one_body, NULL, &reused);
    // both layouts write the same record width, the outputs being the same steps
    host_check(&results,
               ran && reran &&
                   (EMBED_CALL(memor.cmp, MemoriaCfg, .src = records, .other = reused,
                               .bytes = (size_t)HOST_TEST_LANES * sizeof(unsigned int)) == 0),
               "the reused registers write the records the unreused ones do");
    platform_cell_released(records, platform_place_g_program_owner);
    platform_cell_released(reused, platform_place_g_program_owner);
    platform_cell_released(atoms[0], platform_place_g_program_owner);

    host_division(&program);
    atoms[0] = host_atoms(program.in_limbs[0], HOST_TEST_LANES);
    ran = host_run(&results, &program, 0, atoms, one_body, NULL, &records);
    platform_cell_released(records, platform_place_g_program_owner);
    // the divisor taken bare errors once a lane's is zero. The numerator divided exactly by the divisor plus one
    // errors once a lane's does not divide
    HostProgram bare;
    host_bare_divisor(&bare);
    host_zero_divisor(atoms[0]);
    host_error(&results, &bare, atoms[0], "a zero divisor errors on the run");
    HostProgram inexact;
    host_inexact(&inexact, &bare);
    host_error(&results, &inexact, atoms[0], "an exact quotient that does not divide errors on the run");
    platform_cell_released(atoms[0], platform_place_g_program_owner);

    host_bitwise(&program);
    atoms[0] = host_atoms(program.in_limbs[0], HOST_TEST_LANES);
    ran = host_run(&results, &program, 0, atoms, one_body, NULL, &records);
    platform_cell_released(records, platform_place_g_program_owner);
    platform_cell_released(atoms[0], platform_place_g_program_owner);

    unsigned int *const wide = (unsigned int *)platform_cell_taken(512u * sizeof(unsigned int),
                                                                   platform_place_g_program_owner,
                                                                   PLATFORM_TIER_TEMPORARY);
    unsigned int *const narrow = (unsigned int *)platform_cell_taken(4096u * sizeof(unsigned int),
                                                                     platform_place_g_program_owner,
                                                                     PLATFORM_TIER_TEMPORARY);
    host_tables(&program, wide, narrow);
    atoms[0] = host_atoms(program.in_limbs[0], HOST_TEST_LANES);
    ran = host_run(&results, &program, 0, atoms, one_body, NULL, &records);
    platform_cell_released(records, platform_place_g_program_owner);
    platform_cell_released(atoms[0], platform_place_g_program_owner);
    platform_cell_released(wide, platform_place_g_program_owner);
    platform_cell_released(narrow, platform_place_g_program_owner);

    host_members(&program);
    atoms[0] = host_atoms(program.in_limbs[0], HOST_TEST_FIRST_BODIES);
    atoms[1] = host_atoms(program.in_limbs[1], HOST_TEST_SECOND_BODIES);
    const unsigned long long bodies[2] = {HOST_TEST_FIRST_BODIES, HOST_TEST_SECOND_BODIES};
    unsigned int *const index = (unsigned int *)platform_cell_taken(
        (size_t)HOST_TEST_LANES * 2u * sizeof(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    for (unsigned int lane = 0u; (index != NULL) && (lane < HOST_TEST_LANES); lane += 1u)
    {
        index[2u * lane] = host_random() % HOST_TEST_FIRST_BODIES;
        index[(2u * lane) + 1u] = host_random() % HOST_TEST_SECOND_BODIES;
    }
    ran = (index != NULL) && host_run(&results, &program, 0, atoms, bodies, index, &records);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  index ");
        mmgr_line_hex(output_line,
                      (index != NULL) ? host_digest(index, (unsigned long long)HOST_TEST_LANES * 2u) : 0ULL, 16u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    (void)ran;
    platform_cell_released(records, platform_place_g_program_owner);
    platform_cell_released(index, platform_place_g_program_owner);
    platform_cell_released(atoms[0], platform_place_g_program_owner);
    platform_cell_released(atoms[1], platform_place_g_program_owner);

    // drawn last and from no stream: every digest above stays as it was
    host_affine_limit(&program);
    HostLoaded limit;
    const int load_ok = host_load(&program, 0, &limit);
    const unsigned int doubled_bits = load_ok ? limit.key.term[2].bits : 0u;
    const unsigned int tripled_bits = load_ok ? limit.key.term[4].bits : 0u;
    if (load_ok)
    {
        host_free(&limit);
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  form limit: 2^64 takes ");
        mmgr_line_decimal(output_line, doubled_bits, 1u);
        mmgr_line_put(output_line, " bits, 3 . 2^63 takes ");
        mmgr_line_decimal(output_line, tripled_bits, 1u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    host_check(&results, (doubled_bits >= 65u) && (tripled_bits >= 66u),
               "a sum past the linear forms' limit takes the bits its value needs");
    atoms[0] = (unsigned int *)platform_cell_cleared(HOST_TEST_LANES, sizeof(unsigned int),
                                                     platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    ran = (atoms[0] != NULL) && host_run(&results, &program, 0, atoms, one_body, NULL, &records);
    platform_cell_released(records, platform_place_g_program_owner);
    platform_cell_released(atoms[0], platform_place_g_program_owner);

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  record host test: ");
        mmgr_line_decimal(output_line, results.checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, results.failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (results.failed == 0u) ? 0 : 1;
}

// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
//
// double_fields' ribosome checked 1:1 against double_fields.c. The record program double_fields_record fills is
// encoded, arranged and loaded by the calls engine_record_encode makes, swept on the device and run on the host, and
// every lane's four answers are checked against double_fields_sign, double_fields_exp, double_fields_mant and
// double_fields_merge on the same words. The lanes are the edges of a double, every field at its least and max,
// and drawn words; a merge's request carries words past every mask: the masking is tested as well. The test is
// one job on the device's tessera daemon.
#include "../../../../../../../includes/base/exact_types/integerfloats/double_fields/double_fields.h"
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../includes/platform/platform_device.h"
#include "../../../../../../../src/cu/engine/analysis/cycle/cycle.h"
#include "../../../../../../../src/cu/engine/analysis/key_schedule/key_schedule.h"
#include "../../../../../../../src/cu/engine/analysis/keymath/keymath.h"
#include "../../../../../../../src/cu/engine/engine.h"
#include "codegen_device.h"
#include "memoria_operor/memoria_operor.h"
#include "sim.h"
#include "verba_scribo/verba_linea.h"

#define DOUBLE_FIELDS_TEST_LINE 4096ULL
#define DOUBLE_FIELDS_TEST_DRAWN 4096u
#define DOUBLE_FIELDS_TEST_EDGES 14u
#define DOUBLE_FIELDS_TEST_LANES (DOUBLE_FIELDS_TEST_EDGES + DOUBLE_FIELDS_TEST_DRAWN)

typedef struct
{
    unsigned long long checks;
    unsigned long long failures;
    VerbaLinea line;
} DoubleFieldsTestResults;

static void double_fields_test_check(DoubleFieldsTestResults *results, int passed, const char *what)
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

// `bits` bits of a record at `offset`, which the program never makes negative: the low 64 bits, and in `above`
// whether any bit past the 64th is 1
static unsigned long long double_fields_test_take(const unsigned int *record, unsigned int offset, unsigned int bits,
                                                  int *above)
{
    unsigned long long word = 0ULL;
    *above = 0;
    for (unsigned int bit = 0u; bit < bits; bit += 1u)
    {
        const unsigned int from = offset + bit;
        const unsigned int set = (record[from / 32u] >> (from % 32u)) & 1u;
        if (bit < 64u)
        {
            word |= (unsigned long long)set << bit;
        }
        else if (set != 0u)
        {
            *above = 1;
        }
    }
    return word;
}

// xorshift64: the drawn words, the same on every run
static unsigned long long double_fields_test_draw(unsigned long long *state)
{
    unsigned long long value = *state;
    value ^= value << 13u;
    value ^= value >> 7u;
    value ^= value << 17u;
    *state = value;
    return value;
}

// double_fields.c's answer for one request, the request arranged as the header positions it: the bits, then the sign,
// the exponent and the mantissa
static void double_fields_test_reference(unsigned long long bits, unsigned long long sign, unsigned long long exp,
                                         unsigned long long mant,
                                         unsigned long long answer[DOUBLE_FIELDS_RECORD_OUTPUTS])
{
    unsigned long long positioned[4] = {bits, sign, exp, mant};
    static_assert(EMBED_SIZEOF(DoubleFieldsRequest) == EMBED_SIZEOF(positioned),
                  "DoubleFieldsRequest is not four words");
    const DoubleFieldsRequest *const request = (const DoubleFieldsRequest *)positioned;
    answer[0] = double_fields_sign(request);
    answer[1] = double_fields_exp(request);
    answer[2] = double_fields_mant(request);
    answer[3] = double_fields_merge(request);
}

int program_main(int count, char **arguments)
{
    DoubleFieldsTestResults results;
    results.checks = 0ULL;
    results.failures = 0ULL;
    results.line.capacity = DOUBLE_FIELDS_TEST_LINE;
    results.line.out = (char *)platform_cell_taken((embed_word)DOUBLE_FIELDS_TEST_LINE, platform_place_g_program_owner,
                                                   PLATFORM_TIER_TEMPORARY);
    results.line.at = 0ULL;
    if (results.line.out == EMBED_NULL)
    {
        return 2;
    }
    char job_capacity[SIM_LINE_CAPACITY];
    SimResults job;
    sim_open(&job, job_capacity);

    EngineRecordRequest program;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &program, .bytes = EMBED_SIZEOF(program), .val = 0);
    double_fields_test_check(&results, double_fields_record(&program) == 0L, "double_fields_record fills its program");
    double_fields_test_check(&results, double_fields_record(EMBED_NULL) != 0L,
                             "double_fields_record refuses no request");
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    EngineRecordKey math;
    const KeymathRecordRequest encode_request = {
        program.steps,        program.count,  program.field_bits,  program.fields, program.members, program.outputs,
        program.output_count, program.tables, program.table_count, &math,          &error};
    int ok = (keymath_record_encode(&encode_request) != KEYMATH_ERROR);
    double_fields_test_check(&results, ok, "the program encodes");
    EngineRecordLayout layout;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &layout, .bytes = EMBED_SIZEOF(layout), .val = 0);
    const KeyScheduleRecordRequest layout_request = {
        &math, program.field_offset, program.fields, program.in_limbs, program.reuse, &layout, &error};
    ok = ok && (key_schedule_record_layout(&layout_request) != KEY_SCHEDULE_ERROR);
    // the arena of the key, which the device encode takes as it arranges the program
    const unsigned long long arena_capacity = (ok != 0) ? math.arena_capacity : 0ULL;
    keymath_record_release(&math);
    double_fields_test_check(&results, ok, "the program arranges");

    // the lanes: member 0 a double's low and high words, member 1 a merge's sign, exponent and mantissa words
    static const unsigned long long s_edges[DOUBLE_FIELDS_TEST_EDGES] = {
        0x0000000000000000ULL, 0x8000000000000000ULL, 0x3FF0000000000000ULL, 0xC004000000000000ULL,
        0x7FF0000000000000ULL, 0xFFF0000000000000ULL, 0x7FF8000000000000ULL, 0x7FF0000000000001ULL,
        0x0000000000000001ULL, 0x000FFFFFFFFFFFFFULL, 0x0010000000000000ULL, 0x7FEFFFFFFFFFFFFFULL,
        0xFFFFFFFFFFFFFFFFULL, 0x00000000FFFFFFFFULL};
    const unsigned int out_limbs = layout.out_limbs;
    unsigned int *const bits =
        (unsigned int *)platform_cell_cleared((embed_word)DOUBLE_FIELDS_TEST_LANES * 2u, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const merges =
        (unsigned int *)platform_cell_cleared((embed_word)DOUBLE_FIELDS_TEST_LANES * 4u, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const index =
        (unsigned int *)platform_cell_cleared((embed_word)DOUBLE_FIELDS_TEST_LANES * 2u, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const host_out = (unsigned int *)platform_cell_cleared(
        (embed_word)DOUBLE_FIELDS_TEST_LANES * (out_limbs + 1u), EMBED_SIZEOF(unsigned int),
        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const device_answer = (unsigned int *)platform_cell_cleared(
        (embed_word)DOUBLE_FIELDS_TEST_LANES * (out_limbs + 1u), EMBED_SIZEOF(unsigned int),
        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long *const words = (unsigned long long *)platform_cell_cleared(
        (embed_word)DOUBLE_FIELDS_TEST_LANES * 4u, EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner,
        PLATFORM_TIER_TEMPORARY);
    ok = ok && (bits != EMBED_NULL) && (merges != EMBED_NULL) && (index != EMBED_NULL) && (host_out != EMBED_NULL) &&
         (device_answer != EMBED_NULL) && (words != EMBED_NULL);
    unsigned long long state = 0x9E3779B97F4A7C15ULL;
    for (unsigned int lane = 0u; ok && (lane < DOUBLE_FIELDS_TEST_LANES); lane += 1u)
    {
        const unsigned long long value =
            (lane < DOUBLE_FIELDS_TEST_EDGES) ? s_edges[lane] : double_fields_test_draw(&state);
        const unsigned long long sign =
            (lane < DOUBLE_FIELDS_TEST_EDGES) ? (unsigned long long)lane : (double_fields_test_draw(&state) >> 32u);
        const unsigned long long exp =
            (lane < DOUBLE_FIELDS_TEST_EDGES) ? (0x7FEULL + lane) : (double_fields_test_draw(&state) >> 32u);
        const unsigned long long mant =
            (lane < DOUBLE_FIELDS_TEST_EDGES) ? ~s_edges[lane] : double_fields_test_draw(&state);
        words[lane * 4u] = value;
        words[lane * 4u + 1u] = sign;
        words[lane * 4u + 2u] = exp;
        words[lane * 4u + 3u] = mant;
        bits[lane * 2u] = (unsigned int)(value & 0xFFFFFFFFULL);
        bits[lane * 2u + 1u] = (unsigned int)(value >> 32u);
        merges[lane * 4u] = (unsigned int)sign;
        merges[lane * 4u + 1u] = (unsigned int)exp;
        merges[lane * 4u + 2u] = (unsigned int)(mant & 0xFFFFFFFFULL);
        merges[lane * 4u + 3u] = (unsigned int)(mant >> 32u);
        index[lane * 2u] = lane;
        index[lane * 2u + 1u] = lane;
    }

    // The job declares the most that the test holds on the device at once. That is the arrangement on the device, or
    // the load, or the record with the members, the index, the records and the cells of the run
    const LayoutRequest device_request = {program.steps,        program.count,       program.field_bits,
                                          program.field_offset, program.fields,      program.members,
                                          program.in_limbs,     program.outputs,     program.output_count,
                                          program.tables,       program.table_count, program.reuse};
    const unsigned long long lanes = DOUBLE_FIELDS_TEST_LANES;
    const unsigned long long arranged = (ok != 0) ? layout_device_bytes(&device_request, arena_capacity) : 0ULL;
    const unsigned long long loaded = (ok != 0) ? cycle_record_load_bytes(&layout) : 0ULL;
    const unsigned long long swept =
        (ok != 0) ? (cycle_record_bytes(&layout) + platform_cell_bytes(lanes * 2u * EMBED_SIZEOF(unsigned int)) +
                     platform_cell_bytes(lanes * 4u * EMBED_SIZEOF(unsigned int)) +
                     platform_cell_bytes(lanes * 2u * EMBED_SIZEOF(unsigned int)) +
                     platform_cell_bytes(lanes * out_limbs * EMBED_SIZEOF(unsigned int)) +
                     cycle_record_run_bytes(out_limbs, lanes))
                  : 0ULL;
    unsigned long long declared = (arranged > loaded) ? arranged : loaded;
    declared = (swept > declared) ? swept : declared;
    ok = ok && (sim_job_submit(&job, "double_fields_test", count, arguments, declared) != 0);
    ok = ok && (layout_device_agrees(&device_request, &layout, 0) != 0);
    double_fields_test_check(&results, ok, "the program arranged on the device is the host's layout, word for word");
    unsigned int out_offset[DOUBLE_FIELDS_RECORD_OUTPUTS] = {0u, 0u, 0u, 0u};
    unsigned int out_bits[DOUBLE_FIELDS_RECORD_OUTPUTS] = {0u, 0u, 0u, 0u};
    for (unsigned int output = 0u; ok && (output < DOUBLE_FIELDS_RECORD_OUTPUTS); output += 1u)
    {
        out_offset[output] = layout.step_table[program.outputs[output]].out_offset;
        out_bits[output] = layout.step_table[program.outputs[output]].out_bits;
    }
    CycleRecord *record = EMBED_NULL;
    ok = ok && (cycle_record_load(&layout, &record, &error) != CYCLE_ERROR);
    double_fields_test_check(&results, ok, "the program loads");

    unsigned int *device_bits = EMBED_NULL;
    unsigned int *device_merges = EMBED_NULL;
    unsigned int *device_index = EMBED_NULL;
    unsigned int *device_out = EMBED_NULL;
    const embed_word out_bytes = (embed_word)DOUBLE_FIELDS_TEST_LANES * out_limbs * EMBED_SIZEOF(unsigned int);
    ok = ok &&
         (platform_device_room_taken((embed_word)DOUBLE_FIELDS_TEST_LANES * 2u * EMBED_SIZEOF(unsigned int),
                                     platform_place_g_program_owner, 1, (void **)&device_bits)) &&
         (platform_device_room_taken((embed_word)DOUBLE_FIELDS_TEST_LANES * 4u * EMBED_SIZEOF(unsigned int),
                                     platform_place_g_program_owner, 1, (void **)&device_merges)) &&
         (platform_device_room_taken((embed_word)DOUBLE_FIELDS_TEST_LANES * 2u * EMBED_SIZEOF(unsigned int),
                                     platform_place_g_program_owner, 1, (void **)&device_index)) &&
         (platform_device_room_taken(out_bytes, platform_place_g_program_owner, 1, (void **)&device_out)) &&
         (platform_device_crossed_into(device_bits, bits,
                                       (embed_word)DOUBLE_FIELDS_TEST_LANES * 2u * EMBED_SIZEOF(unsigned int))) &&
         (platform_device_crossed_into(device_merges, merges,
                                       (embed_word)DOUBLE_FIELDS_TEST_LANES * 4u * EMBED_SIZEOF(unsigned int))) &&
         (platform_device_crossed_into(device_index, index,
                                       (embed_word)DOUBLE_FIELDS_TEST_LANES * 2u * EMBED_SIZEOF(unsigned int)));
    if (ok)
    {
        const CycleRecordRunRequest run = {record,
                                           {device_bits, device_merges, EMBED_NULL},
                                           {DOUBLE_FIELDS_TEST_LANES, DOUBLE_FIELDS_TEST_LANES, 0ULL},
                                           device_index,
                                           DOUBLE_FIELDS_TEST_LANES,
                                           device_out,
                                           &error};
        ok = (cycle_record_run(&run) == (long)DOUBLE_FIELDS_TEST_LANES) &&
             (platform_device_crossed_out(device_answer, device_out, out_bytes));
    }
    double_fields_test_check(&results, ok, "the ribosome sweeps on the device");
    const CycleRecordHostRequest host = {
        &layout, {bits, merges, EMBED_NULL}, {DOUBLE_FIELDS_TEST_LANES, DOUBLE_FIELDS_TEST_LANES, 0ULL},
        index,   DOUBLE_FIELDS_TEST_LANES,   host_out,
        &error};
    const int host_ran = ok && (cycle_record_run_host(&host) == (long)DOUBLE_FIELDS_TEST_LANES);
    double_fields_test_check(&results, host_ran, "the ribosome runs on the host");
    double_fields_test_check(&results,
                             host_ran && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = host_out, .other = device_answer,
                                                     .bytes = out_bytes) == 0),
                             "the device's answers equal the host's word for word");

    static const char *const s_names[DOUBLE_FIELDS_RECORD_OUTPUTS] = {"double_fields_sign", "double_fields_exp",
                                                                      "double_fields_mant", "double_fields_merge"};
    unsigned long long wrong[DOUBLE_FIELDS_RECORD_OUTPUTS] = {0ULL, 0ULL, 0ULL, 0ULL};
    for (unsigned int lane = 0u; host_ran && (lane < DOUBLE_FIELDS_TEST_LANES); lane += 1u)
    {
        unsigned long long answer[DOUBLE_FIELDS_RECORD_OUTPUTS];
        double_fields_test_reference(words[lane * 4u], words[lane * 4u + 1u], words[lane * 4u + 2u],
                                     words[lane * 4u + 3u], answer);
        for (unsigned int output = 0u; output < DOUBLE_FIELDS_RECORD_OUTPUTS; output += 1u)
        {
            int above = 0;
            const unsigned long long ribosome = double_fields_test_take(&device_answer[(embed_word)lane * out_limbs],
                                                                        out_offset[output], out_bits[output], &above);
            if ((ribosome != answer[output]) || (above != 0))
            {
                wrong[output] += 1ULL;
            }
        }
    }
    for (unsigned int output = 0u; output < DOUBLE_FIELDS_RECORD_OUTPUTS; output += 1u)
    {
        char what[160];
        {
            VerbaLinea buffer_line = mmgr_line_over(what, EMBED_SIZEOF(what));
            mmgr_line_put(&buffer_line, s_names[output]);
            mmgr_line_put(&buffer_line, ": the ribosome answers what double_fields.c answers on every lane (");
            mmgr_line_decimal(&buffer_line, wrong[output], 1u);
            mmgr_line_put(&buffer_line, " wrong)");
            (void)mmgr_line_finish(&buffer_line);
        }
        double_fields_test_check(&results, host_ran && (wrong[output] == 0ULL), what);
    }

    platform_device_given(device_bits, platform_place_g_program_owner);
    platform_device_given(device_merges, platform_place_g_program_owner);
    platform_device_given(device_index, platform_place_g_program_owner);
    platform_device_given(device_out, platform_place_g_program_owner);
    platform_cell_released(bits, platform_place_g_program_owner);
    platform_cell_released(merges, platform_place_g_program_owner);
    platform_cell_released(index, platform_place_g_program_owner);
    platform_cell_released(host_out, platform_place_g_program_owner);
    platform_cell_released(device_answer, platform_place_g_program_owner);
    platform_cell_released(words, platform_place_g_program_owner);
    if (record != EMBED_NULL)
    {
        cycle_record_release(record);
    }
    key_schedule_record_release(&layout);
    sim_job_release(&job);
    sim_flush(&job);
    double_fields_test_check(&results, (job.checks == 3ULL) && (job.failures == 0ULL),
                             "tessera: the device's daemon admits the test's job and it releases");
    mmgr_line_put(&results.line, "  double fields test: ");
    mmgr_line_decimal(&results.line, results.checks, 1u);
    mmgr_line_put(&results.line, " checks, ");
    mmgr_line_decimal(&results.line, results.failures, 1u);
    mmgr_line_put(&results.line, " failed\n");
    (void)(mmgr_line_ok(&results.line) &&
           (platform_line_out_put(results.line.out, mmgr_line_finish(&results.line)) == results.line.at));
    platform_cell_released(results.line.out, platform_place_g_program_owner);
    return (results.failures == 0ULL) ? 0 : 1;
}

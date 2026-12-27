// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
//
// The worked example of engine/prg_sch/README.md, run as written: a two-member program that moves each body by its
// velocity over a shared time step, x' = x + v . dt, and reports which side of the origin it lands on. The program is
// encoded, arranged on the host and on the device and loaded by the calls engine_record_encode makes, swept on the
// device with an index that pairs every body with the one time-step record, run again on the host, and each record
// decoded and checked against the arithmetic done directly. The test is one job on the device's tessera daemon,
// submitted before the program is loaded onto the device.
#include "../../../../../../../includes/base/exact_types/integers/exact_integer.h"
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../src/cu/engine/analysis/cycle/cycle.h"
#include "../../../../../../../src/cu/engine/analysis/key_schedule/key_schedule.h"
#include "../../../../../../../src/cu/engine/analysis/keymath/keymath.h"
#include "codegen_device.h"
#include "memoria_operor/memoria_operor.h"
#include "sim.h"
#include "verba_scribo/verba_linea.h"

#include "../../../../../../../includes/platform/platform_device.h"

#define GUIDE_TEST_LINE 4096ULL

#define GUIDE_TEST_BODIES 1000u

typedef struct
{
    unsigned long long checks;
    unsigned long long failures;
    VerbaLinea line;
} GuideResults;

static void guide_check(GuideResults *results, int passed, const char *what)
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

// `bits` of a value into a record at `offset`, two's complement when negative
static void guide_put(unsigned int *record, unsigned int offset, unsigned int bits, long long value)
{
    for (unsigned int bit = 0u; bit < bits; bit += 1u)
    {
        const unsigned int to = offset + bit;
        record[to / 32u] |= (unsigned int)(((unsigned long long)value >> bit) & 1ULL) << (to % 32u);
    }
}

// `bits` of a record at `offset` as two's complement
static long long guide_take(const unsigned int *record, unsigned int offset, unsigned int bits)
{
    unsigned long long word = 0ULL;
    for (unsigned int bit = 0u; bit < bits; bit += 1u)
    {
        const unsigned int from = offset + bit;
        word |= (unsigned long long)((record[from / 32u] >> (from % 32u)) & 1u) << bit;
    }
    if (((word >> (bits - 1u)) & 1ULL) != 0ULL)
    {
        word |= ~0ULL << bits;
    }
    return (long long)word;
}

int program_main(int count, char **arguments)
{
    GuideResults results;
    results.checks = 0ULL;
    results.failures = 0ULL;
    results.line.capacity = GUIDE_TEST_LINE;
    results.line.out = (char *)platform_cell_taken((embed_word)GUIDE_TEST_LINE, platform_place_g_program_owner,
                                                   PLATFORM_TIER_TEMPORARY);
    results.line.at = 0ULL;
    if (results.line.out == EMBED_NULL)
    {
        return 2;
    }
    char job_capacity[SIM_LINE_CAPACITY];
    SimResults job;
    sim_open(&job, job_capacity);

    // the program, as the README writes it
    const EngineRecordStep steps[6] = {
        {ENGINE_RECORD_FIELD_SIGNED, 0u, 0u, 0u}, // 0 x, field 0 of member 0
        {ENGINE_RECORD_FIELD_SIGNED, 1u, 0u, 0u}, // 1 v, field 1 of member 0
        {ENGINE_RECORD_FIELD, 2u, 0u, 1u},        // 2 dt, field 2 of member 1
        {ENGINE_RECORD_PRODUCT, 1u, 2u, 0u},      // 3 v . dt
        {ENGINE_RECORD_SUM, 0u, 3u, 0u},          // 4 x + v . dt
        {ENGINE_RECORD_COMPARE, 4u, 5u, 0u},      // 5 errored: reads itself
    };
    EngineRecordStep program[6];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = program, .src = steps, .bytes = EMBED_SIZEOF(steps));
    const unsigned int field_bits[3] = {32u, 16u, 16u};
    const unsigned int field_offset[3] = {0u, 32u, 0u};
    const unsigned int in_limbs[ENGINE_RECORD_MEMBERS_MAX] = {2u, 1u, 0u};
    const unsigned int outputs[2] = {4u, 5u};
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);

    // a step that reads itself or a later step errors at encode
    EngineRecordKey key;
    KeymathRecordRequest encode_request = {program, 6u, field_bits, 3u, 2u, outputs, 2u, EMBED_NULL, 0u, &key, &error};
    guide_check(&results, keymath_record_encode(&encode_request) == KEYMATH_ERROR,
                "a step reading itself errors at encode");

    // the side of the origin: compare x' against the constant 0
    program[5].operation = ENGINE_RECORD_CONSTANT;
    program[5].left = 0u;
    program[5].right = 0u;
    EngineRecordStep full[7];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = full, .src = program, .bytes = EMBED_SIZEOF(program));
    full[6].operation = ENGINE_RECORD_COMPARE;
    full[6].left = 4u;
    full[6].right = 5u;
    full[6].member = 0u;
    const unsigned int full_outputs[2] = {4u, 6u};
    encode_request.steps = full;
    encode_request.count = 7u;
    encode_request.outputs = full_outputs;
    int ok = keymath_record_encode(&encode_request) != KEYMATH_ERROR;
    guide_check(&results, ok, "the example program encodes");
    // the widths the encoding derived: 16 + 16 bits for the product, one more for the sum, 1 for the comparison
    guide_check(&results, ok && (key.term[3].bits == 32u) && (key.term[4].bits == 33u) && (key.term[6].bits == 1u),
                "the encoding derives 32 bits for v . dt, 33 for x + v . dt and 1 for the comparison");
    EngineRecordLayout layout;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &layout, .bytes = EMBED_SIZEOF(layout), .val = 0);
    const KeyScheduleRecordRequest layout_request = {&key, field_offset, 3u, in_limbs, 1, &layout, &error};
    ok = ok && (key_schedule_record_layout(&layout_request) != KEY_SCHEDULE_ERROR);
    guide_check(&results, ok, "the example program arranges");
    // The job declares the most that the test holds on the device at once. That is the arrangement on the device, or
    // the load, or the record with the bodies, the time step, the index, the records and the cells of the run
    const LayoutRequest device_request = {full,     7u,           field_bits, field_offset, 3u, 2u,
                                          in_limbs, full_outputs, 2u,         EMBED_NULL,   0u, 1};
    const unsigned long long member_bytes = (unsigned long long)GUIDE_TEST_BODIES * 2u * EMBED_SIZEOF(unsigned int);
    const unsigned long long arranged = (ok != 0) ? layout_device_bytes(&device_request, key.arena_capacity) : 0ULL;
    const unsigned long long loaded = (ok != 0) ? cycle_record_load_bytes(&layout) : 0ULL;
    const unsigned long long swept = (ok != 0)
                                         ? (cycle_record_bytes(&layout) + (3ULL * platform_cell_bytes(member_bytes)) +
                                            platform_cell_bytes(EMBED_SIZEOF(unsigned int)) +
                                            cycle_record_run_bytes(layout.out_limbs, GUIDE_TEST_BODIES))
                                         : 0ULL;
    unsigned long long declared = (arranged > loaded) ? arranged : loaded;
    declared = (swept > declared) ? swept : declared;
    ok = ok && sim_job_submit(&job, "record_guide_test", count, arguments, declared);
    // the program arranged on the device as well, checked against the host's layout, and the device's loaded
    ok = ok && (layout_device_agrees(&device_request, &layout, 1) != 0);
    guide_check(&results, ok, "the device arranges the example program word for word the host's");
    // the outputs pack in the order named, each one bit wider than its register for the sign
    guide_check(&results,
                ok && (layout.step_table[4].out_offset == 0u) && (layout.step_table[4].out_bits == 34u) &&
                    (layout.step_table[6].out_offset == 34u) && (layout.step_table[6].out_bits == 2u) &&
                    (layout.out_limbs == 2u),
                "the outputs pack as x' in bits 0..33 and the side in bits 34..35 of a 2-limb record");
    CycleRecord *record = EMBED_NULL;
    ok = ok && (cycle_record_load(&layout, &record, &error) != CYCLE_ERROR);
    guide_check(&results, ok, "the example program loads");

    // the bodies (member 0) and the one time step (member 1), paired by the index
    unsigned int *const bodies =
        (unsigned int *)platform_cell_cleared((embed_word)GUIDE_TEST_BODIES * 2u, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int step_record[1] = {0u};
    unsigned int *const index =
        (unsigned int *)platform_cell_taken((embed_word)GUIDE_TEST_BODIES * 2u * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const host_out =
        (unsigned int *)platform_cell_cleared((embed_word)GUIDE_TEST_BODIES * 2u, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const device_out =
        (unsigned int *)platform_cell_cleared((embed_word)GUIDE_TEST_BODIES * 2u, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const long long dt = 37;
    guide_put(step_record, 0u, 16u, dt);
    for (unsigned int body = 0u; body < GUIDE_TEST_BODIES; body += 1u)
    {
        const long long x = ((long long)body * 7919LL) - 4000000LL;
        const long long v = ((long long)(body % 200u) * 311LL) - 30000LL;
        guide_put(&bodies[body * 2u], 0u, 32u, x);
        guide_put(&bodies[body * 2u], 32u, 16u, v);
        index[2u * body] = body;
        index[(2u * body) + 1u] = 0u;
    }
    unsigned int *device_bodies = EMBED_NULL;
    unsigned int *device_step = EMBED_NULL;
    unsigned int *device_index = EMBED_NULL;
    unsigned int *device_record = EMBED_NULL;
    ok = ok && (bodies != EMBED_NULL) && (index != EMBED_NULL) && (host_out != EMBED_NULL) &&
         (device_out != EMBED_NULL) &&
         (platform_device_room_taken((embed_word)GUIDE_TEST_BODIES * 2u * EMBED_SIZEOF(unsigned int),
                                     platform_place_g_program_owner, 1, (void **)&device_bodies)) &&
         (platform_device_room_taken(EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, 1,
                                     (void **)&device_step)) &&
         (platform_device_room_taken((embed_word)GUIDE_TEST_BODIES * 2u * EMBED_SIZEOF(unsigned int),
                                     platform_place_g_program_owner, 1, (void **)&device_index)) &&
         (platform_device_room_taken((embed_word)GUIDE_TEST_BODIES * 2u * EMBED_SIZEOF(unsigned int),
                                     platform_place_g_program_owner, 1, (void **)&device_record)) &&
         (platform_device_crossed_into(device_bodies, bodies,
                                       (embed_word)GUIDE_TEST_BODIES * 2u * EMBED_SIZEOF(unsigned int))) &&
         (platform_device_crossed_into(device_step, step_record, EMBED_SIZEOF(unsigned int))) &&
         (platform_device_crossed_into(device_index, index,
                                       (embed_word)GUIDE_TEST_BODIES * 2u * EMBED_SIZEOF(unsigned int)));
    if (ok != 0)
    {
        const CycleRecordRunRequest run = {record,
                                           {device_bodies, device_step, EMBED_NULL},
                                           {GUIDE_TEST_BODIES, 1ULL, 0ULL},
                                           device_index,
                                           GUIDE_TEST_BODIES,
                                           device_record,
                                           &error};
        ok = (cycle_record_run(&run) == (long)GUIDE_TEST_BODIES) &&
             (platform_device_crossed_out(device_out, device_record,
                                          (embed_word)GUIDE_TEST_BODIES * 2u * EMBED_SIZEOF(unsigned int)));
    }
    guide_check(&results, ok, "the example sweeps on the device");
    const CycleRecordHostRequest host = {
        &layout, {bodies, step_record, EMBED_NULL}, {GUIDE_TEST_BODIES, 1ULL, 0ULL}, index, GUIDE_TEST_BODIES, host_out,
        &error};
    const int host_ran = (ok != 0) && (cycle_record_run_host(&host) == (long)GUIDE_TEST_BODIES);
    guide_check(&results, host_ran, "the example runs on the host");
    guide_check(&results,
                host_ran && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = host_out, .other = device_out,
                                        .bytes = (embed_word)GUIDE_TEST_BODIES * 2u * EMBED_SIZEOF(unsigned int)) == 0),
                "the device's records equal the host's word for word");
    int right = host_ran;
    for (unsigned int body = 0u; (right != 0) && (body < GUIDE_TEST_BODIES); body += 1u)
    {
        const long long x = ((long long)body * 7919LL) - 4000000LL;
        const long long v = ((long long)(body % 200u) * 311LL) - 30000LL;
        const long long moved = x + (v * dt);
        const long long side = (moved > 0LL) ? 1LL : ((moved < 0LL) ? -1LL : 0LL);
        right = (guide_take(&device_out[body * 2u], 0u, 34u) == moved) &&
                (guide_take(&device_out[body * 2u], 34u, 2u) == side);
    }
    guide_check(&results, right, "every body's x + v . dt and its side of the origin decode exactly");

    // a lane whose index names a record past its member errors on the sweep, and the record machine names it a request
    // error in an error of its own, since `error` already contains the encoding's error above
    index[0] = GUIDE_TEST_BODIES;
    EngineError over_limit_error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &over_limit_error, .bytes = EMBED_SIZEOF(over_limit_error), .val = 0);
    const CycleRecordHostRequest over_limit = {&layout,
                                               {bodies, step_record, EMBED_NULL},
                                               {GUIDE_TEST_BODIES, 1ULL, 0ULL},
                                               index,
                                               GUIDE_TEST_BODIES,
                                               host_out,
                                               &over_limit_error};
    guide_check(&results,
                (cycle_record_run_host(&over_limit) == CYCLE_ERROR) &&
                    (over_limit_error.type == ENGINE_ERROR_REQUEST) && (over_limit_error.module == ENGINE_MODULE_CYCLE),
                "an index past its member's records errors on the sweep, a request error from the record machine");

    platform_device_given(device_bodies, platform_place_g_program_owner);
    platform_device_given(device_step, platform_place_g_program_owner);
    platform_device_given(device_index, platform_place_g_program_owner);
    platform_device_given(device_record, platform_place_g_program_owner);
    platform_cell_released(bodies, platform_place_g_program_owner);
    platform_cell_released(index, platform_place_g_program_owner);
    platform_cell_released(host_out, platform_place_g_program_owner);
    platform_cell_released(device_out, platform_place_g_program_owner);
    if (record != EMBED_NULL)
    {
        cycle_record_release(record);
    }
    key_schedule_record_release(&layout);
    keymath_record_release(&key);
    sim_job_release(&job);
    sim_flush(&job);
    guide_check(&results, (job.checks == 3ULL) && (job.failures == 0ULL),
                "tessera: the device's daemon admits the test's job and it releases");
    mmgr_line_put(&results.line, "  record guide test: ");
    mmgr_line_decimal(&results.line, results.checks, 1u);
    mmgr_line_put(&results.line, " checks, ");
    mmgr_line_decimal(&results.line, results.failures, 1u);
    mmgr_line_put(&results.line, " failed\n");
    (void)(mmgr_line_ok(&results.line) &&
           (platform_line_out_put(results.line.out, mmgr_line_finish(&results.line)) == results.line.at));
    platform_cell_released(results.line.out, platform_place_g_program_owner);
    return (results.failures == 0ULL) ? 0 : 1;
}

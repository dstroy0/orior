// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// record_lane_test_enumerate.cu: enumeration, scale, edges, indexing and main
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../includes/platform/platform_device.h"
#include "memoria_operor/memoria_operor.h"
#include "record_lane_test_internal.h"

// every lane hits, one in 2^4, 2^8, 2^12 and 2^16, and none
static const unsigned long long s_lane_thresholds[LANE_TEST_THRESHOLDS] = {1ULL << 32u, 1ULL << 28u, 1ULL << 24u,
                                                                           1ULL << 20u, 1ULL << 16u, 0ULL};

// The search over 2^16 lanes of one shared record at each threshold: the host, the interpreter and the compiled
// program word for word, every lane's l, x, hash and hit against the host's arithmetic, and the latch three ways
static void lane_enumerate(LaneResults *results)
{
    const unsigned long long lanes = LANE_TEST_LANES;
    LaneProgram program;
    LaneSearch search;
    lane_search_build(&program, 1, &search);
    LaneLoaded interpreted;
    LaneLoaded compiled;
    const int interpreted_loads = lane_load(&program, 1, &interpreted);
    const int compiled_loads = interpreted_loads && lane_load(&program, 0, &compiled);
    lane_check(results, interpreted_loads && compiled_loads, "the search program encodes, arranges and loads twice");
    if (compiled_loads == 0)
    {
        if (interpreted_loads != 0)
        {
            lane_free(&interpreted);
        }
        return;
    }
    const int kernel = cycle_record_compiled(compiled.record);
    const int interpreter = (cycle_record_compiled(interpreted.record) == 0) ? 1 : 0;
    const DeviceRecordStep *const steps = compiled.layout.step_table;
    const unsigned int out_limbs = compiled.layout.out_limbs;
    const embed_word words = (embed_word)lanes * out_limbs;
    unsigned int *const host_out = (unsigned int *)platform_cell_cleared(
        words, EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const interpreted_out = (unsigned int *)platform_cell_cleared(
        words, EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const compiled_out = (unsigned int *)platform_cell_cleared(
        words, EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *device_shared = EMBED_NULL;
    unsigned int *device_interpreted = EMBED_NULL;
    unsigned int *device_compiled = EMBED_NULL;
    int ok = (host_out != EMBED_NULL) && (interpreted_out != EMBED_NULL) && (compiled_out != EMBED_NULL) &&
             (platform_device_room_taken(LANE_TEST_SHARED_LIMBS * EMBED_SIZEOF(unsigned int),
                                         platform_place_g_program_owner, 1, (void **)&device_shared)) &&
             (platform_device_room_taken(words * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, 1,
                                         (void **)&device_interpreted)) &&
             (platform_device_room_taken(words * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, 1,
                                         (void **)&device_compiled));
    lane_check(results, ok, "the search's records are allocated on the host and the device");
    int ran_all = ok;
    int words_all = ok;
    unsigned long long lanes_right = 0ULL;
    unsigned long long lanes_read = 0ULL;
    int latched_all = ok;
    mmgr_line_put(&results->line, "  enumerate: x = base + l over ");
    mmgr_line_decimal(&results->line, lanes, 1u);
    mmgr_line_put(&results->line, " lanes of one shared record, base 0x");
    mmgr_line_hex(&results->line, LANE_TEST_BASE, 1u);
    mmgr_line_put(&results->line, "; the compiled program ran ");
    mmgr_line_put(&results->line, (kernel != 0) ? "as its own kernel" : "on the interpreter");
    mmgr_line_put(&results->line, "\n  latch, first lane with hash < T:\n");
    for (unsigned int pick = 0u; ok && (pick < LANE_TEST_THRESHOLDS); pick += 1u)
    {
        const unsigned long long threshold = s_lane_thresholds[pick];
        unsigned int shared[LANE_TEST_SHARED_LIMBS];
        lane_shared(shared, LANE_TEST_BASE, threshold);
        const CycleRecordHostRequest host = {
            &compiled.layout, {shared, EMBED_NULL, EMBED_NULL}, {1ULL, 0ULL, 0ULL}, EMBED_NULL, lanes, host_out,
            &compiled.error};
        const int host_ran = cycle_record_run_host(&host) != CYCLE_ERROR;
        int device_ran =
            (platform_device_crossed_into(device_shared, shared, EMBED_SIZEOF(shared))) &&
            lane_sweep(&interpreted, device_shared, lanes, device_interpreted) &&
            lane_sweep(&compiled, device_shared, lanes, device_compiled) &&
            (platform_device_crossed_out(interpreted_out, device_interpreted, words * EMBED_SIZEOF(unsigned int))) &&
            (platform_device_crossed_out(compiled_out, device_compiled, words * EMBED_SIZEOF(unsigned int)));
        ran_all = ran_all && host_ran && device_ran;
        words_all = words_all && host_ran && device_ran &&
                    (EMBED_CALL(memor.cmp, MemoriaCfg, .src = host_out, .other = interpreted_out,
                                .bytes = words * EMBED_SIZEOF(unsigned int)) == 0) &&
                    (EMBED_CALL(memor.cmp, MemoriaCfg, .src = host_out, .other = compiled_out,
                                .bytes = words * EMBED_SIZEOF(unsigned int)) == 0);
        for (unsigned long long lane = 0ULL; host_ran && (lane < lanes); lane += 1ULL)
        {
            const unsigned int *const record = &host_out[lane * out_limbs];
            int lane_fits = 0;
            int value_fits = 0;
            int hash_fits = 0;
            int hit_fits = 0;
            const unsigned long long read_lane = lane_take(record, &steps[program.outputs[search.lane]], &lane_fits);
            const unsigned long long value = lane_take(record, &steps[program.outputs[search.value]], &value_fits);
            const unsigned long long hash = lane_take(record, &steps[program.outputs[search.hash]], &hash_fits);
            const unsigned long long hit = lane_take(record, &steps[program.outputs[search.hit]], &hit_fits);
            const unsigned long long native = (unsigned long long)lane_hash(LANE_TEST_BASE + lane);
            lanes_read += 1ULL;
            lanes_right += (lane_fits && value_fits && hash_fits && hit_fits && (read_lane == lane) &&
                            (value == (LANE_TEST_BASE + lane)) && (hash == native) &&
                            (hit == ((native < threshold) ? 1ULL : 0ULL)))
                               ? 1ULL
                               : 0ULL;
        }
        const DeviceRecordStep *const hit_step = &steps[program.outputs[search.hit]];
        unsigned long long interpreted_first = 0ULL;
        unsigned long long compiled_first = 0ULL;
        unsigned long long host_first = 0ULL;
        const int latched =
            device_ran && host_ran &&
            lane_latch_device(&interpreted, hit_step, device_interpreted, lanes, &interpreted_first,
                              &interpreted.error) &&
            lane_latch_device(&compiled, hit_step, device_compiled, lanes, &compiled_first, &compiled.error) &&
            lane_latch_host(&compiled, hit_step, host_out, lanes, &host_first, &compiled.error);
        const unsigned long long native_first = lane_native_first(LANE_TEST_BASE, threshold, lanes);
        latched_all = latched_all && latched && (interpreted_first == native_first) &&
                      (compiled_first == native_first) && (host_first == native_first);
        mmgr_line_put(&results->line, "    T = ");
        mmgr_line_decimal(&results->line, threshold, 1u);
        mmgr_line_put(&results->line, ": device ");
        lane_print(results, compiled_first);
        mmgr_line_put(&results->line, ", interpreter ");
        lane_print(results, interpreted_first);
        mmgr_line_put(&results->line, ", host scan ");
        lane_print(results, host_first);
        mmgr_line_put(&results->line, ", host arithmetic ");
        lane_print(results, native_first);
        mmgr_line_ch(&results->line, '\n');
    }
    mmgr_line_put(&results->line, "  ");
    mmgr_line_decimal(&results->line, lanes_right, 1u);
    mmgr_line_put(&results->line, " of ");
    mmgr_line_decimal(&results->line, lanes_read, 1u);
    mmgr_line_put(&results->line, " lane-thresholds read l, base + l, the hash and the hit the host reckons\n");
    lane_check(results, interpreter, "CYCLE_RECORD_INTERPRET=1 retains the interpreted load on the interpreter");
    lane_check(results, kernel, "the search program compiles to its own kernel (NVRTC and nvJitLink found)");
    lane_check(results, ran_all, "every run of the search, host and device, runs every lane of one shared record");
    lane_check(results, words_all, "the host, the interpreter and the compiled program agree word for word");
    lane_check(results, (lanes_read != 0ULL) && (lanes_right == lanes_read),
               "every lane reads its own number, base + l, the hash and the hit the host's arithmetic gives");
    lane_check(results, latched_all,
               "the latch on the device, over the interpreter's and the compiled program's records, returns the lane "
               "the host's serial scan and the host's arithmetic find first, at every threshold");
    platform_device_given(device_shared, platform_place_g_program_owner);
    platform_device_given(device_interpreted, platform_place_g_program_owner);
    platform_device_given(device_compiled, platform_place_g_program_owner);
    platform_cell_released(host_out, platform_place_g_program_owner);
    platform_cell_released(interpreted_out, platform_place_g_program_owner);
    platform_cell_released(compiled_out, platform_place_g_program_owner);
    lane_free(&interpreted);
    lane_free(&compiled);
}

// the hit alone over 2^24 lanes on the device, and the latch brings back only the lane
static void lane_scale(LaneResults *results)
{
    const unsigned long long lanes = LANE_TEST_SCALE_LANES;
    LaneProgram program;
    LaneSearch search;
    lane_search_build(&program, 0, &search);
    LaneLoaded loaded;
    if (lane_load(&program, 0, &loaded) == 0)
    {
        lane_check(results, 0, "the scale program encodes, arranges and loads");
        return;
    }
    const DeviceRecordStep *const hit_step = &loaded.layout.step_table[program.outputs[search.hit]];
    unsigned int shared[LANE_TEST_SHARED_LIMBS];
    lane_shared(shared, LANE_TEST_SCALE_BASE, LANE_TEST_SCALE_THRESHOLD);
    unsigned int *device_shared = EMBED_NULL;
    unsigned int *device_out = EMBED_NULL;
    unsigned long long first = 0ULL;
    const int ran =
        (platform_device_room_taken(EMBED_SIZEOF(shared), platform_place_g_program_owner, 1,
                                    (void **)&device_shared)) &&
        (platform_device_room_taken((embed_word)lanes * loaded.layout.out_limbs * EMBED_SIZEOF(unsigned int),
                                    platform_place_g_program_owner, 1, (void **)&device_out)) &&
        (platform_device_crossed_into(device_shared, shared, EMBED_SIZEOF(shared))) &&
        lane_sweep(&loaded, device_shared, lanes, device_out) &&
        lane_latch_device(&loaded, hit_step, device_out, lanes, &first, &loaded.error);
    const unsigned long long native_first = lane_native_first(LANE_TEST_SCALE_BASE, LANE_TEST_SCALE_THRESHOLD, lanes);
    mmgr_line_put(&results->line, "  scale: ");
    mmgr_line_decimal(&results->line, lanes, 1u);
    mmgr_line_put(&results->line, " lanes, base 0x");
    mmgr_line_hex(&results->line, LANE_TEST_SCALE_BASE, 1u);
    mmgr_line_put(&results->line, ", T = ");
    mmgr_line_decimal(&results->line, LANE_TEST_SCALE_THRESHOLD, 1u);
    mmgr_line_put(&results->line, ", ");
    mmgr_line_decimal(&results->line, loaded.layout.out_limbs, 1u);
    mmgr_line_put(&results->line, " limb a record ");
    mmgr_line_put(&results->line, (cycle_record_compiled(loaded.record) != 0) ? "compiled" : "interpreted");
    mmgr_line_put(&results->line, ": the device latches ");
    lane_print(results, first);
    mmgr_line_put(&results->line, ", the host's arithmetic finds ");
    lane_print(results, native_first);
    mmgr_line_ch(&results->line, '\n');
    lane_check(results, ran, "the scale search runs and latches on the device");
    lane_check(results, ran && (first == native_first), "over 2^24 lanes the device's latch is the host's first lane");
    platform_device_given(device_shared, platform_place_g_program_owner);
    platform_device_given(device_out, platform_place_g_program_owner);
    lane_free(&loaded);
}

// the latch's edges over records arranged by hand: bits outside the field set in every record, and the field set at the
// lanes the case names; the device and the host must both return the case's lane
static void lane_edges(LaneResults *results)
{
    const unsigned long long lanes = LANE_TEST_EDGE_LANES;
    const embed_word words = (embed_word)lanes * LANE_TEST_EDGE_LIMBS;
    unsigned int *const records = (unsigned int *)platform_cell_cleared(
        words, EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *device_records = EMBED_NULL;
    const int passed = (records != EMBED_NULL) &&
                       (platform_device_room_taken(words * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner,
                                                   1, (void **)&device_records));
    lane_check(results, passed, "the edge records are allocated");
    // each case: its field, and the lanes it sets in that field
    const unsigned int offsets[6] = {30u, 30u, 30u, 30u, 30u, 32u};
    const unsigned int widths[6] = {5u, 5u, 5u, 5u, 5u, 32u};
    const char *const names[6] = {"outside the field only",
                                  "lane 0 and others",
                                  "the last lane alone",
                                  "the least of many",
                                  "the field's bit in the second limb",
                                  "a field of a whole limb"};
    unsigned int matched = 0u;
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    mmgr_line_put(&results->line, "  latch edges over ");
    mmgr_line_decimal(&results->line, lanes, 1u);
    mmgr_line_put(&results->line, " records of two limbs:\n");
    for (unsigned int edge = 0u; passed && (edge < 6u); edge += 1u)
    {
        const unsigned int offset = offsets[edge];
        const unsigned int bits = widths[edge];
        // every bit outside the field set, in every record
        for (unsigned long long lane = 0ULL; lane < lanes; lane += 1ULL)
        {
            records[lane * LANE_TEST_EDGE_LIMBS] = 0xFFFFFFFFu;
            records[(lane * LANE_TEST_EDGE_LIMBS) + 1u] = 0xFFFFFFFFu;
            lane_put(&records[lane * LANE_TEST_EDGE_LIMBS], offset, bits, 0ULL);
        }
        unsigned long long expected = CYCLE_LATCH_NONE;
        if (edge == 1u)
        {
            lane_put(&records[0], offset, bits, 1ULL);
            lane_put(&records[777ULL * LANE_TEST_EDGE_LIMBS], offset, bits, 3ULL);
            lane_put(&records[(lanes - 1ULL) * LANE_TEST_EDGE_LIMBS], offset, bits, 31ULL);
            expected = 0ULL;
        }
        else if (edge == 2u)
        {
            lane_put(&records[(lanes - 1ULL) * LANE_TEST_EDGE_LIMBS], offset, bits, 16ULL);
            expected = lanes - 1ULL;
        }
        else if (edge == 3u)
        {
            for (unsigned int many = 0u; many < 64u; many += 1u)
            {
                const unsigned long long lane = lane_random() % lanes;
                lane_put(&records[lane * LANE_TEST_EDGE_LIMBS], offset, bits, 1ULL + (lane_random() % 31ULL));
                expected = (lane < expected) ? lane : expected;
            }
        }
        else if (edge == 4u)
        {
            // bit 33 of the record, the field's fourth, lies in the second limb
            const unsigned long long lane = 1ULL + (lane_random() % (lanes - 1ULL));
            lane_put(&records[lane * LANE_TEST_EDGE_LIMBS], offset, bits, 8ULL);
            expected = lane;
        }
        else if (edge == 5u)
        {
            const unsigned long long lane = lanes / 2ULL;
            lane_put(&records[lane * LANE_TEST_EDGE_LIMBS], offset, bits, 0x80000000ULL);
            expected = lane;
        }
        const CycleRecordLatchRequest device = {device_records, lanes, LANE_TEST_EDGE_LIMBS, offset, bits,
                                                EMBED_NULL,     &error};
        unsigned long long device_first = 0ULL;
        unsigned long long host_first = 0ULL;
        CycleRecordLatchRequest device_latch = device;
        device_latch.first = &device_first;
        CycleRecordLatchRequest host_latch = device;
        host_latch.records = records;
        host_latch.first = &host_first;
        const int ran = (platform_device_crossed_into(device_records, records, words * EMBED_SIZEOF(unsigned int))) &&
                        (cycle_record_latch(&device_latch) != CYCLE_ERROR) &&
                        (cycle_record_latch_host(&host_latch) != CYCLE_ERROR);
        const int right = ran && (device_first == expected) && (host_first == expected);
        matched += (right != 0) ? 1u : 0u;
        mmgr_line_put(&results->line, "    ");
        mmgr_line_put(&results->line, names[edge]);
        mmgr_line_put(&results->line, ", field at bit ");
        mmgr_line_decimal(&results->line, offset, 1u);
        mmgr_line_put(&results->line, ", ");
        mmgr_line_decimal(&results->line, bits, 1u);
        mmgr_line_put(&results->line, " bits: device ");
        lane_print(results, device_first);
        mmgr_line_put(&results->line, ", host ");
        lane_print(results, host_first);
        mmgr_line_put(&results->line, ", arranged ");
        lane_print(results, expected);
        mmgr_line_ch(&results->line, '\n');
    }
    lane_check(
        results, passed && (matched == 6u),
        "the latch returns the positioned-out lane on the device and the host at every edge, and none where only bits "
        "outside the field are set");
    // a field past the record, and no lanes, error
    unsigned long long error_first = 0ULL;
    const CycleRecordLatchRequest over_limit = {device_records, lanes, LANE_TEST_EDGE_LIMBS, 60u, 5u,
                                                &error_first,   &error};
    CycleRecordLatchRequest over_limit_host = over_limit;
    over_limit_host.records = records;
    const CycleRecordLatchRequest empty = {device_records, 0ULL, LANE_TEST_EDGE_LIMBS, 0u, 1u, &error_first, &error};
    lane_check(results,
               passed && (cycle_record_latch(&over_limit) == CYCLE_ERROR) &&
                   (cycle_record_latch_host(&over_limit_host) == CYCLE_ERROR) &&
                   (cycle_record_latch(&empty) == CYCLE_ERROR),
               "the latch errors on a field past its record and a count of no lanes");
    platform_device_given(device_records, platform_place_g_program_owner);
    platform_cell_released(records, platform_place_g_program_owner);
}

// Under an index the lane register is the lane: lane l reads record 4095 - l, whose base is (4095 - l) 2^20, and
// writes l and (4095 - l) 2^20 + l. A member of two records, with no index, still errors on three lanes
static void lane_indexed(LaneResults *results)
{
    const unsigned int lanes = LANE_TEST_INDEXED_LANES;
    LaneProgram program;
    LaneSearch search;
    lane_search_build(&program, 1, &search);
    LaneLoaded loaded;
    if (lane_load(&program, 0, &loaded) == 0)
    {
        lane_check(results, 0, "the indexed program encodes, arranges and loads");
        return;
    }
    const DeviceRecordStep *const steps = loaded.layout.step_table;
    const unsigned int out_limbs = loaded.layout.out_limbs;
    unsigned int *const records =
        (unsigned int *)platform_cell_cleared((embed_word)lanes * LANE_TEST_SHARED_LIMBS, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const index = (unsigned int *)platform_cell_cleared(
        lanes, EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const host_out =
        (unsigned int *)platform_cell_cleared((embed_word)lanes * out_limbs, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const device_copy =
        (unsigned int *)platform_cell_cleared((embed_word)lanes * out_limbs, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *device_records = EMBED_NULL;
    unsigned int *device_index = EMBED_NULL;
    unsigned int *device_out = EMBED_NULL;
    int ran =
        (records != EMBED_NULL) && (index != EMBED_NULL) && (host_out != EMBED_NULL) && (device_copy != EMBED_NULL);
    for (unsigned int lane = 0u; ran && (lane < lanes); lane += 1u)
    {
        lane_shared(&records[lane * LANE_TEST_SHARED_LIMBS], (unsigned long long)lane << 20u, 0ULL);
        index[lane] = lanes - 1u - lane;
    }
    const CycleRecordHostRequest host = {
        &loaded.layout, {records, EMBED_NULL, EMBED_NULL}, {lanes, 0ULL, 0ULL}, index, lanes, host_out, &loaded.error};
    ran = ran && (cycle_record_run_host(&host) != CYCLE_ERROR) &&
          (platform_device_room_taken((embed_word)lanes * LANE_TEST_SHARED_LIMBS * EMBED_SIZEOF(unsigned int),
                                      platform_place_g_program_owner, 1, (void **)&device_records)) &&
          (platform_device_room_taken((embed_word)lanes * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, 1,
                                      (void **)&device_index)) &&
          (platform_device_room_taken((embed_word)lanes * out_limbs * EMBED_SIZEOF(unsigned int),
                                      platform_place_g_program_owner, 1, (void **)&device_out)) &&
          (platform_device_crossed_into(device_records, records,
                                        (embed_word)lanes * LANE_TEST_SHARED_LIMBS * EMBED_SIZEOF(unsigned int))) &&
          (platform_device_crossed_into(device_index, index, (embed_word)lanes * EMBED_SIZEOF(unsigned int)));
    if (ran)
    {
        const CycleRecordRunRequest run = {loaded.record,
                                           {device_records, EMBED_NULL, EMBED_NULL},
                                           {lanes, 0ULL, 0ULL},
                                           device_index,
                                           lanes,
                                           device_out,
                                           &loaded.error};
        ran = (cycle_record_run(&run) != CYCLE_ERROR) &&
              (platform_device_crossed_out(device_copy, device_out,
                                           (embed_word)lanes * out_limbs * EMBED_SIZEOF(unsigned int)));
    }
    unsigned int right = 0u;
    for (unsigned int lane = 0u; ran && (lane < lanes); lane += 1u)
    {
        const unsigned int *const record = &host_out[(embed_word)lane * out_limbs];
        int lane_fits = 0;
        int value_fits = 0;
        const unsigned long long read_lane = lane_take(record, &steps[program.outputs[search.lane]], &lane_fits);
        const unsigned long long value = lane_take(record, &steps[program.outputs[search.value]], &value_fits);
        const unsigned long long body = (unsigned long long)(lanes - 1u - lane);
        right += (lane_fits && value_fits && (read_lane == lane) && (value == ((body << 20u) + lane))) ? 1u : 0u;
    }
    const int words = ran && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = host_out, .other = device_copy,
                                         .bytes = (embed_word)lanes * out_limbs * EMBED_SIZEOF(unsigned int)) == 0);
    // a member of two records and no index: three lanes error on the host and on the device
    const CycleRecordHostRequest short_host = {
        &loaded.layout, {records, EMBED_NULL, EMBED_NULL}, {2ULL, 0ULL, 0ULL}, EMBED_NULL, 3ULL, host_out,
        &loaded.error};
    const CycleRecordRunRequest short_run = {
        loaded.record, {device_records, EMBED_NULL, EMBED_NULL}, {2ULL, 0ULL, 0ULL}, EMBED_NULL, 3ULL, device_out,
        &loaded.error};
    const int error =
        ran && (cycle_record_run_host(&short_host) == CYCLE_ERROR) && (cycle_record_run(&short_run) == CYCLE_ERROR);
    mmgr_line_put(&results->line, "  indexed: ");
    mmgr_line_decimal(&results->line, right, 1u);
    mmgr_line_put(&results->line, " of ");
    mmgr_line_decimal(&results->line, lanes, 1u);
    mmgr_line_put(&results->line, " lanes reading record 4095 - l write l and its record's base + l\n");
    lane_check(results, words, "the indexed program's device records equal the host's word for word");
    lane_check(results, right == lanes, "under an index the lane register is the lane, not the record it reads");
    lane_check(results, error, "a member of two records with no index errors on three lanes, host and device");
    platform_device_given(device_records, platform_place_g_program_owner);
    platform_device_given(device_index, platform_place_g_program_owner);
    platform_device_given(device_out, platform_place_g_program_owner);
    platform_cell_released(records, platform_place_g_program_owner);
    platform_cell_released(index, platform_place_g_program_owner);
    platform_cell_released(host_out, platform_place_g_program_owner);
    platform_cell_released(device_copy, platform_place_g_program_owner);
    lane_free(&loaded);
}

// the pool of the test. The scale search checks 2^24 lanes, and each record array of the check takes 64 MiB
extern "C" unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 30u;
}

static void lane_most(unsigned long long *most, unsigned long long bytes)
{
    *most = (bytes > *most) ? bytes : *most;
}

// The most bytes that the four parts hold on the device at once, counted from the layouts of the host. Each part gives
// back all it took before the next begins. The return is 0 where a program does not arrange
static unsigned long long lane_declared(void)
{
    LaneProgram program;
    LaneSearch search;
    LaneLoaded all;
    LaneLoaded hit;
    lane_search_build(&program, 1, &search);
    if (lane_arranged(&program, &all) == 0)
    {
        return 0ULL;
    }
    lane_search_build(&program, 0, &search);
    if (lane_arranged(&program, &hit) == 0)
    {
        lane_arranged_release(&all);
        return 0ULL;
    }
    const unsigned long long shared = platform_cell_bytes(LANE_TEST_SHARED_LIMBS * EMBED_SIZEOF(unsigned int));
    const unsigned long long all_record = cycle_record_bytes(&all.layout);
    const unsigned int all_limbs = all.layout.out_limbs;
    unsigned long long most = 0ULL;
    // the enumeration: the interpreted load, and the compiled load beside it. Then both records with the shared record
    // and two arrays of records while a sweep or a latch runs
    lane_most(&most, lane_load_bytes(&all, 1));
    lane_most(&most, all_record + lane_load_bytes(&all, 0));
    const unsigned long long enumerated =
        (2ULL * all_record) + shared +
        (2ULL * platform_cell_bytes(LANE_TEST_LANES * all_limbs * EMBED_SIZEOF(unsigned int)));
    lane_most(&most, enumerated + cycle_record_run_bytes(all_limbs, LANE_TEST_LANES));
    lane_most(&most, enumerated + cycle_record_latch_bytes());
    // the scale: the load, and then the record with the shared record and the records of every lane
    lane_most(&most, lane_load_bytes(&hit, 0));
    const unsigned long long scaled =
        cycle_record_bytes(&hit.layout) + shared +
        platform_cell_bytes(LANE_TEST_SCALE_LANES * hit.layout.out_limbs * EMBED_SIZEOF(unsigned int));
    lane_most(&most, scaled + cycle_record_run_bytes(hit.layout.out_limbs, LANE_TEST_SCALE_LANES));
    lane_most(&most, scaled + cycle_record_latch_bytes());
    // the edges: the records and a latch
    lane_most(&most, platform_cell_bytes(LANE_TEST_EDGE_LANES * LANE_TEST_EDGE_LIMBS * EMBED_SIZEOF(unsigned int)) +
                         cycle_record_latch_bytes());
    // the indexed run: the load, and then the record with the members, the index and the records
    lane_most(&most, lane_load_bytes(&all, 0));
    const unsigned long long indexed =
        all_record +
        platform_cell_bytes((unsigned long long)LANE_TEST_INDEXED_LANES * LANE_TEST_SHARED_LIMBS *
                            EMBED_SIZEOF(unsigned int)) +
        platform_cell_bytes((unsigned long long)LANE_TEST_INDEXED_LANES * EMBED_SIZEOF(unsigned int)) +
        platform_cell_bytes((unsigned long long)LANE_TEST_INDEXED_LANES * all_limbs * EMBED_SIZEOF(unsigned int));
    lane_most(&most, indexed + cycle_record_run_bytes(all_limbs, LANE_TEST_INDEXED_LANES));
    lane_arranged_release(&hit);
    lane_arranged_release(&all);
    return most;
}

int program_main(int count, char **arguments)
{
    LaneResults results;
    results.checks = 0ULL;
    results.failures = 0ULL;
    results.line.capacity = LANE_TEST_LINE;
    results.line.out = (char *)platform_cell_taken((embed_word)LANE_TEST_LINE, platform_place_g_program_owner,
                                                   PLATFORM_TIER_TEMPORARY);
    results.line.at = 0ULL;
    if (results.line.out == EMBED_NULL)
    {
        return 2;
    }
    char job_capacity[SIM_LINE_CAPACITY];
    SimResults job;
    sim_open(&job, job_capacity);
    const unsigned long long declared = lane_declared();
    const int admitted = (declared != 0ULL) && sim_job_submit(&job, "record_lane_test", count, arguments, declared);
    if (admitted != 0)
    {
        lane_enumerate(&results);
        lane_scale(&results);
        lane_edges(&results);
        lane_indexed(&results);
    }
    sim_job_release(&job);
    sim_flush(&job);
    lane_check(&results, (admitted != 0) && (job.failures == 0ULL),
               "tessera: the device's daemon admits the test's job and it releases");
    mmgr_line_put(&results.line, "  record lane test: ");
    mmgr_line_decimal(&results.line, results.checks, 1u);
    mmgr_line_put(&results.line, " checks, ");
    mmgr_line_decimal(&results.line, results.failures, 1u);
    mmgr_line_put(&results.line, " failed\n");
    (void)(mmgr_line_ok(&results.line) &&
           (platform_line_out_put(results.line.out, mmgr_line_finish(&results.line)) == results.line.at));
    platform_cell_released(results.line.out, platform_place_g_program_owner);
    return (results.failures == 0ULL) ? 0 : 1;
}

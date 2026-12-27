// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
//
// The sort across lanes. cycle_record_sort reads a field of every record in device memory and writes, for each run of
// consecutive records, the run's lanes in the order of their fields read as magnitudes, equal fields in lane order: a
// run that fits one thread block's shared memory by a bitonic network over (field, lane), a longer run by a radix sort
// of four bits a pass. cycle_record_sort_host merges the same records in host memory. The two must agree word for word,
// and each run's order must be a permutation of its own lanes whose fields never fall and whose equal fields retain
// their lanes rising:
// - random records of nine limbs, fields one bit wide, four bits across two limbs, a whole limb, 37 bits across two
//   limbs, two hundred bits and the whole record, over runs of 1, 3, 1024, 16384 and every record, so that both the
//   network and the radix sort run, the one-bit field containing a tie in nearly every pair;
// - the order as an index: a record program sweeps the records through it and writes each run's fields rising.
// A request whose count is not a whole number of runs, whose count passes 2^32 records, or whose field passes its
// record errors on both routes before a record is read. The test is one job on the device's tessera daemon.
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../src/cu/engine/analysis/cycle/cycle.h"
#include "../../../../../../../src/cu/engine/analysis/key_schedule/key_schedule.h"
#include "../../../../../../../src/cu/engine/analysis/keymath/keymath.h"
#include "memoria_operor/memoria_operor.h"
#include "sim.h"
#include "verba_scribo/verba_linea.h"

#include "../../../../../../../includes/platform/platform_device.h"

#define SORT_TEST_LINE 8192ULL

// three times 2^14, so that runs of 3 divide them and a run of every record passes the shared memory
#define SORT_TEST_RECORDS (3ULL * (1ULL << 14u))

#define SORT_TEST_RECORD_LIMBS 9u

#define SORT_TEST_FIELDS 6u

#define SORT_TEST_GROUPS 5u

typedef struct
{
    unsigned long long checks;
    unsigned long long failures;
    VerbaLinea line;
} SortResults;

static unsigned long long s_sort_state = 0x5EED5027C0FFEE11ULL;

static unsigned long long sort_random(void)
{
    s_sort_state ^= s_sort_state << 13u;
    s_sort_state ^= s_sort_state >> 7u;
    s_sort_state ^= s_sort_state << 17u;
    return s_sort_state;
}

static void sort_check(SortResults *results, int passed, const char *what)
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

// The count pass. While it is on, the rooms, the loads, the runs and the sorts on the device take no cell. They add
// what the device would take to the most bytes. A host cell stands in for each room, and the device's route gives the
// answers of the host. s_sort_held is the bytes that the test holds on the device now
static int s_sort_counting = 0;
static unsigned long long s_sort_counted = 0ULL;
static unsigned long long s_sort_held = 0ULL;

static void sort_count(unsigned long long bytes)
{
    s_sort_counted = (bytes > s_sort_counted) ? bytes : s_sort_counted;
}

// a room of `bytes` on the device, or in the count pass the host cell `host` in its place
static int sort_room(unsigned long long bytes, void *host, void **cell)
{
    if (s_sort_counting != 0)
    {
        s_sort_held += platform_cell_bytes(bytes);
        sort_count(s_sort_held);
        *cell = host;
        return 1;
    }
    return platform_device_room_taken(bytes, platform_place_g_program_owner, 1, cell);
}

static void sort_given(void *cell, unsigned long long bytes)
{
    if (s_sort_counting != 0)
    {
        s_sort_held -= (cell != EMBED_NULL) ? platform_cell_bytes(bytes) : 0ULL;
        return;
    }
    platform_device_given(cell, platform_place_g_program_owner);
}

static int sort_into(void *into, const void *from, unsigned long long bytes)
{
    if (s_sort_counting != 0)
    {
        if (into != from)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = into, .src = from, .bytes = (embed_word)bytes);
        }
        return 1;
    }
    return platform_device_crossed_into(into, from, bytes);
}

static int sort_out(void *into, const void *from, unsigned long long bytes)
{
    if (s_sort_counting != 0)
    {
        if (into != from)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = into, .src = from, .bytes = (embed_word)bytes);
        }
        return 1;
    }
    return platform_device_crossed_out(into, from, bytes);
}

static long sort_run(int device, const unsigned int *records, unsigned long long count, unsigned long long group,
                     unsigned int out_limbs, unsigned int offset, unsigned int bits, unsigned int *order,
                     EngineError *error)
{
    const CycleRecordSortRequest request = {records, count, group, out_limbs, offset, bits, order, error};
    if ((device != 0) && (s_sort_counting != 0))
    {
        sort_count(s_sort_held + cycle_record_sort_bytes(&request));
        return cycle_record_sort_host(&request);
    }
    return (device != 0) ? cycle_record_sort(&request) : cycle_record_sort_host(&request);
}

// the order of two records' fields read as magnitudes, bit by bit from the top: -1, 0 or 1
static int sort_field_order(const unsigned int *records, unsigned int out_limbs, unsigned int offset, unsigned int bits,
                            unsigned int one, unsigned int other)
{
    const unsigned int *const first = &records[(unsigned long long)one * out_limbs];
    const unsigned int *const second = &records[(unsigned long long)other * out_limbs];
    for (unsigned int bit = bits; bit > 0u; bit -= 1u)
    {
        const unsigned int at = offset + bit - 1u;
        const unsigned int left = (first[at / 32u] >> (at % 32u)) & 1u;
        const unsigned int right = (second[at / 32u] >> (at % 32u)) & 1u;
        if (left != right)
        {
            return (left > right) ? 1 : -1;
        }
    }
    return 0;
}

// 1 where each run's order is a permutation of its own lanes, its fields never fall, and equal fields retain their
// lanes rising
static int sort_ordered(const unsigned int *records, const unsigned int *order, unsigned long long count,
                        unsigned long long group, unsigned int out_limbs, unsigned int offset, unsigned int bits,
                        unsigned char *seen)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = seen, .bytes = (embed_word)count, .val = 0);
    int ok = 1;
    for (unsigned long long at = 0ULL; (ok != 0) && (at < count); at += 1ULL)
    {
        const unsigned long long run = at / group;
        const unsigned int lane = order[at];
        ok = (lane < count) && ((lane / group) == run) && (seen[lane] == 0u);
        if (ok != 0)
        {
            seen[lane] = 1u;
        }
        if ((ok != 0) && ((at % group) != 0ULL))
        {
            const unsigned int before = order[at - 1ULL];
            const int compared = sort_field_order(records, out_limbs, offset, bits, before, lane);
            ok = (compared < 0) || ((compared == 0) && (before < lane));
        }
    }
    return ok;
}

// random records of nine limbs, sorted on the device and the host
static void sort_records(SortResults *results, unsigned int *records, unsigned int *device_records)
{
    const embed_word words = (embed_word)SORT_TEST_RECORDS * SORT_TEST_RECORD_LIMBS;
    unsigned int *const device_order =
        (unsigned int *)platform_cell_taken((embed_word)SORT_TEST_RECORDS * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const host_order =
        (unsigned int *)platform_cell_taken((embed_word)SORT_TEST_RECORDS * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *const seen = (unsigned char *)platform_cell_taken(
        (embed_word)SORT_TEST_RECORDS, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *order_on_device = EMBED_NULL;
    int ok = (device_order != EMBED_NULL) && (host_order != EMBED_NULL) && (seen != EMBED_NULL) &&
             (sort_room((unsigned long long)SORT_TEST_RECORDS * EMBED_SIZEOF(unsigned int), device_order,
                        (void **)&order_on_device));
    sort_check(results, ok, "the orders are allocated on the host and the device");
    const unsigned int offsets[SORT_TEST_FIELDS] = {0u, 30u, 32u, 7u, 7u, 0u};
    const unsigned int bits[SORT_TEST_FIELDS] = {1u, 4u, 32u, 37u, 200u, 32u * SORT_TEST_RECORD_LIMBS};
    const unsigned long long groups[SORT_TEST_GROUPS] = {1ULL, 3ULL, 1024ULL, 16384ULL, SORT_TEST_RECORDS};
    for (unsigned int field = 0u; (ok != 0) && (field < SORT_TEST_FIELDS); field += 1u)
    {
        for (embed_word word = 0u; word < words; word += 1u)
        {
            records[word] = (unsigned int)sort_random();
        }
        ok = sort_into(device_records, records, words * EMBED_SIZEOF(unsigned int));
        for (unsigned int g = 0u; (ok != 0) && (g < SORT_TEST_GROUPS); g += 1u)
        {
            EngineError error;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
            const int both = (sort_run(1, device_records, SORT_TEST_RECORDS, groups[g], SORT_TEST_RECORD_LIMBS,
                                       offsets[field], bits[field], order_on_device, &error) != CYCLE_ERROR) &&
                             (sort_out(device_order, order_on_device,
                                       (unsigned long long)SORT_TEST_RECORDS * EMBED_SIZEOF(unsigned int))) &&
                             (sort_run(0, records, SORT_TEST_RECORDS, groups[g], SORT_TEST_RECORD_LIMBS, offsets[field],
                                       bits[field], host_order, &error) != CYCLE_ERROR);
            const int same =
                both && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = device_order, .other = host_order,
                                    .bytes = (embed_word)SORT_TEST_RECORDS * EMBED_SIZEOF(unsigned int)) == 0);
            char what[200];
            {
                VerbaLinea buffer_line = mmgr_line_over(what, EMBED_SIZEOF(what));
                mmgr_line_put(&buffer_line, "fields of ");
                mmgr_line_decimal(&buffer_line, bits[field], 1u);
                mmgr_line_put(&buffer_line, " bits at bit ");
                mmgr_line_decimal(&buffer_line, offsets[field], 1u);
                mmgr_line_put(&buffer_line, ", runs of ");
                mmgr_line_decimal(&buffer_line, groups[g], 1u);
                mmgr_line_put(&buffer_line, ": the device equals the host word for word");
                (void)mmgr_line_finish(&buffer_line);
            }
            sort_check(results, same, what);
            const int ordered = both && sort_ordered(records, host_order, SORT_TEST_RECORDS, groups[g],
                                                     SORT_TEST_RECORD_LIMBS, offsets[field], bits[field], seen);
            {
                VerbaLinea buffer_line = mmgr_line_over(what, EMBED_SIZEOF(what));
                mmgr_line_put(&buffer_line, "fields of ");
                mmgr_line_decimal(&buffer_line, bits[field], 1u);
                mmgr_line_put(&buffer_line, " bits at bit ");
                mmgr_line_decimal(&buffer_line, offsets[field], 1u);
                mmgr_line_put(&buffer_line, ", runs of ");
                mmgr_line_decimal(&buffer_line, groups[g], 1u);
                mmgr_line_put(&buffer_line,
                              ": each run is its own lanes, its fields rising and its ties in lane order");
                (void)mmgr_line_finish(&buffer_line);
            }
            sort_check(results, ordered, what);
        }
    }
    // the refusals, on both routes
    for (int device = 0; (ok != 0) && (device < 2); device += 1)
    {
        EngineError error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        const unsigned int *const source = (device != 0) ? device_records : records;
        unsigned int *const target = (device != 0) ? order_on_device : host_order;
        sort_check(results,
                   sort_run(device, source, SORT_TEST_RECORDS, 1000ULL, SORT_TEST_RECORD_LIMBS, 0u, 32u, target,
                            &error) == CYCLE_ERROR,
                   (device != 0) ? "the device refuses a count that is not a whole number of runs"
                                 : "the host refuses a count that is not a whole number of runs");
        sort_check(results,
                   sort_run(device, source, (1ULL << 32u) + 1ULL, (1ULL << 32u) + 1ULL, SORT_TEST_RECORD_LIMBS, 0u, 32u,
                            target, &error) == CYCLE_ERROR,
                   (device != 0) ? "the device refuses a count past 2^32 records"
                                 : "the host refuses a count past 2^32 records");
        sort_check(results,
                   sort_run(device, source, SORT_TEST_RECORDS, SORT_TEST_RECORDS, SORT_TEST_RECORD_LIMBS, 1u,
                            32u * SORT_TEST_RECORD_LIMBS, target, &error) == CYCLE_ERROR,
                   (device != 0) ? "the device refuses a field that passes its record"
                                 : "the host refuses a field that passes its record");
    }
    sort_given(order_on_device, (unsigned long long)SORT_TEST_RECORDS * EMBED_SIZEOF(unsigned int));
    platform_cell_released(device_order, platform_place_g_program_owner);
    platform_cell_released(host_order, platform_place_g_program_owner);
    platform_cell_released(seen, platform_place_g_program_owner);
}

// the order as an index: a program reads member 0's field 0, 32 bits at bit 32, through the order and writes it out.
// Each run's outputs must rise, and equal the records' fields in the order's sequence
static void sort_index(SortResults *results, unsigned int *records, unsigned int *device_records)
{
    const unsigned long long group = 1024ULL;
    const embed_word words = (embed_word)SORT_TEST_RECORDS * SORT_TEST_RECORD_LIMBS;
    for (embed_word word = 0u; word < words; word += 1u)
    {
        records[word] = (unsigned int)sort_random();
    }
    EngineRecordKey key;
    EngineRecordLayout layout;
    CycleRecord *record = EMBED_NULL;
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &key, .bytes = EMBED_SIZEOF(key), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &layout, .bytes = EMBED_SIZEOF(layout), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    EngineRecordStep steps[1] = {EngineRecordStep{ENGINE_RECORD_FIELD, 0u, 0u, 0u}};
    const unsigned int outputs[1] = {0u};
    const unsigned int field_bits[1] = {32u};
    const unsigned int field_offset[1] = {32u};
    unsigned int in_limbs[ENGINE_RECORD_MEMBERS_MAX] = {SORT_TEST_RECORD_LIMBS, 0u, 0u};
    const KeymathRecordRequest encode = {steps, 1u, field_bits, 1u, 1u, outputs, 1u, EMBED_NULL, 0u, &key, &error};
    const KeyScheduleRecordRequest position = {&key, field_offset, 1u, in_limbs, 1, &layout, &error};
    int ok = (keymath_record_encode(&encode) != KEYMATH_ERROR) &&
             (key_schedule_record_layout(&position) != KEY_SCHEDULE_ERROR);
    unsigned long long record_held = 0ULL;
    if ((ok != 0) && (s_sort_counting != 0))
    {
        // the load beside what the test holds, and then the record that stays until its release
        sort_count(s_sort_held + cycle_record_load_bytes(&layout));
        record_held = cycle_record_bytes(&layout);
        s_sort_held += record_held;
    }
    else
    {
        ok = ok && (cycle_record_load(&layout, &record, &error) != CYCLE_ERROR);
    }
    sort_check(results, ok, "the index program is encoded, arranged and loaded");
    const unsigned int out_limbs = layout.out_limbs;
    unsigned int *const order =
        (unsigned int *)platform_cell_taken((embed_word)SORT_TEST_RECORDS * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const out =
        (unsigned int *)platform_cell_taken((embed_word)SORT_TEST_RECORDS * out_limbs * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *device_order = EMBED_NULL;
    unsigned int *device_out = EMBED_NULL;
    const unsigned long long order_bytes = (unsigned long long)SORT_TEST_RECORDS * EMBED_SIZEOF(unsigned int);
    const unsigned long long out_bytes = (unsigned long long)SORT_TEST_RECORDS * out_limbs * EMBED_SIZEOF(unsigned int);
    ok = ok && (order != EMBED_NULL) && (out != EMBED_NULL) &&
         (sort_into(device_records, records, words * EMBED_SIZEOF(unsigned int))) &&
         (sort_room(order_bytes, order, (void **)&device_order)) && (sort_room(out_bytes, out, (void **)&device_out)) &&
         (sort_run(1, device_records, SORT_TEST_RECORDS, group, SORT_TEST_RECORD_LIMBS, 32u, 32u, device_order,
                   &error) != CYCLE_ERROR);
    CycleRecordRunRequest sweep;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &sweep, .bytes = EMBED_SIZEOF(sweep), .val = 0);
    sweep.record = record;
    sweep.device_in[0] = device_records;
    sweep.bodies[0] = SORT_TEST_RECORDS;
    sweep.device_index = device_order;
    sweep.count = SORT_TEST_RECORDS;
    sweep.device_out = device_out;
    sweep.error = &error;
    if (s_sort_counting != 0)
    {
        // the cells of the run beside what the test holds. The host's sweep gives the records
        sort_count(s_sort_held + cycle_record_run_bytes(out_limbs, SORT_TEST_RECORDS));
        const CycleRecordHostRequest host = {
            &layout, {records, EMBED_NULL, EMBED_NULL}, {SORT_TEST_RECORDS, 0ULL, 0ULL}, order, SORT_TEST_RECORDS, out,
            &error};
        ok = ok && (cycle_record_run_host(&host) != CYCLE_ERROR);
    }
    else
    {
        ok = ok && (cycle_record_run(&sweep) != CYCLE_ERROR);
    }
    ok = ok && (sort_out(out, device_out, out_bytes)) && (sort_out(order, device_order, order_bytes));
    sort_check(results, ok, "the program sweeps the records through the order as its index");
    int rising = ok;
    int matching = ok;
    const DeviceRecordStep *const step = &layout.step_table[0];
    for (unsigned long long at = 0ULL; (ok != 0) && (at < SORT_TEST_RECORDS); at += 1ULL)
    {
        // the output is the 32-bit field, positioned at its offset in 33 bits; a field below 2^32 fills its low 32
        const unsigned int *const written = &out[at * out_limbs];
        unsigned long long value = 0ULL;
        for (unsigned int bit = 0u; bit < 32u; bit += 1u)
        {
            const unsigned int from = step->out_offset + bit;
            value |= (unsigned long long)((written[from / 32u] >> (from % 32u)) & 1u) << bit;
        }
        matching = matching && (value == records[((unsigned long long)order[at] * SORT_TEST_RECORD_LIMBS) + 1u]);
        if ((at % group) != 0ULL)
        {
            const unsigned int *const before = &out[(at - 1ULL) * out_limbs];
            unsigned long long previous = 0ULL;
            for (unsigned int bit = 0u; bit < 32u; bit += 1u)
            {
                const unsigned int from = step->out_offset + bit;
                previous |= (unsigned long long)((before[from / 32u] >> (from % 32u)) & 1u) << bit;
            }
            rising = rising && (previous <= value);
        }
    }
    sort_check(results, matching, "each swept output is the field of the lane the order names");
    sort_check(results, rising, "each run of 1024 swept outputs rises");
    sort_given(device_order, order_bytes);
    sort_given(device_out, out_bytes);
    s_sort_held -= record_held;
    platform_cell_released(order, platform_place_g_program_owner);
    platform_cell_released(out, platform_place_g_program_owner);
    if (record != EMBED_NULL)
    {
        cycle_record_release(record);
    }
    key_schedule_record_release(&layout);
    keymath_record_release(&key);
}

// the records on the host and the device, and the sorts and the index over them
static void sort_cases(SortResults *results)
{
    const embed_word words = (embed_word)SORT_TEST_RECORDS * SORT_TEST_RECORD_LIMBS;
    unsigned int *const records = (unsigned int *)platform_cell_taken(
        words * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *device_records = EMBED_NULL;
    const int opened =
        (records != EMBED_NULL) && (sort_room(words * EMBED_SIZEOF(unsigned int), records, (void **)&device_records));
    sort_check(results, opened, "the random records are allocated on the host and the device");
    if (opened != 0)
    {
        sort_records(results, records, device_records);
        sort_index(results, records, device_records);
    }
    sort_given(device_records, words * EMBED_SIZEOF(unsigned int));
    platform_cell_released(records, platform_place_g_program_owner);
}

int program_main(int count, char **arguments)
{
    SortResults results;
    results.checks = 0ULL;
    results.failures = 0ULL;
    results.line.capacity = SORT_TEST_LINE;
    results.line.out = (char *)platform_cell_taken((embed_word)SORT_TEST_LINE, platform_place_g_program_owner,
                                                   PLATFORM_TIER_TEMPORARY);
    results.line.at = 0ULL;
    if (results.line.out == EMBED_NULL)
    {
        return 2;
    }
    // the count pass runs the cases on the host first, and the job declares the most that the device holds at once.
    // Its checks and its text go back with it, and the draws start again after it
    SortResults counting = results;
    s_sort_counting = 1;
    sort_cases(&counting);
    s_sort_counting = 0;
    s_sort_state = 0x5EED5027C0FFEE11ULL;
    char job_capacity[SIM_LINE_CAPACITY];
    SimResults job;
    sim_open(&job, job_capacity);
    const int admitted = sim_job_submit(&job, "record_sort_test", count, arguments, s_sort_counted);
    if (admitted != 0)
    {
        sort_cases(&results);
    }
    sim_job_release(&job);
    sim_flush(&job);
    sort_check(&results, (admitted != 0) && (job.failures == 0ULL),
               "tessera: the device's daemon admits the test's job and it releases");
    mmgr_line_put(&results.line, "  record sort test: ");
    mmgr_line_decimal(&results.line, results.checks, 1u);
    mmgr_line_put(&results.line, " checks, ");
    mmgr_line_decimal(&results.line, results.failures, 1u);
    mmgr_line_put(&results.line, " failed\n");
    (void)(mmgr_line_ok(&results.line) &&
           (platform_line_out_put(results.line.out, mmgr_line_finish(&results.line)) == results.line.at));
    platform_cell_released(results.line.out, platform_place_g_program_owner);
    return (results.failures == 0ULL) ? 0 : 1;
}

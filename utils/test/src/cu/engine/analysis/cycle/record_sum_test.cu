// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
//
// The sum across lanes. cycle_record_sum reads a field of every record in device memory and returns, for each run of
// consecutive records, their exact sum as two's complement: each 32-bit limb summed into 64 bits by the records of a
// thread and one atomic add a run, the negative fields counted beside, and the carries and the sign taken on the host.
// cycle_record_sum_host adds the same records in order, each sign-extended. The two must agree word for word, and both
// must equal closed forms:
// - a record program's lane number l over 2^22 lanes: sum l = L(L - 1) / 2, sum -l, sum l^2 = (L - 1) L (2L - 1) / 6,
//   which passes 2^64, and sum -l^2, over all the lanes and over runs of 2^16, each run its own closed form;
// - random records of nine limbs, fields one bit wide, across two limbs, a whole limb, two hundred bits and the whole
//   record, over runs of 1, 3, 1024 and every record;
// - every field at its max negative and at its max positive, the sums' two ends.
// A request whose sums cannot represent the run's total, whose count is not a whole number of runs, or whose run passes
// 2^32 records errors on both routes before a record is read. The test is one job on the device's tessera daemon.
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../src/cu/engine/analysis/cycle/cycle.h"
#include "../../../../../../../src/cu/engine/analysis/key_schedule/key_schedule.h"
#include "../../../../../../../src/cu/engine/analysis/keymath/keymath.h"
#include "memoria_operor/memoria_operor.h"
#include "sim.h"
#include "verba_scribo/verba_linea.h"

#include "../../../../../../../includes/platform/platform_device.h"

#define SUM_TEST_LINE 8192ULL

#define SUM_TEST_STEPS 8u

#define SUM_TEST_OUTPUTS 4u

// the lanes of the record program: l^2 summed over them passes 2^64
#define SUM_TEST_LANES (1ULL << 22u)

// the pool of the test. The sweep of 2^22 lanes takes a cell of 208 MiB on the temporary tier
extern "C" unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 30u;
}

// the runs the program's lanes are cut into
#define SUM_TEST_RUN (1ULL << 16u)

// the random records: three times 2^14, so that runs of 3 divide them
#define SUM_TEST_RECORDS (3ULL * (1ULL << 14u))

#define SUM_TEST_RECORD_LIMBS 9u

// the sums' limbs: 9 limbs of field and the bits of 2^32 records beside them
#define SUM_TEST_SUM_LIMBS 11u

#define SUM_TEST_FIELDS 6u

#define SUM_TEST_GROUPS 4u

typedef struct
{
    unsigned long long checks;
    unsigned long long failures;
    VerbaLinea line;
} SumResults;

static unsigned long long s_sum_state = 0x5EED5A1E5C0FFEE1ULL;

// The count pass. While it is on, the loads, the runs and the sums on the device take no cell. They add what the
// device would take to the most bytes. The device's route gives the records and the sums of the host. The bytes that
// the test holds on the device while a sum runs go in s_sum_held
static int s_sum_counting = 0;
static unsigned long long s_sum_counted = 0ULL;
static unsigned long long s_sum_held = 0ULL;

static void sum_count(unsigned long long bytes)
{
    s_sum_counted = (bytes > s_sum_counted) ? bytes : s_sum_counted;
}

static unsigned long long sum_random(void)
{
    s_sum_state ^= s_sum_state << 13u;
    s_sum_state ^= s_sum_state >> 7u;
    s_sum_state ^= s_sum_state << 17u;
    return s_sum_state;
}

static void sum_check(SumResults *results, int passed, const char *what)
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

// ---- small exact arithmetic on limbs, for the closed forms ----

static void limbs_set(unsigned int *value, unsigned int limbs, unsigned long long low)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = value, .bytes = limbs * EMBED_SIZEOF(unsigned int), .val = 0);
    value[0] = (unsigned int)low;
    value[1] = (unsigned int)(low >> 32u);
}

static void limbs_multiply(unsigned int *value, unsigned int limbs, unsigned int factor)
{
    unsigned long long carry = 0ULL;
    for (unsigned int limb = 0u; limb < limbs; limb += 1u)
    {
        carry += (unsigned long long)value[limb] * factor;
        value[limb] = (unsigned int)carry;
        carry >>= 32u;
    }
}

static void limbs_divide(unsigned int *value, unsigned int limbs, unsigned int divisor)
{
    unsigned long long remainder = 0ULL;
    for (unsigned int limb = limbs; limb > 0u; limb -= 1u)
    {
        const unsigned long long part = (remainder << 32u) | value[limb - 1u];
        value[limb - 1u] = (unsigned int)(part / divisor);
        remainder = part % divisor;
    }
}

static void limbs_add(unsigned int *value, unsigned int limbs, const unsigned int *other)
{
    unsigned long long carry = 0ULL;
    for (unsigned int limb = 0u; limb < limbs; limb += 1u)
    {
        carry += (unsigned long long)value[limb] + other[limb];
        value[limb] = (unsigned int)carry;
        carry >>= 32u;
    }
}

static void limbs_negate(unsigned int *value, unsigned int limbs)
{
    unsigned long long carry = 1ULL;
    for (unsigned int limb = 0u; limb < limbs; limb += 1u)
    {
        carry += (unsigned long long)(~value[limb]);
        value[limb] = (unsigned int)carry;
        carry >>= 32u;
    }
}

// sum over l from first to first + count - 1 of l, and of l^2, each into `limbs` limbs
static void sum_closed(unsigned long long first, unsigned long long count, unsigned int *linear, unsigned int *square,
                       unsigned int limbs)
{
    unsigned int upper[SUM_TEST_SUM_LIMBS];
    unsigned int lower[SUM_TEST_SUM_LIMBS];
    // sum l below n is n (n - 1) / 2, and sum l^2 below n is (n - 1) n (2n - 1) / 6
    const unsigned long long ends[2] = {first + count, first};
    unsigned int *const parts[2] = {upper, lower};
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        const unsigned long long n = ends[side];
        unsigned int *const target = parts[side];
        limbs_set(target, limbs, n);
        limbs_multiply(target, limbs, (unsigned int)((n == 0ULL) ? 0ULL : (n - 1ULL)));
        limbs_divide(target, limbs, 2u);
        if (side == 0u)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = linear, .src = target,
                       .bytes = limbs * EMBED_SIZEOF(unsigned int));
        }
        else
        {
            limbs_negate(target, limbs);
            limbs_add(linear, limbs, target);
        }
        limbs_set(target, limbs, n);
        limbs_multiply(target, limbs, (unsigned int)((n == 0ULL) ? 0ULL : (n - 1ULL)));
        limbs_multiply(target, limbs, (unsigned int)((n == 0ULL) ? 0ULL : ((2ULL * n) - 1ULL)));
        limbs_divide(target, limbs, 6u);
        if (side == 0u)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = square, .src = target,
                       .bytes = limbs * EMBED_SIZEOF(unsigned int));
        }
        else
        {
            limbs_negate(target, limbs);
            limbs_add(square, limbs, target);
        }
    }
}

// ---- the two routes ----

static long sum_run(int device, const unsigned int *records, unsigned long long count, unsigned long long group,
                    unsigned int out_limbs, unsigned int offset, unsigned int bits, unsigned int sum_limbs,
                    unsigned int *sums, EngineError *error)
{
    const CycleRecordSumRequest request = {records, count, group, out_limbs, offset, bits, sum_limbs, sums, error};
    if ((device != 0) && (s_sum_counting != 0))
    {
        sum_count(s_sum_held + cycle_record_sum_bytes(&request));
        return cycle_record_sum_host(&request);
    }
    return (device != 0) ? cycle_record_sum(&request) : cycle_record_sum_host(&request);
}

// ---- a record program's lane number, its negative, its square and its square's negative ----

typedef struct
{
    EngineRecordKey key;
    EngineRecordLayout layout;
    CycleRecord *record;
    EngineError error;
} SumLoaded;

static int sum_load(SumLoaded *loaded)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = loaded, .bytes = EMBED_SIZEOF(*loaded), .val = 0);
    EngineRecordStep steps[SUM_TEST_STEPS];
    unsigned int count = 0u;
    steps[count++] = EngineRecordStep{ENGINE_RECORD_LANE, 0u, 0u, 0u};
    steps[count++] = EngineRecordStep{ENGINE_RECORD_CONSTANT, 0u, 0u, 0u};
    steps[count++] = EngineRecordStep{ENGINE_RECORD_DIFFERENCE, 1u, 0u, 0u};
    steps[count++] = EngineRecordStep{ENGINE_RECORD_PRODUCT, 0u, 0u, 0u};
    steps[count++] = EngineRecordStep{ENGINE_RECORD_DIFFERENCE, 1u, 3u, 0u};
    const unsigned int outputs[SUM_TEST_OUTPUTS] = {0u, 2u, 3u, 4u};
    const unsigned int field_bits[1] = {32u};
    const unsigned int field_offset[1] = {0u};
    unsigned int in_limbs[ENGINE_RECORD_MEMBERS_MAX] = {1u, 0u, 0u};
    const KeymathRecordRequest encode = {
        steps, count, field_bits, 1u, 1u, outputs, SUM_TEST_OUTPUTS, EMBED_NULL, 0u, &loaded->key, &loaded->error};
    if (keymath_record_encode(&encode) == KEYMATH_ERROR)
    {
        return 0;
    }
    const KeyScheduleRecordRequest layout = {&loaded->key,    field_offset,  1u, in_limbs, 1,
                                             &loaded->layout, &loaded->error};
    if (key_schedule_record_layout(&layout) == KEY_SCHEDULE_ERROR)
    {
        keymath_record_release(&loaded->key);
        return 0;
    }
    if (s_sum_counting != 0)
    {
        sum_count(cycle_record_load_bytes(&loaded->layout));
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

static void sum_free(SumLoaded *loaded)
{
    cycle_record_release(loaded->record);
    key_schedule_record_release(&loaded->layout);
    keymath_record_release(&loaded->key);
}

// the four outputs over 2^22 lanes, summed on the device and on the host, over all lanes and over runs of 2^16,
// against the closed forms
static void sum_program(SumResults *results)
{
    SumLoaded loaded;
    const int loaded_ok = sum_load(&loaded);
    sum_check(results, loaded_ok, "the lane program is encoded, arranged and loaded");
    if (loaded_ok == 0)
    {
        return;
    }
    const unsigned int out_limbs = loaded.layout.out_limbs;
    const embed_word words = (embed_word)SUM_TEST_LANES * out_limbs;
    unsigned int *const out = (unsigned int *)platform_cell_taken(
        words * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const unsigned long long runs = SUM_TEST_LANES / SUM_TEST_RUN;
    unsigned int *const device_sums =
        (unsigned int *)platform_cell_taken((embed_word)runs * SUM_TEST_SUM_LIMBS * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const host_sums =
        (unsigned int *)platform_cell_taken((embed_word)runs * SUM_TEST_SUM_LIMBS * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int shared[1] = {0u};
    unsigned int *device_shared = EMBED_NULL;
    unsigned int *device_out = EMBED_NULL;
    const CycleRecordRunRequest run = {
        loaded.record, {EMBED_NULL, EMBED_NULL, EMBED_NULL}, {1ULL, 0ULL, 0ULL}, EMBED_NULL, SUM_TEST_LANES, EMBED_NULL,
        &loaded.error};
    CycleRecordRunRequest sweep = run;
    int ok = (out != EMBED_NULL) && (device_sums != EMBED_NULL) && (host_sums != EMBED_NULL);
    if (s_sum_counting != 0)
    {
        // the record, the shared atom and the records of the run, kept while the sums run, and the cells of the run.
        // The host's records stand in for the device's
        s_sum_held = cycle_record_bytes(&loaded.layout) + platform_cell_bytes(EMBED_SIZEOF(shared)) +
                     platform_cell_bytes(words * EMBED_SIZEOF(unsigned int));
        sum_count(s_sum_held + cycle_record_run_bytes(out_limbs, SUM_TEST_LANES));
        const CycleRecordHostRequest host = {
            &loaded.layout, {shared, EMBED_NULL, EMBED_NULL}, {1ULL, 0ULL, 0ULL}, EMBED_NULL, SUM_TEST_LANES, out,
            &loaded.error};
        ok = ok && (cycle_record_run_host(&host) != CYCLE_ERROR);
        device_out = out;
    }
    else
    {
        ok = ok &&
             (platform_device_room_taken(EMBED_SIZEOF(shared), platform_place_g_program_owner, 1,
                                         (void **)&device_shared)) &&
             (platform_device_room_taken(words * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, 1,
                                         (void **)&device_out)) &&
             (platform_device_crossed_into(device_shared, shared, EMBED_SIZEOF(shared)));
        sweep.device_in[0] = device_shared;
        sweep.device_out = device_out;
        ok = ok && (cycle_record_run(&sweep) != CYCLE_ERROR) &&
             (platform_device_crossed_out(out, device_out, words * EMBED_SIZEOF(unsigned int)));
    }
    sum_check(results, ok, "the lane program sweeps 2^22 lanes on the device");
    const char *const names[SUM_TEST_OUTPUTS] = {"l", "-l", "l^2", "-l^2"};
    const unsigned int output_steps[SUM_TEST_OUTPUTS] = {0u, 2u, 3u, 4u};
    unsigned int linear[SUM_TEST_SUM_LIMBS];
    unsigned int square[SUM_TEST_SUM_LIMBS];
    for (unsigned int output = 0u; (ok != 0) && (output < SUM_TEST_OUTPUTS); output += 1u)
    {
        const DeviceRecordStep *const step = &loaded.layout.step_table[output_steps[output]];
        for (unsigned int cut = 0u; cut < 2u; cut += 1u)
        {
            const unsigned long long group = (cut == 0u) ? SUM_TEST_LANES : SUM_TEST_RUN;
            const unsigned long long cut_runs = SUM_TEST_LANES / group;
            EngineError error;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
            const int both = (sum_run(1, device_out, SUM_TEST_LANES, group, out_limbs, step->out_offset, step->out_bits,
                                      SUM_TEST_SUM_LIMBS, device_sums, &error) != CYCLE_ERROR) &&
                             (sum_run(0, out, SUM_TEST_LANES, group, out_limbs, step->out_offset, step->out_bits,
                                      SUM_TEST_SUM_LIMBS, host_sums, &error) != CYCLE_ERROR);
            int same = both;
            int closed = both;
            for (unsigned long long r = 0ULL; (both != 0) && (r < cut_runs); r += 1ULL)
            {
                sum_closed(r * group, group, linear, square, SUM_TEST_SUM_LIMBS);
                unsigned int *const expected = (output < 2u) ? linear : square;
                if ((output % 2u) == 1u)
                {
                    limbs_negate(expected, SUM_TEST_SUM_LIMBS);
                }
                same = same && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &device_sums[r * SUM_TEST_SUM_LIMBS],
                                           .other = &host_sums[r * SUM_TEST_SUM_LIMBS],
                                           .bytes = SUM_TEST_SUM_LIMBS * EMBED_SIZEOF(unsigned int)) == 0);
                closed = closed &&
                         (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &device_sums[r * SUM_TEST_SUM_LIMBS],
                                     .other = expected, .bytes = SUM_TEST_SUM_LIMBS * EMBED_SIZEOF(unsigned int)) == 0);
            }
            char what[160];
            {
                VerbaLinea buffer_line = mmgr_line_over(what, EMBED_SIZEOF(what));
                mmgr_line_put(&buffer_line, "sum of ");
                mmgr_line_put(&buffer_line, names[output]);
                mmgr_line_put(&buffer_line, " over ");
                mmgr_line_put(&buffer_line, (cut == 0u) ? "all 2^22 lanes" : "each run of 2^16");
                mmgr_line_put(&buffer_line, ": the device equals the host word for word");
                (void)mmgr_line_finish(&buffer_line);
            }
            sum_check(results, same, what);
            {
                VerbaLinea buffer_line = mmgr_line_over(what, EMBED_SIZEOF(what));
                mmgr_line_put(&buffer_line, "sum of ");
                mmgr_line_put(&buffer_line, names[output]);
                mmgr_line_put(&buffer_line, " over ");
                mmgr_line_put(&buffer_line, (cut == 0u) ? "all 2^22 lanes" : "each run of 2^16");
                mmgr_line_put(&buffer_line, " equals its closed form");
                (void)mmgr_line_finish(&buffer_line);
            }
            sum_check(results, closed, what);
        }
    }
    platform_device_given(device_shared, platform_place_g_program_owner);
    platform_device_given((s_sum_counting != 0) ? EMBED_NULL : device_out, platform_place_g_program_owner);
    platform_cell_released(out, platform_place_g_program_owner);
    platform_cell_released(device_sums, platform_place_g_program_owner);
    platform_cell_released(host_sums, platform_place_g_program_owner);
    sum_free(&loaded);
}

// random records of nine limbs, and the sums' two ends
static void sum_records(SumResults *results)
{
    const embed_word words = (embed_word)SUM_TEST_RECORDS * SUM_TEST_RECORD_LIMBS;
    unsigned int *const records = (unsigned int *)platform_cell_taken(
        words * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const device_sums = (unsigned int *)platform_cell_taken(
        (embed_word)SUM_TEST_RECORDS * SUM_TEST_SUM_LIMBS * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner,
        PLATFORM_TIER_TEMPORARY);
    unsigned int *const host_sums = (unsigned int *)platform_cell_taken(
        (embed_word)SUM_TEST_RECORDS * SUM_TEST_SUM_LIMBS * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner,
        PLATFORM_TIER_TEMPORARY);
    unsigned int *device_records = EMBED_NULL;
    int ok = (records != EMBED_NULL) && (device_sums != EMBED_NULL) && (host_sums != EMBED_NULL);
    if (s_sum_counting != 0)
    {
        // the records, kept while the sums run. The host's records stand in for the device's
        s_sum_held = platform_cell_bytes(words * EMBED_SIZEOF(unsigned int));
        device_records = records;
    }
    else
    {
        ok = ok && (platform_device_room_taken(words * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, 1,
                                               (void **)&device_records));
    }
    sum_check(results, ok, "the random records are allocated on the host and the device");
    const unsigned int offsets[SUM_TEST_FIELDS] = {0u, 5u, 30u, 32u, 7u, 0u};
    const unsigned int bits[SUM_TEST_FIELDS] = {1u, 31u, 34u, 32u, 200u, 32u * SUM_TEST_RECORD_LIMBS};
    const unsigned long long groups[SUM_TEST_GROUPS] = {1ULL, 3ULL, 1024ULL, SUM_TEST_RECORDS};
    // the fill: random, every field at its max negative (only the sign bit set), and at its max positive
    const char *const fills[3] = {"random", "max negative", "max positive"};
    for (unsigned int fill = 0u; (ok != 0) && (fill < 3u); fill += 1u)
    {
        for (unsigned int field = 0u; field < SUM_TEST_FIELDS; field += 1u)
        {
            for (embed_word word = 0u; word < words; word += 1u)
            {
                records[word] = (unsigned int)sum_random();
            }
            for (unsigned long long lane = 0ULL; (fill != 0u) && (lane < SUM_TEST_RECORDS); lane += 1ULL)
            {
                unsigned int *const record = &records[lane * SUM_TEST_RECORD_LIMBS];
                for (unsigned int bit = 0u; bit < bits[field]; bit += 1u)
                {
                    const unsigned int at = offsets[field] + bit;
                    const unsigned int set = (fill == 1u) ? ((bit + 1u) == bits[field]) : ((bit + 1u) != bits[field]);
                    record[at / 32u] = (record[at / 32u] & ~(1u << (at % 32u))) | ((set ? 1u : 0u) << (at % 32u));
                }
            }
            ok = ok && ((s_sum_counting != 0) ||
                        platform_device_crossed_into(device_records, records, words * EMBED_SIZEOF(unsigned int)));
            for (unsigned int g = 0u; (ok != 0) && (g < SUM_TEST_GROUPS); g += 1u)
            {
                EngineError error;
                EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
                const unsigned long long runs = SUM_TEST_RECORDS / groups[g];
                const int both =
                    (sum_run(1, device_records, SUM_TEST_RECORDS, groups[g], SUM_TEST_RECORD_LIMBS, offsets[field],
                             bits[field], SUM_TEST_SUM_LIMBS, device_sums, &error) != CYCLE_ERROR) &&
                    (sum_run(0, records, SUM_TEST_RECORDS, groups[g], SUM_TEST_RECORD_LIMBS, offsets[field],
                             bits[field], SUM_TEST_SUM_LIMBS, host_sums, &error) != CYCLE_ERROR);
                const int same =
                    both &&
                    (EMBED_CALL(memor.cmp, MemoriaCfg, .src = device_sums, .other = host_sums,
                                .bytes = (embed_word)runs * SUM_TEST_SUM_LIMBS * EMBED_SIZEOF(unsigned int)) == 0);
                char what[200];
                {
                    VerbaLinea buffer_line = mmgr_line_over(what, EMBED_SIZEOF(what));
                    mmgr_line_put(&buffer_line, fills[fill]);
                    mmgr_line_put(&buffer_line, " fields of ");
                    mmgr_line_decimal(&buffer_line, bits[field], 1u);
                    mmgr_line_put(&buffer_line, " bits at bit ");
                    mmgr_line_decimal(&buffer_line, offsets[field], 1u);
                    mmgr_line_put(&buffer_line, ", runs of ");
                    mmgr_line_decimal(&buffer_line, groups[g], 1u);
                    mmgr_line_put(&buffer_line, ": the device equals the host word for word");
                    (void)mmgr_line_finish(&buffer_line);
                }
                sum_check(results, same, what);
            }
        }
    }
    // the refusals, on both routes
    for (int device = 0; (ok != 0) && (device < 2); device += 1)
    {
        EngineError error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        const void *const from = (device != 0) ? (const void *)device_records : (const void *)records;
        const unsigned int *const source = (const unsigned int *)from;
        sum_check(results,
                  sum_run(device, source, SUM_TEST_RECORDS, SUM_TEST_RECORDS, SUM_TEST_RECORD_LIMBS, 0u,
                          32u * SUM_TEST_RECORD_LIMBS, SUM_TEST_RECORD_LIMBS, host_sums, &error) == CYCLE_ERROR,
                  (device != 0) ? "the device refuses sums too narrow for the run's total"
                                : "the host refuses sums too narrow for the run's total");
        sum_check(results,
                  sum_run(device, source, SUM_TEST_RECORDS, 1000ULL, SUM_TEST_RECORD_LIMBS, 0u, 32u, SUM_TEST_SUM_LIMBS,
                          host_sums, &error) == CYCLE_ERROR,
                  (device != 0) ? "the device refuses a count that is not a whole number of runs"
                                : "the host refuses a count that is not a whole number of runs");
        sum_check(results,
                  sum_run(device, source, SUM_TEST_RECORDS, (1ULL << 33u), SUM_TEST_RECORD_LIMBS, 0u, 32u,
                          SUM_TEST_SUM_LIMBS, host_sums, &error) == CYCLE_ERROR,
                  (device != 0) ? "the device refuses a run past 2^32 records"
                                : "the host refuses a run past 2^32 records");
    }
    platform_device_given((s_sum_counting != 0) ? EMBED_NULL : device_records, platform_place_g_program_owner);
    platform_cell_released(records, platform_place_g_program_owner);
    platform_cell_released(device_sums, platform_place_g_program_owner);
    platform_cell_released(host_sums, platform_place_g_program_owner);
}

int program_main(int count, char **arguments)
{
    SumResults results;
    results.checks = 0ULL;
    results.failures = 0ULL;
    results.line.capacity = SUM_TEST_LINE;
    results.line.out =
        (char *)platform_cell_taken((embed_word)SUM_TEST_LINE, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    results.line.at = 0ULL;
    if (results.line.out == EMBED_NULL)
    {
        return 2;
    }
    // the count pass runs the cases on the host first, and the job declares the most that the device holds at once.
    // Its checks and its text go back with it, and the draws start again after it
    SumResults counting = results;
    s_sum_counting = 1;
    sum_program(&counting);
    sum_records(&counting);
    s_sum_counting = 0;
    s_sum_state = 0x5EED5A1E5C0FFEE1ULL;
    char job_capacity[SIM_LINE_CAPACITY];
    SimResults job;
    sim_open(&job, job_capacity);
    const int admitted = sim_job_submit(&job, "record_sum_test", count, arguments, s_sum_counted);
    if (admitted != 0)
    {
        sum_program(&results);
        sum_records(&results);
    }
    sim_job_release(&job);
    sim_flush(&job);
    sum_check(&results, (admitted != 0) && (job.failures == 0ULL),
              "tessera: the device's daemon admits the test's job and it releases");
    mmgr_line_put(&results.line, "  record sum test: ");
    mmgr_line_decimal(&results.line, results.checks, 1u);
    mmgr_line_put(&results.line, " checks, ");
    mmgr_line_decimal(&results.line, results.failures, 1u);
    mmgr_line_put(&results.line, " failed\n");
    (void)(mmgr_line_ok(&results.line) &&
           (platform_line_out_put(results.line.out, mmgr_line_finish(&results.line)) == results.line.at));
    platform_cell_released(results.line.out, platform_place_g_program_owner);
    return (results.failures == 0ULL) ? 0 : 1;
}

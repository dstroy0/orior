// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// record_table_test_run.cu: programs, loading and running on host and device
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../includes/platform/platform_device.h"
#include "memoria_operor/memoria_operor.h"
#include "record_table_test_internal.h"

static unsigned long long s_table_state = 0xD1CE5EEDF00DCAFEULL;

// The count pass. While it is on, a load or a run on the device takes no cell. It adds what the device would take to
// the most bytes, and a run on the device gives the records of the host
static int s_table_counting = 0;
static unsigned long long s_table_counted = 0ULL;

void table_counting_set(int counting)
{
    s_table_counting = counting;
    s_table_state = 0xD1CE5EEDF00DCAFEULL;
}

unsigned long long table_counted(void)
{
    return s_table_counted;
}

static void table_count(unsigned long long bytes)
{
    s_table_counted = (bytes > s_table_counted) ? bytes : s_table_counted;
}

unsigned int table_random(void)
{
    s_table_state ^= s_table_state << 13u;
    s_table_state ^= s_table_state >> 7u;
    s_table_state ^= s_table_state << 17u;
    return (unsigned int)(s_table_state & 0xFFFFULL);
}

void table_check(TableResults *results, int passed, const char *what)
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

void table_program_init(TableProgram *program)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = program, .bytes = EMBED_SIZEOF(*program), .val = 0);
    program->fields = 1u;
    program->field_bits[0] = 16u;
    program->field_offset[0] = 0u;
    program->members = 1u;
    program->in_limbs[0] = 1u;
}

void table_step(TableProgram *program, EngineRecordOperation operation, unsigned int left, unsigned int right)
{
    EngineRecordStep *const step = &program->steps[program->count];
    step->operation = operation;
    step->left = left;
    step->right = right;
    step->member = 0u;
    program->count += 1u;
}

// Position a program out and load it to the device. Returns the layout's file_limbs, or -1 errored.
static long table_load(TableProgram *program, EngineRecordKey *key, EngineRecordLayout *layout, CycleRecord **record,
                       EngineError *error)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = error, .bytes = EMBED_SIZEOF(*error), .val = 0);
    const KeymathRecordRequest encode_request = {program->steps,
                                                 program->count,
                                                 program->field_bits,
                                                 program->fields,
                                                 program->members,
                                                 program->outputs,
                                                 program->output_count,
                                                 program->tables,
                                                 program->table_count,
                                                 key,
                                                 error};
    if (keymath_record_encode(&encode_request) == KEYMATH_ERROR)
    {
        return -1L;
    }
    const KeyScheduleRecordRequest layout_request = {
        key, program->field_offset, program->fields, program->in_limbs, program->reuse, layout, error};
    const long file_limbs = key_schedule_record_layout(&layout_request);
    if (file_limbs == KEY_SCHEDULE_ERROR)
    {
        keymath_record_release(key);
        return -1L;
    }
    if (s_table_counting != 0)
    {
        table_count(cycle_record_load_bytes(layout));
        *record = EMBED_NULL;
        return file_limbs;
    }
    if (cycle_record_load(layout, record, error) == CYCLE_ERROR)
    {
        keymath_record_release(key);
        key_schedule_record_release(layout);
        return -1L;
    }
    return file_limbs;
}

static void table_free(EngineRecordKey *key, EngineRecordLayout *layout, CycleRecord *record)
{
    cycle_record_release(record);
    key_schedule_record_release(layout);
    keymath_record_release(key);
}

// Run one program on the host over `count` single-word atoms, into `out` (count * out_limbs words).
int table_run_host(TableProgram *program, const unsigned int *atoms, unsigned long long count, unsigned int *out,
                   unsigned int *out_limbs)
{
    EngineRecordKey key;
    EngineRecordLayout layout;
    CycleRecord *record = EMBED_NULL;
    EngineError error;
    if (table_load(program, &key, &layout, &record, &error) < 0L)
    {
        return 0;
    }
    *out_limbs = layout.out_limbs;
    const CycleRecordHostRequest request = {
        &layout, {atoms, EMBED_NULL, EMBED_NULL}, {count, 0ULL, 0ULL}, EMBED_NULL, count, out, &error};
    const int ok = cycle_record_run_host(&request) != CYCLE_ERROR;
    table_free(&key, &layout, record);
    return ok;
}

// Run one program on the device over `count` single-word atoms, into `out` (count * out_limbs words).
int table_run_device(TableProgram *program, const unsigned int *atoms, unsigned long long count, unsigned int *out,
                     unsigned int *out_limbs)
{
    EngineRecordKey key;
    EngineRecordLayout layout;
    CycleRecord *record = EMBED_NULL;
    EngineError error;
    if (table_load(program, &key, &layout, &record, &error) < 0L)
    {
        return 0;
    }
    if (s_table_counting != 0)
    {
        // the record, the atoms and the records of the run, and the cells of the run
        table_count(cycle_record_bytes(&layout) + platform_cell_bytes(count * EMBED_SIZEOF(unsigned int)) +
                    platform_cell_bytes(count * layout.out_limbs * EMBED_SIZEOF(unsigned int)) +
                    cycle_record_run_bytes(layout.out_limbs, count));
        *out_limbs = layout.out_limbs;
        const CycleRecordHostRequest host = {
            &layout, {atoms, EMBED_NULL, EMBED_NULL}, {count, 0ULL, 0ULL}, EMBED_NULL, count, out, &error};
        const int counted = cycle_record_run_host(&host) != CYCLE_ERROR;
        table_free(&key, &layout, record);
        return counted;
    }
    *out_limbs = cycle_record_out_limbs(record);
    unsigned int *device_atoms = EMBED_NULL;
    unsigned int *device_out = EMBED_NULL;
    int ok = platform_device_room_taken((embed_word)count * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner,
                                        1, (void **)&device_atoms) &&
             platform_device_room_taken((embed_word)count * (*out_limbs) * EMBED_SIZEOF(unsigned int),
                                        platform_place_g_program_owner, 1, (void **)&device_out) &&
             platform_device_crossed_into(device_atoms, atoms, (embed_word)count * EMBED_SIZEOF(unsigned int));
    if (ok != 0)
    {
        const CycleRecordRunRequest run = {
            record, {device_atoms, EMBED_NULL, EMBED_NULL}, {count, 0ULL, 0ULL}, EMBED_NULL, count, device_out, &error};
        ok = cycle_record_run(&run) != CYCLE_ERROR;
        ok = ok && platform_device_crossed_out(out, device_out,
                                               (embed_word)count * (*out_limbs) * EMBED_SIZEOF(unsigned int));
    }
    platform_device_given(device_atoms, platform_place_g_program_owner);
    platform_device_given(device_out, platform_place_g_program_owner);
    table_free(&key, &layout, record);
    return ok;
}

// Fill a table by running an ordinary-ops program over the whole 16-bit alphabet: table[x] is the low
// `value_bits` of the ops' output at input x. This makes the ops the table's oracle.
int table_fill_from_ops(TableProgram *oracle, unsigned int value_bits, unsigned int *values)
{
    unsigned int *const atoms =
        (unsigned int *)platform_cell_taken((embed_word)TABLE_TEST_ALPHABET * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const out = (unsigned int *)platform_cell_taken(
        (embed_word)TABLE_TEST_ALPHABET * ORIOR_RECORD_OUT_WORDS * EMBED_SIZEOF(unsigned int),
        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((atoms == EMBED_NULL) || (out == EMBED_NULL))
    {
        platform_cell_released(atoms, platform_place_g_program_owner);
        platform_cell_released(out, platform_place_g_program_owner);
        return 0;
    }
    for (unsigned int value = 0u; value < TABLE_TEST_ALPHABET; value += 1u)
    {
        atoms[value] = value;
    }
    unsigned int out_limbs = 0u;
    const int ok = table_run_host(oracle, atoms, TABLE_TEST_ALPHABET, out, &out_limbs);
    const unsigned int mask = (value_bits >= 32u) ? 0xFFFFFFFFu : ((1u << value_bits) - 1u);
    for (unsigned int value = 0u; (ok != 0) && (value < TABLE_TEST_ALPHABET); value += 1u)
    {
        values[value] = out[value * out_limbs] & mask;
    }
    platform_cell_released(atoms, platform_place_g_program_owner);
    platform_cell_released(out, platform_place_g_program_owner);
    return ok;
}

// One oracle-versus-table case: build the ops oracle, fill a table from it, run both a table program and
// the oracle over random inputs, and require the four outputs (table device, table host, oracle device,
// oracle host) to agree word for word.
void table_case(TableResults *results, const char *name, TableProgram *oracle, unsigned int value_bits)
{
    unsigned int *const values =
        (unsigned int *)platform_cell_taken((embed_word)TABLE_TEST_ALPHABET * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const atoms =
        (unsigned int *)platform_cell_taken((embed_word)TABLE_TEST_LANES * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const oracle_device = (unsigned int *)platform_cell_taken(
        (embed_word)TABLE_TEST_LANES * ORIOR_RECORD_OUT_WORDS * EMBED_SIZEOF(unsigned int),
        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const oracle_host = (unsigned int *)platform_cell_taken(
        (embed_word)TABLE_TEST_LANES * ORIOR_RECORD_OUT_WORDS * EMBED_SIZEOF(unsigned int),
        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const table_device = (unsigned int *)platform_cell_taken(
        (embed_word)TABLE_TEST_LANES * ORIOR_RECORD_OUT_WORDS * EMBED_SIZEOF(unsigned int),
        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const table_host = (unsigned int *)platform_cell_taken(
        (embed_word)TABLE_TEST_LANES * ORIOR_RECORD_OUT_WORDS * EMBED_SIZEOF(unsigned int),
        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int ok = (values != EMBED_NULL) && (atoms != EMBED_NULL) && (oracle_device != EMBED_NULL) &&
             (oracle_host != EMBED_NULL) && (table_device != EMBED_NULL) && (table_host != EMBED_NULL);
    ok = ok && table_fill_from_ops(oracle, value_bits, values);

    TableProgram table;
    table_program_init(&table);
    table_step(&table, ENGINE_RECORD_FIELD, 0u, 0u);
    table_step(&table, ENGINE_RECORD_TABLE, 0u, 0u);
    table.outputs[0] = 1u;
    table.output_count = 1u;
    table.tables[0].index_bits = 16u;
    table.tables[0].out_bits = value_bits;
    table.tables[0].values = values;
    table.table_count = 1u;

    for (unsigned int lane = 0u; lane < TABLE_TEST_LANES; lane += 1u)
    {
        atoms[lane] = table_random();
    }
    unsigned int a = 0u;
    unsigned int b = 0u;
    unsigned int c = 0u;
    unsigned int d = 0u;
    ok = ok && table_run_device(oracle, atoms, TABLE_TEST_LANES, oracle_device, &a);
    ok = ok && table_run_host(oracle, atoms, TABLE_TEST_LANES, oracle_host, &b);
    ok = ok && table_run_device(&table, atoms, TABLE_TEST_LANES, table_device, &c);
    ok = ok && table_run_host(&table, atoms, TABLE_TEST_LANES, table_host, &d);
    table_check(results, ok && (a == b) && (b == c) && (c == d), name);
    if (ok != 0)
    {
        const embed_word bytes = (embed_word)TABLE_TEST_LANES * a * EMBED_SIZEOF(unsigned int);
        table_check(results,
                    EMBED_CALL(memor.cmp, MemoriaCfg, .src = oracle_device, .other = oracle_host, .bytes = bytes) == 0,
                    name);
        table_check(results,
                    EMBED_CALL(memor.cmp, MemoriaCfg, .src = table_device, .other = oracle_device, .bytes = bytes) == 0,
                    name);
        table_check(results,
                    EMBED_CALL(memor.cmp, MemoriaCfg, .src = table_host, .other = oracle_device, .bytes = bytes) == 0,
                    name);
        mmgr_line_put(&results->line, "  ");
        mmgr_line_put(&results->line, name);
        mmgr_line_put(&results->line, ": the table reproduces the ops over ");
        mmgr_line_decimal(&results->line, TABLE_TEST_LANES, 1u);
        mmgr_line_put(&results->line, " lanes, device and host\n");
    }
    platform_cell_released(values, platform_place_g_program_owner);
    platform_cell_released(atoms, platform_place_g_program_owner);
    platform_cell_released(oracle_device, platform_place_g_program_owner);
    platform_cell_released(oracle_host, platform_place_g_program_owner);
    platform_cell_released(table_device, platform_place_g_program_owner);
    platform_cell_released(table_host, platform_place_g_program_owner);
}

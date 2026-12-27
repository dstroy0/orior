// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// record_coherence_test_programs.cu: draws, builds and programs
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../includes/platform/platform_device.h"
#include "memoria_operor/memoria_operor.h"
#include "record_coherence_test_internal.h"

static unsigned long long s_coherence_state = 0x2AD1C0DE5EED0001ULL;

// The count pass. While it is on, a load or a run on the device takes no cell. It adds what the device would take to
// the most bytes, and a run on the device gives the records of the host
static int s_coherence_counting = 0;
static unsigned long long s_coherence_counted = 0ULL;

void coherence_counting_set(int counting)
{
    s_coherence_counting = counting;
    s_coherence_state = 0x2AD1C0DE5EED0001ULL;
}

unsigned long long coherence_counted(void)
{
    return s_coherence_counted;
}

static void coherence_count(unsigned long long bytes)
{
    s_coherence_counted = (bytes > s_coherence_counted) ? bytes : s_coherence_counted;
}

unsigned int coherence_random(void)
{
    s_coherence_state ^= s_coherence_state << 13u;
    s_coherence_state ^= s_coherence_state >> 7u;
    s_coherence_state ^= s_coherence_state << 17u;
    return (unsigned int)(s_coherence_state >> 16u);
}

void coherence_check(CoherenceResults *results, int passed, const char *what)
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

unsigned int coherence_append(CoherenceProgram *program, EngineRecordOperation operation, unsigned int left,
                              unsigned int right)
{
    program->steps[program->count] = EngineRecordStep{operation, left, right, 0u};
    program->count += 1u;
    return program->count - 1u;
}

void coherence_output(CoherenceProgram *program, unsigned int step)
{
    program->outputs[program->output_count] = step;
    program->output_count += 1u;
}

int coherence_load(const CoherenceProgram *program, unsigned int fields, CoherenceLoaded *loaded)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = loaded, .bytes = EMBED_SIZEOF(*loaded), .val = 0);
    unsigned int field_bits[COHERENCE_TEST_INPUTS];
    unsigned int field_offset[COHERENCE_TEST_INPUTS];
    for (unsigned int field = 0u; field < fields; field += 1u)
    {
        field_bits[field] = COHERENCE_TEST_INPUT_BITS;
        field_offset[field] = 32u * field;
    }
    unsigned int in_limbs[ENGINE_RECORD_MEMBERS_MAX] = {fields, 0u, 0u};
    const KeymathRecordRequest encode_request = {
        program->steps,  program->count,       field_bits,   fields,        1u, program->outputs, program->output_count,
        program->tables, program->table_count, &loaded->key, &loaded->error};
    if (keymath_record_encode(&encode_request) == KEYMATH_ERROR)
    {
        return 0;
    }
    const KeyScheduleRecordRequest layout_request = {&loaded->key,    field_offset,  fields, in_limbs, 1,
                                                     &loaded->layout, &loaded->error};
    if (key_schedule_record_layout(&layout_request) == KEY_SCHEDULE_ERROR)
    {
        keymath_record_release(&loaded->key);
        return 0;
    }
    if (s_coherence_counting != 0)
    {
        coherence_count(cycle_record_load_bytes(&loaded->layout));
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

void coherence_free(CoherenceLoaded *loaded)
{
    cycle_record_release(loaded->record);
    key_schedule_record_release(&loaded->layout);
    keymath_record_release(&loaded->key);
}

// run a loaded program over `count` atoms on the host into host_out and on the device into device_out; each result
// is 1 run, 0 errored
void coherence_run(CoherenceLoaded *loaded, const unsigned int *atoms, unsigned int count, unsigned int *host_out,
                   unsigned int *device_out, int *host_ran, int *device_ran)
{
    const unsigned int in_limbs = loaded->layout.in_limbs[0];
    const unsigned int out_limbs = loaded->layout.out_limbs;
    const CycleRecordHostRequest host = {
        &loaded->layout, {atoms, EMBED_NULL, EMBED_NULL}, {count, 0ULL, 0ULL}, EMBED_NULL, count, host_out,
        &loaded->error};
    *host_ran = cycle_record_run_host(&host) != CYCLE_ERROR;
    if (s_coherence_counting != 0)
    {
        // the record, the atoms and the records of the run, and the cells of the run
        coherence_count(cycle_record_bytes(&loaded->layout) +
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

// an output of at max 64 bits, read back as two's complement
long long coherence_take(const unsigned int *record, const DeviceRecordStep *step)
{
    unsigned long long low = 0ULL;
    for (unsigned int bit = 0u; bit < step->out_bits; bit += 1u)
    {
        const unsigned int from = step->out_offset + bit;
        low |= (unsigned long long)((record[from / 32u] >> (from % 32u)) & 1u) << bit;
    }
    if ((step->out_bits < 64u) && (((low >> (step->out_bits - 1u)) & 1ULL) != 0ULL))
    {
        low |= ~0ULL << step->out_bits;
    }
    // a two's complement word read back as signed: the bit pattern is the value
    return (long long)low;
}

// a native 64-bit two's complement word reduced to w bits and read back signed, as ENGINE_RECORD_WRAP reads it
long long coherence_reduce(unsigned long long word, unsigned int bits)
{
    const unsigned long long low = word & ((1ULL << bits) - 1ULL);
    const unsigned long long top = 1ULL << (bits - 1u);
    // a set top retained bit means 2^bits comes off: low - top - top, taken apart so neither half leaves the signed
    // range
    return ((low & top) != 0ULL) ? ((long long)(low - top) - (long long)top) : (long long)low;
}

static unsigned long long coherence_native(EngineRecordOperation operation, unsigned long long left,
                                           unsigned long long right)
{
    if (operation == ENGINE_RECORD_SUM)
    {
        return left + right;
    }
    if (operation == ENGINE_RECORD_DIFFERENCE)
    {
        return left - right;
    }
    if (operation == ENGINE_RECORD_PRODUCT)
    {
        return left * right;
    }
    if (operation == ENGINE_RECORD_XOR)
    {
        return left ^ right;
    }
    return left & right;
}

// one random program of COHERENCE_TEST_OPERATIONS operations over the inputs and the values before: the ring and the
// bitwise operations, or with ring_only the sum, difference and product alone
void coherence_draw(CoherenceOperation *operations, int ring_only)
{
    static const EngineRecordOperation types[5] = {ENGINE_RECORD_SUM, ENGINE_RECORD_DIFFERENCE, ENGINE_RECORD_PRODUCT,
                                                   ENGINE_RECORD_XOR, ENGINE_RECORD_AND};
    const unsigned int type_count = (ring_only != 0) ? 3u : 5u;
    unsigned int products = 0u;
    for (unsigned int at = 0u; at < COHERENCE_TEST_OPERATIONS; at += 1u)
    {
        EngineRecordOperation operation = types[coherence_random() % type_count];
        if ((operation == ENGINE_RECORD_PRODUCT) && (products == COHERENCE_TEST_PRODUCTS_MAX))
        {
            operation = (ring_only != 0) ? ENGINE_RECORD_SUM : ENGINE_RECORD_XOR;
        }
        products += (operation == ENGINE_RECORD_PRODUCT) ? 1u : 0u;
        const unsigned int range = COHERENCE_TEST_INPUTS + at;
        operations[at].operation = operation;
        operations[at].left = coherence_random() % range;
        // the last operation reads the one before it. The output depends on the whole program
        operations[at].right = (at + 1u == COHERENCE_TEST_OPERATIONS) ? (range - 1u) : (coherence_random() % range);
    }
}

// the record program for one drawn program: the exact run, then at each width its wrap and the run wrapped at every
// step. Outputs, in order: for each width, the wrapped exact result, then the result wrapped at every step.
static void coherence_build(const CoherenceOperation *operations, CoherenceProgram *program)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = program, .bytes = EMBED_SIZEOF(*program), .val = 0);
    unsigned int value[COHERENCE_TEST_INPUTS + COHERENCE_TEST_OPERATIONS];
    for (unsigned int input = 0u; input < COHERENCE_TEST_INPUTS; input += 1u)
    {
        value[input] = coherence_append(program, ENGINE_RECORD_FIELD_SIGNED, input, 0u);
    }
    for (unsigned int at = 0u; at < COHERENCE_TEST_OPERATIONS; at += 1u)
    {
        value[COHERENCE_TEST_INPUTS + at] = coherence_append(program, operations[at].operation,
                                                             value[operations[at].left], value[operations[at].right]);
    }
    const unsigned int exact = value[COHERENCE_TEST_INPUTS + COHERENCE_TEST_OPERATIONS - 1u];
    for (unsigned int width = 0u; width < COHERENCE_TEST_WIDTHS; width += 1u)
    {
        const unsigned int bits = s_coherence_widths[width];
        coherence_output(program, coherence_append(program, ENGINE_RECORD_WRAP, exact, bits));
        unsigned int wrapped[COHERENCE_TEST_INPUTS + COHERENCE_TEST_OPERATIONS];
        for (unsigned int input = 0u; input < COHERENCE_TEST_INPUTS; input += 1u)
        {
            wrapped[input] = coherence_append(program, ENGINE_RECORD_WRAP, value[input], bits);
        }
        for (unsigned int at = 0u; at < COHERENCE_TEST_OPERATIONS; at += 1u)
        {
            const unsigned int step = coherence_append(program, operations[at].operation, wrapped[operations[at].left],
                                                       wrapped[operations[at].right]);
            wrapped[COHERENCE_TEST_INPUTS + at] = coherence_append(program, ENGINE_RECORD_WRAP, step, bits);
        }
        coherence_output(program, wrapped[COHERENCE_TEST_INPUTS + COHERENCE_TEST_OPERATIONS - 1u]);
    }
}

// signed 24-bit inputs in edge cases: random, zero, -1, the max negative, the max positive, one
unsigned int coherence_input(unsigned int pattern)
{
    const unsigned int mask = (1u << COHERENCE_TEST_INPUT_BITS) - 1u;
    const unsigned int type = pattern % 8u;
    if (type == 1u)
    {
        return 0u;
    }
    if (type == 2u)
    {
        return mask;
    }
    if (type == 3u)
    {
        return 1u << (COHERENCE_TEST_INPUT_BITS - 1u);
    }
    if (type == 4u)
    {
        return mask >> 1u;
    }
    if (type == 5u)
    {
        return 1u;
    }
    return coherence_random() & mask;
}

long long coherence_signed_input(unsigned int raw)
{
    const unsigned int top = 1u << (COHERENCE_TEST_INPUT_BITS - 1u);
    return ((raw & top) != 0u) ? ((long long)raw - (long long)(1u << COHERENCE_TEST_INPUT_BITS)) : (long long)raw;
}

void coherence_programs(CoherenceResults *results)
{
    const unsigned int lanes = COHERENCE_TEST_LANES;
    unsigned int *const atoms =
        (unsigned int *)platform_cell_cleared((embed_word)lanes * COHERENCE_TEST_INPUTS, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    CoherenceProgram *const program = (CoherenceProgram *)platform_cell_cleared(
        1u, EMBED_SIZEOF(CoherenceProgram), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((atoms == EMBED_NULL) || (program == EMBED_NULL))
    {
        coherence_check(results, 0, "the coherence lanes are allocated");
        platform_cell_released(atoms, platform_place_g_program_owner);
        platform_cell_released(program, platform_place_g_program_owner);
        return;
    }
    unsigned int loaded_all = 1u;
    unsigned int words_all = 1u;
    unsigned long long agreements = 0ULL;
    unsigned long long comparisons = 0ULL;
    unsigned int widest = 0u;
    for (unsigned int drawn = 0u; drawn < COHERENCE_TEST_PROGRAMS; drawn += 1u)
    {
        CoherenceOperation operations[COHERENCE_TEST_OPERATIONS];
        coherence_draw(operations, 0);
        coherence_build(operations, program);
        CoherenceLoaded loaded;
        if (coherence_load(program, COHERENCE_TEST_INPUTS, &loaded) == 0)
        {
            loaded_all = 0u;
            continue;
        }
        for (unsigned int step = 0u; step < program->count; step += 1u)
        {
            widest = (loaded.key.term[step].bits > widest) ? loaded.key.term[step].bits : widest;
        }
        for (unsigned int at = 0u; at < lanes * COHERENCE_TEST_INPUTS; at += 1u)
        {
            atoms[at] = coherence_input(coherence_random());
        }
        const unsigned int out_limbs = loaded.layout.out_limbs;
        unsigned int *const host_out =
            (unsigned int *)platform_cell_cleared((embed_word)lanes * out_limbs, EMBED_SIZEOF(unsigned int),
                                                  platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        unsigned int *const device_out =
            (unsigned int *)platform_cell_cleared((embed_word)lanes * out_limbs, EMBED_SIZEOF(unsigned int),
                                                  platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        int host_ran = 0;
        int device_ran = 0;
        if ((host_out != EMBED_NULL) && (device_out != EMBED_NULL))
        {
            coherence_run(&loaded, atoms, lanes, host_out, device_out, &host_ran, &device_ran);
        }
        words_all = words_all && host_ran && device_ran &&
                    (EMBED_CALL(memor.cmp, MemoriaCfg, .src = host_out, .other = device_out,
                                .bytes = (embed_word)lanes * out_limbs * EMBED_SIZEOF(unsigned int)) == 0);
        for (unsigned int lane = 0u; host_ran && (lane < lanes); lane += 1u)
        {
            // the third reckoning: native 64-bit two's complement, itself a projection of the same 2-adic run
            unsigned long long native[COHERENCE_TEST_INPUTS + COHERENCE_TEST_OPERATIONS];
            for (unsigned int input = 0u; input < COHERENCE_TEST_INPUTS; input += 1u)
            {
                // a signed input's two's complement word: the cast preserves its bits
                native[input] = (unsigned long long)coherence_signed_input(atoms[lane * COHERENCE_TEST_INPUTS + input]);
            }
            for (unsigned int at = 0u; at < COHERENCE_TEST_OPERATIONS; at += 1u)
            {
                native[COHERENCE_TEST_INPUTS + at] = coherence_native(
                    operations[at].operation, native[operations[at].left], native[operations[at].right]);
            }
            const unsigned long long result = native[COHERENCE_TEST_INPUTS + COHERENCE_TEST_OPERATIONS - 1u];
            const unsigned int *const record = &device_out[(embed_word)lane * out_limbs];
            for (unsigned int width = 0u; width < COHERENCE_TEST_WIDTHS; width += 1u)
            {
                const long long expected = coherence_reduce(result, s_coherence_widths[width]);
                const long long projected =
                    coherence_take(record, &loaded.layout.step_table[program->outputs[2u * width]]);
                const long long stepped =
                    coherence_take(record, &loaded.layout.step_table[program->outputs[(2u * width) + 1u]]);
                comparisons += 1ULL;
                agreements += ((projected == expected) && (stepped == expected)) ? 1ULL : 0ULL;
            }
        }
        platform_cell_released(host_out, platform_place_g_program_owner);
        platform_cell_released(device_out, platform_place_g_program_owner);
        coherence_free(&loaded);
    }
    mmgr_line_put(&results->line, "  coherence: ");
    mmgr_line_decimal(&results->line, COHERENCE_TEST_PROGRAMS, 1u);
    mmgr_line_put(&results->line, " random programs of ");
    mmgr_line_decimal(&results->line, COHERENCE_TEST_OPERATIONS, 1u);
    mmgr_line_put(&results->line, " operations, widest exact register ");
    mmgr_line_decimal(&results->line, widest, 1u);
    mmgr_line_put(&results->line, " bits; ");
    mmgr_line_decimal(&results->line, agreements, 1u);
    mmgr_line_put(&results->line, " of ");
    mmgr_line_decimal(&results->line, comparisons, 1u);
    mmgr_line_put(&results->line, " lane-widths agree three ways\n");
    coherence_check(results, loaded_all, "every random program encodes, arranges and loads");
    coherence_check(results, words_all, "every program's device records equal the host's word for word");
    coherence_check(results, (comparisons != 0ULL) && (agreements == comparisons),
                    "wrapping the exact run, running wrapped at every step and native 64-bit two's complement agree at "
                    "every width on every lane");
    platform_cell_released(atoms, platform_place_g_program_owner);
    platform_cell_released(program, platform_place_g_program_owner);
}

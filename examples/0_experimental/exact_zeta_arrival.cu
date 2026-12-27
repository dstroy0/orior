// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: EXP-x-024
//
// The waves m^(-1/2) e^(-i t ln m) at the boundaries t = 2pi n^2, on the device. Every wave is a lane. The program
// runs on the record machine, as one job on the tessera daemon of the device.
//
//   Usage:  exact_zeta_arrival <input> <output>
//
// At t = 2pi n^2, wave m is at u = e^(-2pi i n^2 ln m). In n, its phase has the constant second difference 4pi ln m.
// Thus a lane steps from one boundary to the next by its relation alone: u <- u r and r <- r q. Here
// r = e^(-2pi i (2n + 1) ln m) and q = e^(-4pi i ln m). Each product divides by the scale S = 2^62 and wraps to 64
// bits.
//
// The reading of a boundary is m^(-1/2) u where m < n, and 0 otherwise. The device takes the exact sum across lanes
// with cycle_record_sum: V_n = sum over m < n of m^(-1/2) e^(-2pi i n^2 ln m). A sweep covers B boundaries. The
// state of a sweep is the last u and r. The next sweep reads that state as its first member, where the sweep wrote it.
//
// The input is little-endian 64-bit integers, from exact_zeta/exact_zeta_arrival.c. First come M, n0, sweeps, B, K
// and G. Then each lane from 1 to M gives u, r and q, and m^(-1/2). Each of u, r and q gives its real part, then its
// imaginary part. Every value is times S, in two's complement.
//
// The lanes are M / G runs of G, and the device sums them run by run. The m of a lane is its place in its run, 1 to
// G. The host also runs K lanes of the first sweep, on the exact integer library.
//
// The output starts with the line "sum_limbs L". Then each boundary has one line: "n", then the sum of each run, as
// its real part and its imaginary part. Each part is L hex limbs, least significant first, in two's complement, times
// S. Then comes "host 1" where the records of the host for the first sweep equal those of the device over K lanes.
// Else it is "host 0". The last line is "steps P out_limbs O compiled C".

#include "../../includes/base/error_frame/error_note.h"
#include "../../includes/platform/platform.h"
#include "../../src/cu/engine/analysis/cycle/cycle.h"
#include "../../src/cu/engine/analysis/key_schedule/key_schedule.h"
#include "../../src/cu/engine/analysis/keymath/keymath.h"
#include "memoria_operor/memoria_operor.h"
#include "sim.h"
#include "verba_scribo/verba_linea.h"

#include "../../includes/platform/platform_device.h"

#define ARRIVAL_SCALE_BITS 62u
#define ARRIVAL_WIDTH 64u
#define ARRIVAL_SUM_LIMBS 4u
#define ARRIVAL_CONSTANT_LIMBS 8u
#define ARRIVAL_SHARED_LIMBS 2u

// The program's steps and its outputs, each in one cell of the persistent tier at the count its build fixes, `count`
// and `output_count` of them; `full` 1 where a step or an output passed its room
typedef struct
{
    EngineRecordStep *steps;
    unsigned int count;
    unsigned int room;
    unsigned int *outputs;
    unsigned int output_count;
    unsigned int output_room;
    int full;
} ArrivalProgram;

// the program of B boundaries taken: 11 steps before the boundaries and 32 for each, 2 outputs for each and 4 after
// them. 1, or 0 where the pool cannot meet a cell
static int arrival_program_taken(ArrivalProgram *program, unsigned int floors)
{
    program->count = 0u;
    program->output_count = 0u;
    program->full = 0;
    program->room = 11u + (32u * floors);
    program->output_room = (2u * floors) + 4u;
    // The program lasts past this call until arrival_program_released. No call below the caller holds that life: the
    // persistent tier
    program->steps =
        (EngineRecordStep *)platform_cell_taken((unsigned long long)program->room * EMBED_SIZEOF(EngineRecordStep),
                                                platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    program->outputs =
        (unsigned int *)platform_cell_taken((unsigned long long)program->output_room * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    return (program->steps != EMBED_NULL) && (program->outputs != EMBED_NULL);
}

static void arrival_program_released(ArrivalProgram *program)
{
    platform_cell_released(program->steps, platform_place_g_program_owner);
    platform_cell_released(program->outputs, platform_place_g_program_owner);
}

static unsigned int arrival_step(ArrivalProgram *program, EngineRecordOperation operation, unsigned int left,
                                 unsigned int right, unsigned int member)
{
    if (program->count >= program->room)
    {
        program->full = 1;
        return 0u;
    }
    program->steps[program->count] = EngineRecordStep{operation, left, right, member};
    program->count += 1u;
    return program->count - 1u;
}

// `step` put at the end of the program's outputs
static void arrival_output(ArrivalProgram *program, unsigned int step)
{
    if (program->output_count >= program->output_room)
    {
        program->full = 1;
        return;
    }
    program->outputs[program->output_count] = step;
    program->output_count += 1u;
}

// a cell of `count` elements of `size` bytes, cleared, on the temporary tier, EMBED_NULL where the pool cannot meet it
static void *arrival_cleared(unsigned long long count, unsigned long long size)
{
    return platform_cell_cleared((count != 0ULL) ? count : 1ULL, size, platform_place_g_program_owner,
                                 PLATFORM_TIER_TEMPORARY);
}

// (re, im) times (c_re + i c_im), each product divided by S and wrapped to 64 bits
static void arrival_turn(ArrivalProgram *program, unsigned int *re, unsigned int *im, unsigned int c_re,
                         unsigned int c_im, unsigned int scale)
{
    const unsigned int one = arrival_step(program, ENGINE_RECORD_PRODUCT, *re, c_re, 0u);
    const unsigned int two = arrival_step(program, ENGINE_RECORD_PRODUCT, *im, c_im, 0u);
    const unsigned int three = arrival_step(program, ENGINE_RECORD_PRODUCT, *re, c_im, 0u);
    const unsigned int four = arrival_step(program, ENGINE_RECORD_PRODUCT, *im, c_re, 0u);
    const unsigned int real = arrival_step(program, ENGINE_RECORD_DIFFERENCE, one, two, 0u);
    const unsigned int imaginary = arrival_step(program, ENGINE_RECORD_SUM, three, four, 0u);
    const unsigned int real_scaled = arrival_step(program, ENGINE_RECORD_QUOTIENT, real, scale, 0u);
    const unsigned int imaginary_scaled = arrival_step(program, ENGINE_RECORD_QUOTIENT, imaginary, scale, 0u);
    *re = arrival_step(program, ENGINE_RECORD_WRAP, real_scaled, ARRIVAL_WIDTH, 0u);
    *im = arrival_step(program, ENGINE_RECORD_WRAP, imaginary_scaled, ARRIVAL_WIDTH, 0u);
}

// B boundaries. Fields 0 to 3 are the state, u and r, in member 0. Fields 4 to 7 are q, m^(-1/2) and m, in member 1.
// Field 8 is n0, in member 2. The reading of boundary j is outputs[2j] and outputs[2j + 1]. The last u and r are
// outputs[2B] and on.
static void arrival_build(ArrivalProgram *program, unsigned int floors)
{
    unsigned int u_re = arrival_step(program, ENGINE_RECORD_FIELD_SIGNED, 0u, 0u, 0u);
    unsigned int u_im = arrival_step(program, ENGINE_RECORD_FIELD_SIGNED, 1u, 0u, 0u);
    unsigned int r_re = arrival_step(program, ENGINE_RECORD_FIELD_SIGNED, 2u, 0u, 0u);
    unsigned int r_im = arrival_step(program, ENGINE_RECORD_FIELD_SIGNED, 3u, 0u, 0u);
    const unsigned int q_re = arrival_step(program, ENGINE_RECORD_FIELD_SIGNED, 4u, 0u, 1u);
    const unsigned int q_im = arrival_step(program, ENGINE_RECORD_FIELD_SIGNED, 5u, 0u, 1u);
    const unsigned int amplitude = arrival_step(program, ENGINE_RECORD_FIELD_SIGNED, 6u, 0u, 1u);
    const unsigned int m = arrival_step(program, ENGINE_RECORD_FIELD, 7u, 0u, 1u);
    const unsigned int n0 = arrival_step(program, ENGINE_RECORD_FIELD, 8u, 0u, 2u);
    // S = 2^62 = 0 + 2^32 * 2^30
    const unsigned int scale = arrival_step(program, ENGINE_RECORD_CONSTANT, 0u, 1u << 30u, 0u);
    const unsigned int two = arrival_step(program, ENGINE_RECORD_CONSTANT, 2u, 0u, 0u);
    for (unsigned int j = 0u; j < floors; j += 1u)
    {
        const unsigned int offset = arrival_step(program, ENGINE_RECORD_CONSTANT, j, 0u, 0u);
        const unsigned int n = arrival_step(program, ENGINE_RECORD_SUM, n0, offset, 0u);
        const unsigned int order = arrival_step(program, ENGINE_RECORD_COMPARE, n, m, 0u);
        const unsigned int size = arrival_step(program, ENGINE_RECORD_ABSOLUTE, order, 0u, 0u);
        const unsigned int doubled = arrival_step(program, ENGINE_RECORD_SUM, order, size, 0u);
        const unsigned int below = arrival_step(program, ENGINE_RECORD_QUOTIENT, doubled, two, 0u);
        const unsigned int weighted_re = arrival_step(program, ENGINE_RECORD_PRODUCT, amplitude, u_re, 0u);
        const unsigned int weighted_im = arrival_step(program, ENGINE_RECORD_PRODUCT, amplitude, u_im, 0u);
        const unsigned int scaled_re = arrival_step(program, ENGINE_RECORD_QUOTIENT, weighted_re, scale, 0u);
        const unsigned int scaled_im = arrival_step(program, ENGINE_RECORD_QUOTIENT, weighted_im, scale, 0u);
        arrival_output(program, arrival_step(program, ENGINE_RECORD_PRODUCT, scaled_re, below, 0u));
        arrival_output(program, arrival_step(program, ENGINE_RECORD_PRODUCT, scaled_im, below, 0u));
        arrival_turn(program, &u_re, &u_im, r_re, r_im, scale);
        arrival_turn(program, &r_re, &r_im, q_re, q_im, scale);
    }
    arrival_output(program, u_re);
    arrival_output(program, u_im);
    arrival_output(program, r_re);
    arrival_output(program, r_im);
}

// `bits` of a two's complement value positioned into a record at `offset`
static void arrival_put(unsigned int *record, unsigned int offset, unsigned int bits, long long value)
{
    for (unsigned int bit = 0u; bit < bits; bit += 1u)
    {
        const unsigned int to = offset + bit;
        const unsigned int bit_value = (bit < 64u) ? (unsigned int)(((unsigned long long)value >> bit) & 1ULL)
                                                   : (unsigned int)((value < 0) ? 1u : 0u);
        record[to / 32u] = (record[to / 32u] & ~(1u << (to % 32u))) | (bit_value << (to % 32u));
    }
}

typedef struct
{
    EngineRecordKey key;
    EngineRecordLayout layout;
} ArrivalLaid;

// the program imprinted and arranged with the state fields at the given offsets and widths, member 0 `in_limbs` wide
static int arrival_position(ArrivalProgram *program, const unsigned int state_bits[4],
                            const unsigned int state_offset[4], unsigned int state_limbs, ArrivalLaid *positioned,
                            EngineError *error)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = positioned, .bytes = EMBED_SIZEOF(*positioned), .val = 0);
    unsigned int field_bits[9];
    unsigned int field_offset[9];
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        field_bits[at] = state_bits[at];
        field_offset[at] = state_offset[at];
    }
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        field_bits[4u + at] = 64u;
        field_offset[4u + at] = 64u * at;
    }
    field_bits[8] = 64u;
    field_offset[8] = 0u;
    const KeymathRecordRequest encode = {
        program->steps,   program->count, field_bits, 9u, 3u, program->outputs, program->output_count, EMBED_NULL, 0u,
        &positioned->key, error};
    if (keymath_record_encode(&encode) == KEYMATH_ERROR)
    {
        return 0;
    }
    unsigned int in_limbs[ENGINE_RECORD_MEMBERS_MAX] = {state_limbs, ARRIVAL_CONSTANT_LIMBS, ARRIVAL_SHARED_LIMBS};
    const KeyScheduleRecordRequest position = {&positioned->key,    field_offset, 9u, in_limbs, 1,
                                               &positioned->layout, error};
    if (key_schedule_record_layout(&position) == KEY_SCHEDULE_ERROR)
    {
        keymath_record_release(&positioned->key);
        return 0;
    }
    return 1;
}

static void arrival_unlay(ArrivalLaid *positioned)
{
    key_schedule_record_release(&positioned->layout);
    keymath_record_release(&positioned->key);
}

int program_main(int count, char **arguments)
{
    SimResults job;
    char job_capacity[SIM_LINE_CAPACITY];
    sim_open(&job, job_capacity);
    if (count != 3)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  usage: exact_zeta_arrival <input> <output>");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    PlatformFile *in = platform_file_open(arguments[1], "rb");
    long long header[6] = {0, 0, 0, 0, 0, 0};
    int read = (in != EMBED_NULL) && (platform_file_read_items(header, EMBED_SIZEOF(long long), 6u, in) == 6u) &&
               (header[0] > 0) && (header[2] > 0) && (header[3] > 0) && (header[4] > 0) && (header[4] <= header[0]) &&
               (header[5] > 0) && (header[0] % header[5] == 0);
    const unsigned long long lanes = read ? (unsigned long long)header[0] : 0ULL;
    const unsigned long long first = read ? (unsigned long long)header[1] : 0ULL;
    const unsigned int sweeps = read ? (unsigned int)header[2] : 0u;
    const unsigned int floors = read ? (unsigned int)header[3] : 0u;
    const unsigned long long checked = read ? (unsigned long long)header[4] : 0ULL;
    const unsigned long long group = read ? (unsigned long long)header[5] : 1ULL;
    // the seeds, a cell of the persistent tier: the program reads its input once and keeps it to its end
    const unsigned long long seed_count = read ? (lanes * 7ULL) : 0ULL;
    long long *const seeds =
        (long long *)platform_cell_taken(((seed_count != 0ULL) ? seed_count : 1ULL) * EMBED_SIZEOF(long long),
                                         platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    read = read && (seeds != EMBED_NULL) &&
           (platform_file_read_items(seeds, EMBED_SIZEOF(long long), (embed_word)seed_count, in) == seed_count);
    if (in != EMBED_NULL)
    {
        platform_file_close(in);
    }
    if (!read)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  exact_zeta_arrival: ");
            mmgr_line_put(&engine_note.line, arguments[1]);
            mmgr_line_put(&engine_note.line, " is not an input this program reads");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }

    // arranged twice: once to learn where the state lands in the output, then with the state read from there
    ArrivalProgram program;
    const int built = arrival_program_taken(&program, floors);
    if (built)
    {
        arrival_build(&program, floors);
    }
    const unsigned int *const outputs = program.outputs;
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const unsigned int guess_bits[4] = {65u, 65u, 65u, 65u};
    const unsigned int guess_offset[4] = {0u, 65u, 130u, 195u};
    ArrivalLaid probe;
    ArrivalLaid positioned;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &positioned, .bytes = EMBED_SIZEOF(positioned), .val = 0);
    int ok = built && !program.full && arrival_position(&program, guess_bits, guess_offset, 9u, &probe, &error);
    sim_check(&job, ok, "keymath imprints the arrival program and the scheduler positions it out");
    unsigned int state_bits[4] = {0u, 0u, 0u, 0u};
    unsigned int state_offset[4] = {0u, 0u, 0u, 0u};
    unsigned int out_limbs = 0u;
    if (ok)
    {
        for (unsigned int at = 0u; at < 4u; at += 1u)
        {
            const DeviceRecordStep *const step = &probe.layout.step_table[outputs[2u * floors + at]];
            state_bits[at] = step->out_bits;
            state_offset[at] = step->out_offset;
        }
        out_limbs = probe.layout.out_limbs;
        arrival_unlay(&probe);
    }
    ok = ok && arrival_position(&program, state_bits, state_offset, out_limbs, &positioned, &error);
    for (unsigned int at = 0u; ok && (at < 4u); at += 1u)
    {
        const DeviceRecordStep *const step = &positioned.layout.step_table[outputs[2u * floors + at]];
        ok = (step->out_bits == state_bits[at]) && (step->out_offset == state_offset[at]) &&
             (positioned.layout.out_limbs == out_limbs);
    }
    sim_check(&job, ok, "the state lands where the next sweep reads it");

    const unsigned long long declared =
        (2ULL * lanes * out_limbs + lanes * ARRIVAL_CONSTANT_LIMBS) * EMBED_SIZEOF(unsigned int) + (64ULL << 20u);
    ok = ok && sim_job_submit(&job, "exact_zeta_arrival", count, arguments, declared);
    CycleRecord *record = EMBED_NULL;
    ok = ok && (cycle_record_load(&positioned.layout, &record, &error) != CYCLE_ERROR);
    sim_check(&job, ok, "the arrival program loads onto the device");

    // the first sweep's state in the output's own layout, and every lane's constants
    // and the sums of a boundary, both its parts, and the port check's records, cells of the temporary tier at their
    // counts, each 0 before it fills, that the run gives back as it ends
    const unsigned long long state_count = ok ? (lanes * out_limbs) : 0ULL;
    const unsigned long long constant_count = ok ? (lanes * ARRIVAL_CONSTANT_LIMBS) : 0ULL;
    const unsigned long long sum_count = (lanes / group) * ARRIVAL_SUM_LIMBS;
    unsigned int *const state = (unsigned int *)arrival_cleared(state_count, EMBED_SIZEOF(unsigned int));
    unsigned int *const constants = (unsigned int *)arrival_cleared(constant_count, EMBED_SIZEOF(unsigned int));
    unsigned int *const sums = (unsigned int *)arrival_cleared(sum_count, EMBED_SIZEOF(unsigned int));
    unsigned int *const parts = (unsigned int *)arrival_cleared(2ULL * sum_count, EMBED_SIZEOF(unsigned int));
    unsigned int *const host_out = (unsigned int *)arrival_cleared(checked * out_limbs, EMBED_SIZEOF(unsigned int));
    unsigned int *const device_out = (unsigned int *)arrival_cleared(checked * out_limbs, EMBED_SIZEOF(unsigned int));
    ok = ok && (state != EMBED_NULL) && (constants != EMBED_NULL) && (sums != EMBED_NULL) && (parts != EMBED_NULL) &&
         (host_out != EMBED_NULL) && (device_out != EMBED_NULL);
    for (unsigned long long lane = 0ULL; ok && (lane < lanes); lane += 1ULL)
    {
        const long long *const seed = &seeds[(embed_word)(lane * 7ULL)];
        unsigned int *const here = &state[(embed_word)(lane * out_limbs)];
        for (unsigned int at = 0u; at < 4u; at += 1u)
        {
            arrival_put(here, state_offset[at], state_bits[at], seed[at]);
        }
        unsigned int *const fixed = &constants[(embed_word)(lane * ARRIVAL_CONSTANT_LIMBS)];
        arrival_put(fixed, 0u, 64u, seed[4]);
        arrival_put(fixed, 64u, 64u, seed[5]);
        arrival_put(fixed, 128u, 64u, seed[6]);
        arrival_put(fixed, 192u, 64u, (long long)(lane % group + 1ULL));
    }
    unsigned int *device_state[2] = {EMBED_NULL, EMBED_NULL};
    unsigned int *device_constants = EMBED_NULL;
    unsigned int *device_shared = EMBED_NULL;
    const embed_word state_bytes = (embed_word)state_count * EMBED_SIZEOF(unsigned int);
    ok = ok &&
         (platform_device_room_taken(state_bytes, platform_place_g_program_owner, 1, (void **)&device_state[0])) &&
         (platform_device_room_taken(state_bytes, platform_place_g_program_owner, 1, (void **)&device_state[1])) &&
         (platform_device_room_taken(constant_count * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, 1,
                                     (void **)&device_constants)) &&
         (platform_device_room_taken(ARRIVAL_SHARED_LIMBS * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner,
                                     1, (void **)&device_shared)) &&
         (platform_device_crossed_into(device_state[0], state, state_bytes)) &&
         (platform_device_crossed_into(device_constants, constants, constant_count * EMBED_SIZEOF(unsigned int)));
    sim_check(&job, ok, "the seeds and the constants are stored on the device");

    PlatformFile *out = ok ? platform_file_open(arguments[2], "w") : EMBED_NULL;
    ok = ok && (out != EMBED_NULL);
    if (ok)
    {
        mmgr_line_put(platform_file_line(out), "sum_limbs ");
        mmgr_line_decimal(platform_file_line(out), ARRIVAL_SUM_LIMBS, 1u);
        mmgr_line_put(platform_file_line(out), "\n");
    }
    int same = 0;
    for (unsigned int sweep = 0u; ok && (sweep < sweeps); sweep += 1u)
    {
        unsigned int shared[ARRIVAL_SHARED_LIMBS] = {0u, 0u};
        const unsigned long long n0 = first + (unsigned long long)sweep * floors;
        arrival_put(shared, 0u, 64u, (long long)n0);
        ok = platform_device_crossed_into(device_shared, shared, EMBED_SIZEOF(shared));
        unsigned int *const from = device_state[sweep % 2u];
        unsigned int *const to = device_state[(sweep + 1u) % 2u];
        const CycleRecordRunRequest run = {
            record, {from, device_constants, device_shared}, {lanes, lanes, 1ULL}, EMBED_NULL, lanes, to, &error};
        ok = ok && (cycle_record_run(&run) == (long)lanes);
        if (ok && (sweep == 0u))
        {
            // the port check: the same program on the host, from the exact integer library, over the first K lanes
            const CycleRecordHostRequest host = {&positioned.layout,
                                                 {state, constants, shared},
                                                 {checked, checked, 1ULL},
                                                 EMBED_NULL,
                                                 checked,
                                                 host_out,
                                                 &error};
            same = (cycle_record_run_host(&host) == (long)checked) &&
                   (platform_device_crossed_out(device_out, to, checked * out_limbs * EMBED_SIZEOF(unsigned int))) &&
                   (EMBED_CALL(memor.cmp, MemoriaCfg, .src = host_out, .other = device_out,
                               .bytes = checked * out_limbs * EMBED_SIZEOF(unsigned int)) == 0);
        }
        for (unsigned int j = 0u; ok && (j < floors); j += 1u)
        {
            {
                mmgr_line_decimal(platform_file_line(out), n0 + j, 1u);
            }
            EMBED_CALL(memor.set, MemoriaCfg, .dst = parts,
                       .bytes = (embed_word)(2ULL * sum_count * EMBED_SIZEOF(unsigned int)), .val = 0);
            for (unsigned int part = 0u; ok && (part < 2u); part += 1u)
            {
                const DeviceRecordStep *const step = &positioned.layout.step_table[outputs[2u * j + part]];
                const CycleRecordSumRequest sum = {
                    to, lanes, group, out_limbs, step->out_offset, step->out_bits, ARRIVAL_SUM_LIMBS, sums, &error};
                ok = cycle_record_sum(&sum) != CYCLE_ERROR;
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &parts[part * sum_count], .src = sums,
                           .bytes = (embed_word)(sum_count * EMBED_SIZEOF(unsigned int)));
            }
            for (unsigned long long run = 0ULL; ok && (run < lanes / group); run += 1ULL)
            {
                for (unsigned int part = 0u; part < 2u; part += 1u)
                {
                    for (unsigned int limb = 0u; limb < ARRIVAL_SUM_LIMBS; limb += 1u)
                    {
                        mmgr_line_put(platform_file_line(out), " ");
                        mmgr_line_hex(platform_file_line(out), parts[part * sum_count + run * ARRIVAL_SUM_LIMBS + limb],
                                      1u);
                    }
                }
            }
            {
                mmgr_line_put(platform_file_line(out), "\n");
            }
        }
    }
    sim_check(&job, ok, "every sweep runs on the device and every boundary is summed across its lanes");
    sim_check(&job, same, "the host's records of the first sweep equal the device's word for word");
    if (out != EMBED_NULL)
    {
        {
            mmgr_line_put(platform_file_line(out), "host ");
            mmgr_line_decimal_signed(platform_file_line(out), same);
            mmgr_line_put(platform_file_line(out), "\nsteps ");
            mmgr_line_decimal(platform_file_line(out), positioned.layout.steps, 1u);
            mmgr_line_put(platform_file_line(out), " out_limbs ");
            mmgr_line_decimal(platform_file_line(out), out_limbs, 1u);
            mmgr_line_put(platform_file_line(out), " compiled ");
            mmgr_line_decimal_signed(platform_file_line(out),
                                     (record != EMBED_NULL) ? cycle_record_compiled(record) : 0);
            mmgr_line_put(platform_file_line(out), "\n");
        }
        platform_file_close(out);
    }
    platform_device_given(device_state[0], platform_place_g_program_owner);
    platform_device_given(device_state[1], platform_place_g_program_owner);
    platform_device_given(device_constants, platform_place_g_program_owner);
    platform_device_given(device_shared, platform_place_g_program_owner);
    if (record != EMBED_NULL)
    {
        cycle_record_release(record);
    }
    arrival_unlay(&positioned);
    void *const cells[7] = {state, constants, sums, parts, host_out, device_out, seeds};
    for (unsigned int each = 0u; each < 7u; each += 1u)
    {
        platform_cell_released(cells[each], platform_place_g_program_owner);
    }
    arrival_program_released(&program);
    return sim_close(&job, "exact_zeta_arrival");
}

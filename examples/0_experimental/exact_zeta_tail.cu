// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: EXP-x-023
//
// The tail coefficient C of Euler-Maclaurin at every point of a pass, on the device. Each point is a lane. The
// program runs on the record machine, as one job on the tessera daemon of the device.
//
//   Usage:  exact_zeta_tail <input> <output>
//
// C = N / (s - 1) + 1/2 + sum over k from 1 to N of B_2k / (2k)! s (s + 1) ... (s + 2k - 2) N^(1 - 2k), with
// s = 1/2 + it, at the fixed scale S that the input names. The program carries the sum as tau_1 = s / 12N and
// tau_k = tau_(k-1) (s + 2k - 3)(s + 2k - 2) rho_k, rho_k = B_2k (2k - 2)! / (B_(2k-2) (2k)! N^2). Every term
// sits near the scale. B_2k / (2k)! alone falls under it, and the product that rises with k alone outgrows it.
//
// After its quotient, each tau wraps to W bits. The writer of the input derives W from a bound on every tau. A
// quotient rounds toward zero.
//
// The input comes from exact_zeta/exact_zeta_riemann_siegel.c. It starts with the line "N W" and the line
// "fields F". F lines follow, each the bits and the offset of a field. Then come the line "in_limbs L0 L1" and the
// line "points P".
//
// P lines of L0 hex limbs follow, each the record of a point: field 0, t S, signed. One line of L1 hex limbs ends
// the input, the shared record. Its field 1 is S, field 2 is S / 2, and fields 3 on are rho_k S for k from 2 to N,
// signed. Limbs come least significant first.
//
// The output starts with the line "out_limbs L" and the line "outputs re_offset re_bits im_offset im_bits". P lines
// of L hex limbs follow, the records of the device. The last line is "host 1" where the same program on the host
// gives the records of the device word for word, else "host 0". The host runs it on the exact integer library.

#include "../../includes/base/error_frame/error_note.h"
#include "../../includes/base/exact_types/integers/exact_integer.h"
#include "../../includes/platform/platform.h"
#include "../../src/cu/engine/analysis/cycle/cycle.h"
#include "../../src/cu/engine/analysis/key_schedule/key_schedule.h"
#include "../../src/cu/engine/analysis/keymath/keymath.h"
#include "memoria_operor/memoria_operor.h"
#include "sim.h"
#include "verba_scribo/verba_linea.h"

#include "../../includes/platform/platform_device.h"

// the program's steps in one cell of the persistent tier at the count its build fixes, `count` of them; `full` 1 where
// a step passed the room
typedef struct
{
    EngineRecordStep *steps;
    unsigned int count;
    unsigned int room;
    int full;
} TailProgram;

// the steps the build of N terms takes: 6 before the terms, 35 for each term past the first, and 13 after them
static unsigned int tail_steps(unsigned int terms)
{
    return 19u + (35u * (terms - 1u));
}

static unsigned int tail_step(TailProgram *program, EngineRecordOperation operation, unsigned int left,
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

// a cell of `count` words, on the temporary tier where `ephemeral` is 1, EMBED_NULL where the pool cannot meet it
static unsigned int *tail_words_taken(unsigned long long count, int ephemeral)
{
    return (unsigned int *)platform_cell_taken(((count != 0ULL) ? count : 1ULL) * EMBED_SIZEOF(unsigned int),
                                               platform_place_g_program_owner, ephemeral);
}

// (re, im) times (c + i t), each product divided by S and wrapped to W bits
static void tail_turn(TailProgram *program, unsigned int *re, unsigned int *im, unsigned int c, unsigned int t,
                      unsigned int s, unsigned int width)
{
    const unsigned int one = tail_step(program, ENGINE_RECORD_PRODUCT, *re, c, 0u);
    const unsigned int two = tail_step(program, ENGINE_RECORD_PRODUCT, *im, t, 0u);
    const unsigned int three = tail_step(program, ENGINE_RECORD_PRODUCT, *re, t, 0u);
    const unsigned int four = tail_step(program, ENGINE_RECORD_PRODUCT, *im, c, 0u);
    const unsigned int real = tail_step(program, ENGINE_RECORD_DIFFERENCE, one, two, 0u);
    const unsigned int imaginary = tail_step(program, ENGINE_RECORD_SUM, three, four, 0u);
    const unsigned int real_scaled = tail_step(program, ENGINE_RECORD_QUOTIENT, real, s, 0u);
    const unsigned int imaginary_scaled = tail_step(program, ENGINE_RECORD_QUOTIENT, imaginary, s, 0u);
    *re = tail_step(program, ENGINE_RECORD_WRAP, real_scaled, width, 0u);
    *im = tail_step(program, ENGINE_RECORD_WRAP, imaginary_scaled, width, 0u);
}

// the program for N terms; outputs[0] and outputs[1] are C's real and imaginary parts
static void tail_build(TailProgram *program, unsigned int terms, unsigned int width, unsigned int outputs[2])
{
    const unsigned int t = tail_step(program, ENGINE_RECORD_FIELD_SIGNED, 0u, 0u, 0u);
    const unsigned int s = tail_step(program, ENGINE_RECORD_FIELD, 1u, 0u, 1u);
    const unsigned int h = tail_step(program, ENGINE_RECORD_FIELD, 2u, 0u, 1u);
    const unsigned int twelve_n = tail_step(program, ENGINE_RECORD_CONSTANT, 12u * terms, 0u, 0u);
    unsigned int re = tail_step(program, ENGINE_RECORD_QUOTIENT, h, twelve_n, 0u);
    unsigned int im = tail_step(program, ENGINE_RECORD_QUOTIENT, t, twelve_n, 0u);
    unsigned int sum_re = re;
    unsigned int sum_im = im;
    for (unsigned int k = 2u; k <= terms; k += 1u)
    {
        for (unsigned int j = 2u * k - 3u; j <= 2u * k - 2u; j += 1u)
        {
            const unsigned int whole = tail_step(program, ENGINE_RECORD_CONSTANT, j, 0u, 0u);
            const unsigned int shift = tail_step(program, ENGINE_RECORD_PRODUCT, whole, s, 0u);
            const unsigned int c = tail_step(program, ENGINE_RECORD_SUM, h, shift, 0u);
            tail_turn(program, &re, &im, c, t, s, width);
        }
        const unsigned int rho = tail_step(program, ENGINE_RECORD_FIELD_SIGNED, 1u + k, 0u, 1u);
        const unsigned int rho_re = tail_step(program, ENGINE_RECORD_PRODUCT, re, rho, 0u);
        const unsigned int rho_im = tail_step(program, ENGINE_RECORD_PRODUCT, im, rho, 0u);
        const unsigned int scaled_re = tail_step(program, ENGINE_RECORD_QUOTIENT, rho_re, s, 0u);
        const unsigned int scaled_im = tail_step(program, ENGINE_RECORD_QUOTIENT, rho_im, s, 0u);
        re = tail_step(program, ENGINE_RECORD_WRAP, scaled_re, width, 0u);
        im = tail_step(program, ENGINE_RECORD_WRAP, scaled_im, width, 0u);
        sum_re = tail_step(program, ENGINE_RECORD_SUM, sum_re, re, 0u);
        sum_im = tail_step(program, ENGINE_RECORD_SUM, sum_im, im, 0u);
    }
    // N / (s - 1) = -N (S/2 + i t S) S^2 / ((S/2)^2 + (t S)^2), at the scale S
    const unsigned int n = tail_step(program, ENGINE_RECORD_CONSTANT, terms, 0u, 0u);
    const unsigned int hh = tail_step(program, ENGINE_RECORD_PRODUCT, h, h, 0u);
    const unsigned int tt = tail_step(program, ENGINE_RECORD_PRODUCT, t, t, 0u);
    const unsigned int size = tail_step(program, ENGINE_RECORD_SUM, hh, tt, 0u);
    const unsigned int ss = tail_step(program, ENGINE_RECORD_PRODUCT, s, s, 0u);
    const unsigned int ss_n = tail_step(program, ENGINE_RECORD_PRODUCT, ss, n, 0u);
    const unsigned int top_re = tail_step(program, ENGINE_RECORD_PRODUCT, h, ss_n, 0u);
    const unsigned int top_im = tail_step(program, ENGINE_RECORD_PRODUCT, t, ss_n, 0u);
    const unsigned int pole_re = tail_step(program, ENGINE_RECORD_QUOTIENT, top_re, size, 0u);
    const unsigned int pole_im = tail_step(program, ENGINE_RECORD_QUOTIENT, top_im, size, 0u);
    const unsigned int half = tail_step(program, ENGINE_RECORD_SUM, sum_re, h, 0u);
    outputs[0] = tail_step(program, ENGINE_RECORD_DIFFERENCE, half, pole_re, 0u);
    outputs[1] = tail_step(program, ENGINE_RECORD_DIFFERENCE, sum_im, pole_im, 0u);
}

static int tail_words(PlatformFile *in, unsigned int *words, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        PlatformFields scanned;
        if (!(platform_fields_file(&scanned, in) && platform_field_hex(&scanned, &words[at], 0u)))
        {
            return 0;
        }
    }
    return 1;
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
            mmgr_line_put(&engine_note.line, "  usage: exact_zeta_tail <input> <output>");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    PlatformFile *in = platform_file_open(arguments[1], "r");
    if (in == EMBED_NULL)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  exact_zeta_tail: ");
            mmgr_line_put(&engine_note.line, arguments[1]);
            mmgr_line_put(&engine_note.line, " does not open");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    unsigned int terms = 0u;
    unsigned int width = 0u;
    unsigned int fields = 0u;
    PlatformFields scanned;
    int read = ((platform_fields_file(&scanned, in) && platform_field_u32(&scanned, &terms) &&
                 platform_field_u32(&scanned, &width) && platform_field_text(&scanned, " fields ") &&
                 platform_field_u32(&scanned, &fields))) &&
               (terms > 0u) && (fields == terms + 2u);
    // the input's fields, its points' records and the shared record, cells of the persistent tier: the program reads
    // its input once and keeps it to its end
    unsigned int *const field_bits = tail_words_taken(fields, PLATFORM_TIER_PERSISTENT);
    unsigned int *const field_offset = tail_words_taken(fields, PLATFORM_TIER_PERSISTENT);
    read = read && (field_bits != EMBED_NULL) && (field_offset != EMBED_NULL);
    for (unsigned int at = 0u; read && (at < fields); at += 1u)
    {
        read = (platform_fields_file(&scanned, in) && platform_field_u32(&scanned, &field_bits[at]) &&
                platform_field_u32(&scanned, &field_offset[at]));
    }
    unsigned int in_limbs[ENGINE_RECORD_MEMBERS_MAX] = {0u, 0u, 0u};
    unsigned long long points = 0ULL;
    read = read &&
           ((platform_fields_file(&scanned, in) && platform_field_text(&scanned, " in_limbs ") &&
             platform_field_u32(&scanned, &in_limbs[0]) && platform_field_u32(&scanned, &in_limbs[1]) &&
             platform_field_text(&scanned, " points ") && platform_field_u64(&scanned, &points))) &&
           (points > 0ULL);
    const unsigned long long point_words = read ? (points * in_limbs[0]) : 0ULL;
    const unsigned long long shared_words = read ? in_limbs[1] : 0ULL;
    unsigned int *const point_records = tail_words_taken(point_words, PLATFORM_TIER_PERSISTENT);
    unsigned int *const shared = tail_words_taken(shared_words, PLATFORM_TIER_PERSISTENT);
    read = read && (point_records != EMBED_NULL) && (shared != EMBED_NULL);
    for (unsigned long long at = 0ULL; read && (at < points); at += 1ULL)
    {
        read = tail_words(in, &point_records[(embed_word)(at * in_limbs[0])], in_limbs[0]);
    }
    read = read && tail_words(in, shared, in_limbs[1]);
    platform_file_close(in);
    if (!read)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  exact_zeta_tail: ");
            mmgr_line_put(&engine_note.line, arguments[1]);
            mmgr_line_put(&engine_note.line, " is not an input this program reads");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }

    TailProgram program = {EMBED_NULL, 0u, tail_steps(terms), 0};
    program.steps =
        (EngineRecordStep *)platform_cell_taken((unsigned long long)program.room * EMBED_SIZEOF(EngineRecordStep),
                                                platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    program.room = (program.steps != EMBED_NULL) ? program.room : 0u;
    unsigned int outputs[2];
    tail_build(&program, terms, width, outputs);
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    EngineRecordKey key;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &key, .bytes = EMBED_SIZEOF(key), .val = 0);
    const KeymathRecordRequest encode = {
        program.steps, program.count, field_bits, fields, 2u, outputs, 2u, EMBED_NULL, 0u, &key, &error};
    int ok = !program.full && (program.steps != EMBED_NULL) && (keymath_record_encode(&encode) != KEYMATH_ERROR);
    sim_check(&job, ok, "keymath imprints the tail program");
    EngineRecordLayout layout;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &layout, .bytes = EMBED_SIZEOF(layout), .val = 0);
    const KeyScheduleRecordRequest position = {&key, field_offset, fields, in_limbs, 1, &layout, &error};
    ok = ok && (key_schedule_record_layout(&position) != KEY_SCHEDULE_ERROR);
    sim_check(&job, ok, "the scheduler positions the tail program out");
    const unsigned int out_limbs = ok ? layout.out_limbs : 0u;
    const unsigned long long declared =
        points * (2ULL * in_limbs[0] + 2ULL + 2ULL * out_limbs) * EMBED_SIZEOF(unsigned int) +
        in_limbs[1] * EMBED_SIZEOF(unsigned int) + layout.steps * EMBED_SIZEOF(DeviceRecordStep);
    ok = ok && sim_job_submit(&job, "exact_zeta_tail", count, arguments, declared);
    CycleRecord *record = EMBED_NULL;
    ok = ok && (cycle_record_load(&layout, &record, &error) != CYCLE_ERROR);
    sim_check(&job, ok, "the tail program loads onto the device");

    // the sweep's index and the device's and the host's records, cells of the temporary tier that the run gives back
    const unsigned long long out_words = points * out_limbs;
    unsigned int *const index = tail_words_taken(points * 2ULL, PLATFORM_TIER_TEMPORARY);
    unsigned int *const device_out = tail_words_taken(out_words, PLATFORM_TIER_TEMPORARY);
    unsigned int *const host_out = tail_words_taken(out_words, PLATFORM_TIER_TEMPORARY);
    ok = ok && (index != EMBED_NULL) && (device_out != EMBED_NULL) && (host_out != EMBED_NULL);
    for (unsigned long long lane = 0ULL; ok && (lane < points); lane += 1ULL)
    {
        index[(embed_word)(2ULL * lane)] = (unsigned int)lane;
        index[(embed_word)(2ULL * lane + 1ULL)] = 0u;
    }
    unsigned int *device_points = EMBED_NULL;
    unsigned int *device_shared = EMBED_NULL;
    unsigned int *device_index = EMBED_NULL;
    unsigned int *device_record = EMBED_NULL;
    ok = ok &&
         (platform_device_room_taken(point_words * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, 1,
                                     (void **)&device_points)) &&
         (platform_device_room_taken(shared_words * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, 1,
                                     (void **)&device_shared)) &&
         (platform_device_room_taken(points * 2ULL * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, 1,
                                     (void **)&device_index)) &&
         (platform_device_room_taken(out_words * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, 1,
                                     (void **)&device_record)) &&
         (platform_device_crossed_into(device_points, point_records, point_words * EMBED_SIZEOF(unsigned int))) &&
         (platform_device_crossed_into(device_shared, shared, shared_words * EMBED_SIZEOF(unsigned int))) &&
         (platform_device_crossed_into(device_index, index, points * 2ULL * EMBED_SIZEOF(unsigned int)));
    if (ok)
    {
        const CycleRecordRunRequest run = {record,
                                           {device_points, device_shared, EMBED_NULL},
                                           {points, 1ULL, 0ULL},
                                           device_index,
                                           points,
                                           device_record,
                                           &error};
        ok = (cycle_record_run(&run) == (long)points) &&
             (platform_device_crossed_out(device_out, device_record, out_words * EMBED_SIZEOF(unsigned int)));
    }
    sim_check(&job, ok, "the tail program sweeps every point on the device");
    const CycleRecordHostRequest host = {
        &layout, {point_records, shared, EMBED_NULL}, {points, 1ULL, 0ULL}, index, points, host_out, &error};
    const int host_ran = ok && (cycle_record_run_host(&host) == (long)points);
    const int same = host_ran && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = host_out, .other = device_out,
                                             .bytes = out_words * EMBED_SIZEOF(unsigned int)) == 0);
    sim_check(&job, same, "the device's records equal the host's word for word");

    PlatformFile *out = ok ? platform_file_open(arguments[2], "w") : EMBED_NULL;
    if (out != EMBED_NULL)
    {
        {
            mmgr_line_put(platform_file_line(out), "out_limbs ");
            mmgr_line_decimal(platform_file_line(out), out_limbs, 1u);
            mmgr_line_put(platform_file_line(out), "\n");
        }
        {
            mmgr_line_put(platform_file_line(out), "outputs ");
            mmgr_line_decimal(platform_file_line(out), layout.step_table[outputs[0]].out_offset, 1u);
            mmgr_line_put(platform_file_line(out), " ");
            mmgr_line_decimal(platform_file_line(out), layout.step_table[outputs[0]].out_bits, 1u);
            mmgr_line_put(platform_file_line(out), " ");
            mmgr_line_decimal(platform_file_line(out), layout.step_table[outputs[1]].out_offset, 1u);
            mmgr_line_put(platform_file_line(out), " ");
            mmgr_line_decimal(platform_file_line(out), layout.step_table[outputs[1]].out_bits, 1u);
            mmgr_line_put(platform_file_line(out), "\n");
        }
        for (unsigned long long lane = 0ULL; lane < points; lane += 1ULL)
        {
            for (unsigned int limb = 0u; limb < out_limbs; limb += 1u)
            {
                if (limb != 0u)
                {
                    mmgr_line_ch(platform_file_line(out), ' ');
                }
                mmgr_line_hex(platform_file_line(out), device_out[(embed_word)(lane * out_limbs + limb)], 1u);
            }
            {
                mmgr_line_put(platform_file_line(out), "\n");
            }
        }
        {
            mmgr_line_put(platform_file_line(out), "host ");
            mmgr_line_decimal_signed(platform_file_line(out), same);
            mmgr_line_put(platform_file_line(out), "\nsteps ");
            mmgr_line_decimal(platform_file_line(out), layout.steps, 1u);
            mmgr_line_put(platform_file_line(out), " file_limbs ");
            mmgr_line_decimal(platform_file_line(out), layout.file_limbs, 1u);
            mmgr_line_put(platform_file_line(out), " compiled ");
            mmgr_line_decimal_signed(platform_file_line(out),
                                     (record != EMBED_NULL) ? cycle_record_compiled(record) : 0);
            mmgr_line_put(platform_file_line(out), "\n");
        }
        platform_file_close(out);
    }
    sim_check(&job, out != EMBED_NULL, "the records are written out");

    platform_device_given(device_points, platform_place_g_program_owner);
    platform_device_given(device_shared, platform_place_g_program_owner);
    platform_device_given(device_index, platform_place_g_program_owner);
    platform_device_given(device_record, platform_place_g_program_owner);
    if (record != EMBED_NULL)
    {
        cycle_record_release(record);
    }
    key_schedule_record_release(&layout);
    keymath_record_release(&key);
    void *const cells[8] = {index,  device_out, host_out,     point_records,
                            shared, field_bits, field_offset, program.steps};
    for (unsigned int each = 0u; each < 8u; each += 1u)
    {
        platform_cell_released(cells[each], platform_place_g_program_owner);
    }
    return sim_close(&job, "exact_zeta_tail");
}

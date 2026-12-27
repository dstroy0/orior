// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: EXP-x-029
//
// Harish-Chandra's spherical function of SL(2, R) / SO(2), the hyperbolic plane the modular surface SL(2, Z)\H is a
// quotient of, by two routes, one lane a point (r, u) of a grid, swept on the device as one program of the record
// machine, one job on the device's tessera daemon.
//
//   Usage:  exact_zeta_spherical <input> <output>
//
// phi_r at distance d is the eigenfunction of the Laplacian with eigenvalue -(1/4 + r^2), radial about a point and
// 1 there. With u = sinh^2(d / 2), phi_r = 2F1(1/2 + i r, 1/2 - i r; 1; -u).
//
// Route one: the series in -u, whose coefficients prod over k < n of ((k + 1/2)^2 + r^2) / (n!)^2 are real and
// positive. Term n + 1 is term n times -u ((n + 1/2)^2 + r^2) / (n + 1)^2, an alternating series for u < 1.
//
// Route two: Pfaff's transformation, phi_r = (1 + u)^(-1/2) exp(-i r ln(1 + u)) 2F1(1/2 + i r, 1/2 + i r; 1; z),
// z = u / (1 + u), whose term n + 1 is term n times z (n + 1/2 + i r)^2 / (n + 1)^2, complex. ln(1 + u) is
// 2 artanh(u / (2 + u)) by Horner's rule; (1 + u)^(-1/2) is Newton's rule y (3 - w y^2) / 2 from 4/5, below the root
// for w <= 25/16; exp(i pi s) is cos(pi s) by Horner's rule in s^2 and sin(pi s) as cos(pi (s - 1/2)).
//
// The two routes are the same function: route two's real part is route one, and its imaginary part is 0.
//
// Lane l is at r = (l / U) r_unit and u = (l mod U) u_unit, U the grid's count of u. Every value is an integer at
// the scale 2^62, and a product taken back to it divides by 2^31 twice, toward zero.
//
// The input, little-endian: 64-bit words lanes, checked, U, A, K, L1, L2, M, then the constants, each a 64-bit word
// count w, w 32-bit limbs of its magnitude least significant first, and a 64-bit sign word: u_unit, r_unit, 1 / pi,
// the A constants 1 / (2k + 1) of artanh and the K constants (-1)^k pi^(2k) / (2k)! of cos, every one at 2^62.
//
// The output: the line "out_limbs L", one line an output "output name offset bits", one line a lane of L hex limbs,
// least significant first, the line "host 1" where the host's records over the first `checked` lanes equal the
// device's word for word, else "host 0", and the line "steps P".

#include "../../includes/base/error_frame/error_note.h"
#include "../../includes/platform/platform.h"
#include "../../src/cu/engine/analysis/cycle/cycle.h"
#include "../../src/cu/engine/analysis/key_schedule/key_schedule.h"
#include "../../src/cu/engine/analysis/keymath/keymath.h"
#include "memoria_operor/memoria_operor.h"
#include "sim.h"
#include "verba_scribo/verba_linea.h"

#include "../../includes/platform/platform_device.h"

// the scale every value is stored at, and the half of it one division takes
#define SPHERICAL_SCALE_BITS 62u
#define SPHERICAL_HALF_BITS 31u
// every value taken back is below 2^95 in size at the scale, the wrap to this width passes it unchanged
#define SPHERICAL_SCALED_BITS 96u
// the lanes, below 2^24
#define SPHERICAL_LANE_BITS 24u

// The program: its steps, `count` of them, and its fields' bits and offsets, `field_count` of them. The first build
// takes no cell and counts them; the second fills the cells of the persistent tier taken at those counts. `full` 1
// where the second build passed a count of the first
typedef struct
{
    EngineRecordStep *steps;
    unsigned int count;
    unsigned int room;
    unsigned int *field_bits;
    unsigned int *field_offset;
    unsigned int field_count;
    unsigned int field_room;
    unsigned int shared_bits;
    int full;
} SphericalProgram;

// the terms a series of the input holds at max, as the input's header bounds them
#define SPHERICAL_TERMS 256u

// the outputs of the program
#define SPHERICAL_OUTPUTS 3u

typedef struct
{
    unsigned int re;
    unsigned int im;
} SphericalComplex;

// a constant of the input: its magnitude's limbs, `limbs` of them in a cell of the persistent tier, its sign and its
// width
typedef struct
{
    unsigned int *magnitude;
    unsigned int limbs;
    long long sign;
    unsigned int bits;
} SphericalConstant;

// the stage: the program, its outputs and their names, the shared record and the records in cells of the temporary
// tier, `shared_count` and `record_count` words
typedef struct
{
    SphericalProgram program;
    unsigned int outputs[SPHERICAL_OUTPUTS];
    const char *names[SPHERICAL_OUTPUTS];
    unsigned int output_count;
    unsigned int *shared;
    unsigned int shared_count;
    EngineRecordKey key;
    EngineRecordLayout layout;
    CycleRecord *record;
    unsigned int *records;
    unsigned long long record_count;
    int same;
} SphericalStage;

static unsigned int spherical_step(SphericalProgram *program, EngineRecordOperation operation, unsigned int left,
                                   unsigned int right)
{
    if (program->steps != EMBED_NULL)
    {
        if (program->count >= program->room)
        {
            program->full = 1;
            return 0u;
        }
        program->steps[program->count] = EngineRecordStep{operation, left, right, 0u};
    }
    program->count += 1u;
    return program->count - 1u;
}

// the output `step` of the name `name` put at the end of the stage's outputs
static void spherical_output(SphericalStage *stage, unsigned int step, const char *name)
{
    if (stage->output_count < SPHERICAL_OUTPUTS)
    {
        stage->outputs[stage->output_count] = step;
        stage->names[stage->output_count] = name;
        stage->output_count += 1u;
    }
}

static unsigned int spherical_constant(SphericalProgram *program, unsigned long long value)
{
    return spherical_step(program, ENGINE_RECORD_CONSTANT, (unsigned int)(value & 0xFFFFFFFFULL),
                          (unsigned int)(value >> 32u));
}

static unsigned int spherical_field(SphericalProgram *program, unsigned int bits)
{
    const unsigned int field = program->field_count;
    if (program->field_bits != EMBED_NULL)
    {
        if (field >= program->field_room)
        {
            program->full = 1;
            return 0u;
        }
        program->field_bits[field] = bits;
        program->field_offset[field] = program->shared_bits;
    }
    program->field_count += 1u;
    program->shared_bits += bits;
    return field;
}

static unsigned int spherical_read(SphericalProgram *program, unsigned int field)
{
    return spherical_step(program, ENGINE_RECORD_FIELD_SIGNED, field, 0u);
}

static unsigned int spherical_sum(SphericalProgram *program, unsigned int a, unsigned int b)
{
    return spherical_step(program, ENGINE_RECORD_SUM, a, b);
}

static unsigned int spherical_difference(SphericalProgram *program, unsigned int a, unsigned int b)
{
    return spherical_step(program, ENGINE_RECORD_DIFFERENCE, a, b);
}

static unsigned int spherical_wrap(SphericalProgram *program, unsigned int value, unsigned int bits)
{
    return spherical_step(program, ENGINE_RECORD_WRAP, value, bits);
}

// a product taken back to the scale: divided by 2^31 twice, toward zero, then wrapped to the width its value has
static unsigned int spherical_scaled(SphericalProgram *program, unsigned int a, unsigned int b)
{
    const unsigned int half = spherical_constant(program, 1ULL << SPHERICAL_HALF_BITS);
    const unsigned int product = spherical_step(program, ENGINE_RECORD_PRODUCT, a, b);
    const unsigned int once = spherical_step(program, ENGINE_RECORD_QUOTIENT, product, half);
    return spherical_wrap(program, spherical_step(program, ENGINE_RECORD_QUOTIENT, once, half), SPHERICAL_SCALED_BITS);
}

// a value divided by an integer, toward zero
static unsigned int spherical_divided(SphericalProgram *program, unsigned int value, unsigned long long by)
{
    return spherical_step(program, ENGINE_RECORD_QUOTIENT, value, spherical_constant(program, by));
}

// (2n + 1)^2 / 4 at the scale, (2n + 1)^2 times 2^60, a product of two constants that preserves every n's value whole
static unsigned int spherical_quarter(SphericalProgram *program, unsigned long long odd_square)
{
    return spherical_step(program, ENGINE_RECORD_PRODUCT, spherical_constant(program, odd_square),
                          spherical_constant(program, 1ULL << (SPHERICAL_SCALE_BITS - 2u)));
}

static SphericalComplex spherical_cmul(SphericalProgram *program, SphericalComplex a, SphericalComplex b)
{
    SphericalComplex out;
    out.re = spherical_wrap(
        program,
        spherical_difference(program, spherical_scaled(program, a.re, b.re), spherical_scaled(program, a.im, b.im)),
        SPHERICAL_SCALED_BITS);
    out.im = spherical_wrap(
        program, spherical_sum(program, spherical_scaled(program, a.re, b.im), spherical_scaled(program, a.im, b.re)),
        SPHERICAL_SCALED_BITS);
    return out;
}

// Horner's rule in x over the fields' constants, the first the constant term
static unsigned int spherical_horner(SphericalProgram *program, unsigned int x, const unsigned int *fields,
                                     unsigned int count)
{
    unsigned int acc = spherical_read(program, fields[count - 1u]);
    for (unsigned int k = count - 1u; k > 0u; k -= 1u)
    {
        acc = spherical_sum(program, spherical_scaled(program, acc, x), spherical_read(program, fields[k - 1u]));
    }
    return acc;
}

// cos(pi s) and sin(pi s) for s in [-1, 1)
static SphericalComplex spherical_cis(SphericalProgram *program, unsigned int s, const unsigned int *cosine,
                                      unsigned int cos_terms)
{
    SphericalComplex out;
    out.re = spherical_horner(program, spherical_scaled(program, s, s), cosine, cos_terms);
    const unsigned int shifted = spherical_wrap(
        program, spherical_difference(program, s, spherical_constant(program, 1ULL << (SPHERICAL_SCALE_BITS - 1u))),
        SPHERICAL_SCALE_BITS + 1u);
    out.im = spherical_horner(program, spherical_scaled(program, shifted, shifted), cosine, cos_terms);
    return out;
}

// the program: fields U, u_unit, r_unit, 1 / pi, the artanh constants and the cos constants; outputs route one, and
// route two's real and imaginary parts
static void spherical_build(SphericalStage *stage, unsigned int artanh_terms, unsigned int cos_terms,
                            unsigned int first_terms, unsigned int second_terms, unsigned int newton,
                            const unsigned int *constant_bits)
{
    SphericalProgram *const program = &stage->program;
    const unsigned int count_field = spherical_field(program, SPHERICAL_LANE_BITS + 2u);
    const unsigned int u_field = spherical_field(program, constant_bits[0]);
    const unsigned int r_field = spherical_field(program, constant_bits[1]);
    const unsigned int inv_pi_field = spherical_field(program, constant_bits[2]);
    unsigned int artanh[SPHERICAL_TERMS];
    unsigned int cosine[SPHERICAL_TERMS];
    for (unsigned int k = 0u; k < artanh_terms; k += 1u)
    {
        artanh[k] = spherical_field(program, constant_bits[3u + k]);
    }
    for (unsigned int k = 0u; k < cos_terms; k += 1u)
    {
        cosine[k] = spherical_field(program, constant_bits[3u + artanh_terms + k]);
    }
    const unsigned int unit = spherical_constant(program, 1ULL << SPHERICAL_SCALE_BITS);
    const unsigned int lane =
        spherical_step(program, ENGINE_RECORD_AND, spherical_step(program, ENGINE_RECORD_LANE, 0u, 0u),
                       spherical_constant(program, (1ULL << SPHERICAL_LANE_BITS) - 1ULL));
    const unsigned int count = spherical_read(program, count_field);
    const unsigned int u =
        spherical_step(program, ENGINE_RECORD_PRODUCT, spherical_step(program, ENGINE_RECORD_REMAINDER, lane, count),
                       spherical_read(program, u_field));
    const unsigned int r =
        spherical_step(program, ENGINE_RECORD_PRODUCT, spherical_step(program, ENGINE_RECORD_QUOTIENT, lane, count),
                       spherical_read(program, r_field));
    const unsigned int r2 = spherical_scaled(program, r, r);

    // route one: term n + 1 = -term n u ((n + 1/2)^2 + r^2) / (n + 1)^2
    unsigned int term = unit;
    unsigned int first = unit;
    for (unsigned int n = 0u; n + 1u < first_terms; n += 1u)
    {
        const unsigned long long quarter = (unsigned long long)(2u * n + 1u) * (2u * n + 1u);
        const unsigned int weight = spherical_sum(program, spherical_quarter(program, quarter), r2);
        const unsigned int grown = spherical_scaled(program, spherical_scaled(program, term, u), weight);
        term = spherical_difference(program, spherical_constant(program, 0ULL),
                                    spherical_divided(program, grown, (unsigned long long)(n + 1u) * (n + 1u)));
        first = spherical_sum(program, first, term);
    }

    // route two: z = u / (1 + u), term n + 1 = term n z (n + 1/2 + i r)^2 / (n + 1)^2
    const unsigned int one_more = spherical_sum(program, unit, u);
    const unsigned int z = spherical_step(program, ENGINE_RECORD_QUOTIENT,
                                          spherical_step(program, ENGINE_RECORD_PRODUCT, u, unit), one_more);
    SphericalComplex step_term = {unit, spherical_constant(program, 0ULL)};
    SphericalComplex second = step_term;
    for (unsigned int n = 0u; n + 1u < second_terms; n += 1u)
    {
        const unsigned long long quarter = (unsigned long long)(2u * n + 1u) * (2u * n + 1u);
        SphericalComplex square;
        square.re = spherical_difference(program, spherical_quarter(program, quarter), r2);
        square.im = spherical_step(program, ENGINE_RECORD_PRODUCT, r, spherical_constant(program, 2ULL * n + 1ULL));
        const SphericalComplex grown = spherical_cmul(program, step_term, square);
        step_term.re =
            spherical_divided(program, spherical_scaled(program, grown.re, z), (unsigned long long)(n + 1u) * (n + 1u));
        step_term.im =
            spherical_divided(program, spherical_scaled(program, grown.im, z), (unsigned long long)(n + 1u) * (n + 1u));
        second.re = spherical_sum(program, second.re, step_term.re);
        second.im = spherical_sum(program, second.im, step_term.im);
    }
    // ln(1 + u) = 2 artanh(y), y = u / (2 + u)
    const unsigned int y =
        spherical_step(program, ENGINE_RECORD_QUOTIENT, spherical_step(program, ENGINE_RECORD_PRODUCT, u, unit),
                       spherical_sum(program, one_more, unit));
    const unsigned int series = spherical_horner(program, spherical_scaled(program, y, y), artanh, artanh_terms);
    const unsigned int half_log = spherical_scaled(program, series, y);
    const unsigned int log = spherical_sum(program, half_log, half_log);
    // (1 + u)^(-1/2) by Newton's rule from 4/5
    unsigned int root = spherical_constant(program, ((1ULL << SPHERICAL_SCALE_BITS) / 5ULL) * 4ULL);
    for (unsigned int k = 0u; k < newton; k += 1u)
    {
        const unsigned int w_y2 = spherical_scaled(program, one_more, spherical_scaled(program, root, root));
        root = spherical_divided(
            program,
            spherical_scaled(
                program, root,
                spherical_difference(program, spherical_constant(program, 3ULL << SPHERICAL_SCALE_BITS), w_y2)),
            2ULL);
    }
    // exp(-i r ln(1 + u)), the angle over pi taken modulo 2
    const unsigned int turn =
        spherical_wrap(program,
                       spherical_difference(program, spherical_constant(program, 0ULL),
                                            spherical_scaled(program, spherical_scaled(program, r, log),
                                                             spherical_read(program, inv_pi_field))),
                       SPHERICAL_SCALE_BITS + 1u);
    const SphericalComplex around = spherical_cis(program, turn, cosine, cos_terms);
    const SphericalComplex turned = spherical_cmul(program, around, second);
    spherical_output(stage, spherical_wrap(program, first, SPHERICAL_SCALED_BITS), "first");
    spherical_output(stage, spherical_scaled(program, turned.re, root), "second_re");
    spherical_output(stage, spherical_scaled(program, turned.im, root), "second_im");
}

static int spherical_word(PlatformFile *in, long long *value)
{
    return platform_file_read_items(value, EMBED_SIZEOF(long long), 1u, in) == 1u;
}

static int spherical_read_constant(PlatformFile *in, SphericalConstant *constant)
{
    long long limbs = 0;
    int read = spherical_word(in, &limbs) && (limbs >= 0) && (limbs < 4096);
    // the magnitude, a cell of the persistent tier at the count the input gives: the program reads it once and keeps it
    constant->limbs = read ? (unsigned int)limbs : 0u;
    constant->magnitude = (unsigned int *)platform_cell_cleared(
        (constant->limbs != 0u) ? constant->limbs : 1u, EMBED_SIZEOF(unsigned int), platform_place_g_program_owner,
        PLATFORM_TIER_PERSISTENT);
    read = read && (constant->magnitude != EMBED_NULL) &&
           (platform_file_read_items(constant->magnitude, EMBED_SIZEOF(unsigned int), constant->limbs, in) ==
            constant->limbs);
    read = read && spherical_word(in, &constant->sign);
    unsigned int width = read ? (32u * constant->limbs) : 0u;
    while ((width > 0u) && (((constant->magnitude[(width - 1u) / 32u] >> ((width - 1u) % 32u)) & 1u) == 0u))
    {
        width -= 1u;
    }
    constant->bits = width + 1u;
    return read;
}

// `bits` of a two's complement value, its magnitude's limbs given, positioned at `offset` of `record`
static void spherical_put(unsigned int *record, unsigned int offset, unsigned int bits, const unsigned int *limbs,
                          unsigned int limb_count, long long sign)
{
    // the value's words, a cell of the temporary tier at the width the field takes, that the call gives back
    const unsigned int words = (bits + 31u) / 32u + 1u;
    unsigned int *const word = (unsigned int *)platform_cell_cleared(
        words, EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (word == EMBED_NULL)
    {
        return;
    }
    for (unsigned int at = 0u; (at < limb_count) && (at < words); at += 1u)
    {
        word[at] = limbs[at];
    }
    if (sign < 0)
    {
        unsigned long long carry = 1ULL;
        for (unsigned int at = 0u; at < words; at += 1u)
        {
            carry += (unsigned long long)(~word[at] & 0xFFFFFFFFu);
            word[at] = (unsigned int)carry;
            carry >>= 32u;
        }
    }
    for (unsigned int bit = 0u; bit < bits; bit += 1u)
    {
        const unsigned int to = offset + bit;
        const unsigned int value = (word[bit / 32u] >> (bit % 32u)) & 1u;
        record[to / 32u] = (record[to / 32u] & ~(1u << (to % 32u))) | (value << (to % 32u));
    }
    platform_cell_released(word, platform_place_g_program_owner);
}

// imprints, arranges and loads the program, runs every lane, and checks the host's first `checked` records against the
// device's
static int spherical_sweep(SimResults *job, SphericalStage *stage, unsigned long long lanes, unsigned long long checked,
                           EngineError *error, int count, char **arguments)
{
    SphericalProgram *const program = &stage->program;
    const unsigned int fields = program->field_count;
    const KeymathRecordRequest encode = {program->steps, program->count,      program->field_bits, fields, 1u,
                                         stage->outputs, stage->output_count, EMBED_NULL,          0u,     &stage->key,
                                         error};
    int ok = (program->steps != EMBED_NULL) && (stage->shared != EMBED_NULL) && !program->full &&
             (keymath_record_encode(&encode) != KEYMATH_ERROR);
    sim_check(job, ok, "keymath imprints the spherical program");
    unsigned int in_limbs[ENGINE_RECORD_MEMBERS_MAX] = {stage->shared_count, 0u, 0u};
    const KeyScheduleRecordRequest position = {&stage->key, program->field_offset, fields, in_limbs,
                                               1,           &stage->layout,        error};
    ok = ok && (key_schedule_record_layout(&position) != KEY_SCHEDULE_ERROR);
    sim_check(job, ok, "the scheduler positions the spherical program out");
    const unsigned int out_limbs = ok ? stage->layout.out_limbs : 0u;
    const unsigned long long declared =
        (lanes * out_limbs + stage->shared_count) * EMBED_SIZEOF(unsigned int) + (64ULL << 20u);
    ok = ok && sim_job_submit(job, "exact_zeta_spherical", count, arguments, declared);
    ok = ok && (cycle_record_load(&stage->layout, &stage->record, error) != CYCLE_ERROR);
    sim_check(job, ok, "the spherical program loads onto the device");
    unsigned int *device_shared = EMBED_NULL;
    unsigned int *device_out = EMBED_NULL;
    ok = ok &&
         (platform_device_room_taken(stage->shared_count * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner,
                                     1, (void **)&device_shared)) &&
         (platform_device_room_taken(lanes * out_limbs * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, 1,
                                     (void **)&device_out)) &&
         (platform_device_crossed_into(device_shared, stage->shared, stage->shared_count * EMBED_SIZEOF(unsigned int)));
    const CycleRecordRunRequest run = {
        stage->record, {device_shared, EMBED_NULL, EMBED_NULL}, {1ULL, 0ULL, 0ULL}, EMBED_NULL, lanes, device_out,
        error};
    ok = ok && (cycle_record_run(&run) == (long)lanes);
    sim_check(job, ok, "every lane of the grid runs on the device");
    // the records and the host's records, cells of the temporary tier, each 0 before it fills
    stage->record_count = ok ? (lanes * out_limbs) : 0ULL;
    stage->records = (unsigned int *)platform_cell_cleared((stage->record_count != 0ULL) ? stage->record_count : 1ULL,
                                                           EMBED_SIZEOF(unsigned int), platform_place_g_program_owner,
                                                           PLATFORM_TIER_TEMPORARY);
    unsigned int *const host_out = (unsigned int *)platform_cell_cleared(
        ((checked * out_limbs) != 0ULL) ? (checked * out_limbs) : 1ULL, EMBED_SIZEOF(unsigned int),
        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    ok = ok && (stage->records != EMBED_NULL) && (host_out != EMBED_NULL) &&
         (platform_device_crossed_out(stage->records, device_out, stage->record_count * EMBED_SIZEOF(unsigned int)));
    const CycleRecordHostRequest host = {
        &stage->layout, {stage->shared, EMBED_NULL, EMBED_NULL}, {1ULL, 0ULL, 0ULL}, EMBED_NULL, checked, host_out,
        error};
    stage->same = ok && (cycle_record_run_host(&host) == (long)checked) &&
                  (EMBED_CALL(memor.cmp, MemoriaCfg, .src = host_out, .other = stage->records,
                              .bytes = checked * out_limbs * EMBED_SIZEOF(unsigned int)) == 0);
    platform_cell_released(host_out, platform_place_g_program_owner);
    sim_check(job, stage->same, "the host's records equal the device's word for word");
    platform_device_given(device_shared, platform_place_g_program_owner);
    platform_device_given(device_out, platform_place_g_program_owner);
    return ok;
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
            mmgr_line_put(&engine_note.line, "  usage: exact_zeta_spherical <input> <output>");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    PlatformFile *in = platform_file_open(arguments[1], "rb");
    long long header[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    int read = (in != EMBED_NULL);
    for (unsigned int at = 0u; read && (at < 8u); at += 1u)
    {
        read = spherical_word(in, &header[at]);
    }
    read = read && (header[0] > 0) && (header[0] < (1LL << SPHERICAL_LANE_BITS)) && (header[1] > 0) &&
           (header[1] <= header[0]) && (header[2] > 0) && ((header[0] % header[2]) == 0) && (header[3] >= 2) &&
           (header[3] < 256) && (header[4] >= 2) && (header[4] < 256) && (header[5] >= 2) && (header[5] < 4096) &&
           (header[6] >= 2) && (header[6] < 4096) && (header[7] >= 1) && (header[7] < 64);
    const unsigned long long lanes = read ? (unsigned long long)header[0] : 0ULL;
    const unsigned long long checked = read ? (unsigned long long)header[1] : 0ULL;
    const unsigned int artanh_terms = read ? (unsigned int)header[3] : 0u;
    const unsigned int cos_terms = read ? (unsigned int)header[4] : 0u;
    // the constants, a cell of the persistent tier at the count the header gives: the program reads them once and keeps
    // them to its end
    const unsigned int constant_count = read ? (3u + artanh_terms + cos_terms) : 0u;
    SphericalConstant *const constants = (SphericalConstant *)platform_cell_cleared(
        (constant_count != 0u) ? constant_count : 1u, EMBED_SIZEOF(SphericalConstant), platform_place_g_program_owner,
        PLATFORM_TIER_PERSISTENT);
    read = read && (constants != EMBED_NULL);
    for (unsigned int k = 0u; read && (k < constant_count); k += 1u)
    {
        read = spherical_read_constant(in, &constants[k]);
    }
    if (in != EMBED_NULL)
    {
        platform_file_close(in);
    }
    if (!read)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  exact_zeta_spherical: ");
            mmgr_line_put(&engine_note.line, arguments[1]);
            mmgr_line_put(&engine_note.line, " is not an input this program reads");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }

    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    SphericalStage stage;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &stage, .bytes = EMBED_SIZEOF(stage), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &stage.key, .bytes = EMBED_SIZEOF(stage.key), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &stage.layout, .bytes = EMBED_SIZEOF(stage.layout), .val = 0);
    stage.record = EMBED_NULL;
    stage.same = 0;
    unsigned int bits[3u + (2u * SPHERICAL_TERMS)];
    for (unsigned int k = 0u; k < constant_count; k += 1u)
    {
        bits[k] = constants[k].bits;
    }
    // the first build counts the steps and the fields, the cells are taken at those counts, and the second fills them
    spherical_build(&stage, artanh_terms, cos_terms, (unsigned int)header[5], (unsigned int)header[6],
                    (unsigned int)header[7], bits);
    SphericalProgram *const program = &stage.program;
    program->room = program->count;
    program->field_room = program->field_count;
    program->steps =
        (EngineRecordStep *)platform_cell_taken((unsigned long long)program->room * EMBED_SIZEOF(EngineRecordStep),
                                                platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    program->field_bits =
        (unsigned int *)platform_cell_taken((unsigned long long)program->field_room * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    program->field_offset =
        (unsigned int *)platform_cell_taken((unsigned long long)program->field_room * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    program->count = 0u;
    program->field_count = 0u;
    program->shared_bits = 0u;
    stage.output_count = 0u;
    const int taken =
        (program->steps != EMBED_NULL) && (program->field_bits != EMBED_NULL) && (program->field_offset != EMBED_NULL);
    if (taken)
    {
        spherical_build(&stage, artanh_terms, cos_terms, (unsigned int)header[5], (unsigned int)header[6],
                        (unsigned int)header[7], bits);
    }
    else
    {
        program->steps = EMBED_NULL;
    }
    // the shared record, a cell of the temporary tier, 0 before it fills
    stage.shared_count = (program->shared_bits + 31u) / 32u + 1u;
    stage.shared = (unsigned int *)platform_cell_cleared(stage.shared_count, EMBED_SIZEOF(unsigned int),
                                                         platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const unsigned int grid[2] = {(unsigned int)header[2], 0u};
    if (taken && (stage.shared != EMBED_NULL) && !program->full)
    {
        spherical_put(stage.shared, program->field_offset[0], program->field_bits[0], grid, 2u, 1);
        for (unsigned int k = 0u; k < constant_count; k += 1u)
        {
            spherical_put(stage.shared, program->field_offset[1u + k], program->field_bits[1u + k],
                          constants[k].magnitude, constants[k].limbs, constants[k].sign);
        }
    }
    int ok = spherical_sweep(&job, &stage, lanes, checked, &error, count, arguments);

    PlatformFile *out = ok ? platform_file_open(arguments[2], "w") : EMBED_NULL;
    if (out != EMBED_NULL)
    {
        const unsigned int out_limbs = stage.layout.out_limbs;
        {
            mmgr_line_put(platform_file_line(out), "out_limbs ");
            mmgr_line_decimal(platform_file_line(out), out_limbs, 1u);
            mmgr_line_put(platform_file_line(out), "\n");
        }
        for (unsigned int at = 0u; at < stage.output_count; at += 1u)
        {
            const DeviceRecordStep *const place = &stage.layout.step_table[stage.outputs[at]];
            {
                mmgr_line_put(platform_file_line(out), "output ");
                mmgr_line_put(platform_file_line(out), stage.names[at]);
                mmgr_line_put(platform_file_line(out), " ");
                mmgr_line_decimal(platform_file_line(out), place->out_offset, 1u);
                mmgr_line_put(platform_file_line(out), " ");
                mmgr_line_decimal(platform_file_line(out), place->out_bits, 1u);
                mmgr_line_put(platform_file_line(out), "\n");
            }
        }
        for (unsigned long long lane = 0ULL; lane < lanes; lane += 1ULL)
        {
            for (unsigned int limb = 0u; limb < out_limbs; limb += 1u)
            {
                if (limb != 0u)
                {
                    mmgr_line_ch(platform_file_line(out), ' ');
                }
                mmgr_line_hex(platform_file_line(out), stage.records[(embed_word)(lane * out_limbs + limb)], 1u);
            }
            {
                mmgr_line_put(platform_file_line(out), "\n");
            }
        }
        {
            mmgr_line_put(platform_file_line(out), "host ");
            mmgr_line_decimal_signed(platform_file_line(out), stage.same);
            mmgr_line_put(platform_file_line(out), "\nsteps ");
            mmgr_line_decimal(platform_file_line(out), stage.layout.steps, 1u);
            mmgr_line_put(platform_file_line(out), "\n");
        }
        platform_file_close(out);
    }
    sim_check(&job, out != EMBED_NULL, "the records are written out");
    if (stage.record != EMBED_NULL)
    {
        cycle_record_release(stage.record);
    }
    key_schedule_record_release(&stage.layout);
    keymath_record_release(&stage.key);
    for (unsigned int k = 0u; k < constant_count; k += 1u)
    {
        platform_cell_released(constants[k].magnitude, platform_place_g_program_owner);
    }
    void *const cells[6] = {stage.records,       stage.shared,          program->steps,
                            program->field_bits, program->field_offset, constants};
    for (unsigned int each = 0u; each < 6u; each += 1u)
    {
        platform_cell_released(cells[each], platform_place_g_program_owner);
    }
    return sim_close(&job, "exact_zeta_spherical");
}

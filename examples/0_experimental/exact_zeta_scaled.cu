// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: EXP-x-035
//
// The method of Turing in scaled form, over a range of cells of the lattice in u, with `t = 2 pi u^4`. It sweeps the
// remainder, ln u, theta / pi, the main sum, the sign of Z, the sign changes, the sums of Turing and N. These run on
// the device as programs of the record machine, one job on the tessera daemon of the device.
//
// Each value is a mantissa in a register, and a binary exponent that the program stores. A product multiplies the
// mantissas and adds the exponents. A power of two is the place of a mantissa in the record.
// No value has a fixed scale. The quotients are reads below and above, outward, at the width of the read.
//
//   Usage:  exact_zeta_scaled <first> <last> <E> <W> <rate>
//
// Each constant that the cells read is the output of a program on the device:
//   - pi, the logarithms, the roots, and the constants of cos and theta.
//   - the curves of Gabcke from the Euler numbers, and the Bernoulli numbers.
//   - the bound of the verdict.
//   - the lattice of each cell: the least b that gives it `rate` points or more for each unit that theta / pi rises
//     across it.
//
// Cells `first` to `last` run in turn, from cell 10, where the bound of Trudgian is valid. The method of Turing gives N
// at the points P / 4 and 3P / 4 of each cell.
// The sign changes between them, and across each seam to the next cell, must number the rise of N. From cell 1, cells
// 1 to 9 run by Euler-Maclaurin. Their sign changes from `t = 2 pi` to the point P / 4 of cell 10 must number N there.
// The report goes to stdout.
//
// Lane l is at `u = U / 2^b`, with `U = U_0 + l`. U_0 is the least U with `U^2 >= nu 4^b`, over each U with
// `U^2 < (nu + 1) 4^b`.
// Then `x = u^2 = U^2 / 4^b`, `s = u^4`, `z = 1 - 2 (x - nu) = Zt / 4^b` with `Zt = 4^b - 2 (U^2 - nu 4^b)`, and
// `x^(-1/2) = 2^b / U`. Each is exact: the code takes no root, and divides nothing by 2 pi.
//
// The curves: C_n(z) is the sum over j of `g_(n,j) z^j`, each g a mantissa at the exponent -E. The rule of Horner
// bounds it below and above at 2^-X, with `X = E + 16`.
// Each step turns both ends by Zt, the lesser and greater of the two products taken by the sign of Zt. It reads the
// quotients by 4^b outward, and adds g_j.
//
// With `x^(-n) = 4^(bn) / U^(2n)`, each factor is positive. `T = sum over n of C_n 4^(bn) U^(2 (K - n))` is exact at
// both ends, by the rule of Horner in U^2.
// The remainder, `s sum over n of C_n(z) x^(-n - 1/2)` with `s = (-1)^(nu - 1)`, lies between
// `s T 2^b / (2^X U^(2K + 1))` at its two ends. One program gives the two ends, the denominator U^(2K + 1) and U^2.
//
// The logarithm: `ln u = ln(U_0 / 2^b) + A`, with `A = ln(U / U_0) = 2 artanh(l / D)` and `D = U + U_0`. One series a
// lane serves theta and each term of the main sum, and ln(U_0 / 2^b) belongs to the cell.
//
// Let `c_k = Lambda / (2k + 1)`, with Lambda the least common multiple of the odd numbers below 2L. The first L terms
// of the series are `2 l S / (Lambda D^(2L - 1))`.
// Here `S = sum over k < L of c_k l^(2k) D^(2(L - 1 - k))`, an integer read by the rule of Horner in l^2 against the
// powers of D^2.
//
// Each term is positive, and each is below (l / D)^2 times the one before it. The rest past the last term is positive,
// and below `2 l^(2L + 1) / ((2L + 1) D^(2L - 1) (D^2 - l^2))`.
// The stage gives A below and above at 2^-Y, with `Y = W + 16`. It reads the sum below, and the sum and the rest
// above.
//
// `theta / pi = 4 u^4 ln u - u^4 - 1/8 + 1 / (96 pi^2 u^4) + 7 / (46080 pi^4 u^12)`
// `+ 31 / (2580480 pi^6 u^20) + R / pi`.
// Here `|R| < 1 / (3322 t^7)` for t >= 10, at `t = 2 pi u^4` (Gabcke's thesis, introduction, (4) and (5)).
// The stored constants come at 2^-W, each below and above: ln(U_0 / 2^b), 1 / (96 pi^2), 7 / (46080 pi^4),
// 31 / (2580480 pi^6). Above, there is also 1 / (425216 pi^8), the bound on |R| / pi times u^28.
// With `u^4 = U^4 / 16^b`, each term is a quotient by a power of two or a power of U^4, read at 2^-Y outward. One
// program reads the records of the log stage as member 1, and gives theta / pi below and above.
//
// The main sum: `Z = 2 sum over n to nu of n^(-1/2) cos(pi phi_n) + R`, with `phi_n = theta / pi - 2 u^4 ln n`. There
// is one lane a pair (point, n), and the record of each pole is a body read through the index.
//   - the phase stage reads phi_n at 2^-W below and above, and folds it to [0, 1/2] by the symmetries of cos.
//   - the cos stage evaluates the series of cos in `y = m^2` below and above, by the rule of Horner over stored
//     coefficients. It reads each step outward.
//   - the term stages take the term below and above, and the device sums them over each point.
//
// The verdict: the bracket of Z, with the sums doubled and R added. It holds the bound of Gabcke on R_K, and the
// coefficient reads on either side, over one denominator.
// The sign of Z holds where the bracket contains no zero. The change stage reads the sign of each point against the
// next, and the device sums the changes over the cell.
//
// The count:
//   - the clock stage reads theta / pi at each point at 2^-W, below and above.
//   - the Turing stage, one lane a step, gives the share of each step of the sums of the method of Turing. That is
//     over the window below point P / 4, and the one past point 3P / 4. The device sums them over the cell.
//   - the count stage computes N at the two points from them.
//
// The host runs the records of each stage over its first 64 lanes again, and they must equal those of the device word
// for word. The same holds for each sum that the device takes, against that of the host over the same records.

#include "platform/platform.h"
#include "../../src/cu/engine/analysis/cycle/cycle.h"
#include "../../src/cu/engine/analysis/key_schedule/key_schedule.h"
#include "../../src/cu/engine/analysis/keymath/keymath.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "sim.h"
#include "verba_scribo/verba_linea.h"

#include "platform/platform_device.h"
// the bytes of the text of a check at max
#define SCALED_CHECK_BYTES 128u

// The program: its steps, `count` of them, and its fields' bits and offsets, `field_count` of them. The first build
// takes no cell and counts them. The second fills the cells of the persistent tier taken at those counts. `full` is 1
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
} ScaledProgram;

// a value: the register that stores its mantissa, and the binary exponent that the program stores for it
typedef struct
{
    unsigned int reg;
    long long exponent;
} ScaledReal;

// the outputs of a stage that the device sums at max: the turing stage sums seven
#define SCALED_SUMMED 8u

// a program, the outputs it lists with their names and exponents, its shared record, and what the device made of it.
// The outputs, `output_count` of them, are in cells of the persistent tier that the second build fills, as the steps
typedef struct ScaledStageTag
{
    const char *name;
    ScaledProgram program;
    unsigned int *outputs;
    const char **names;
    long long *exponents;
    unsigned int output_count;
    unsigned int output_room;
    // the shared record, `shared_count` words in a cell of the temporary tier that the stage owns
    unsigned int *shared;
    unsigned long long shared_count;
    EngineRecordKey key;
    EngineRecordLayout layout;
    CycleRecord *record;
    // the records of the last sweep, `record_count` words in a cell of the temporary tier
    unsigned int *records;
    unsigned long long record_count;
    int same;
    // the shared record's width in limbs; `shared` contains one record or one a body, read through the index
    unsigned int shared_limbs;
    // what this one reads as member 1 and as member 2, and their widths in limbs, or none. Each is the records of a
    // stage or the words of a table, as the sweep finds them
    const struct ScaledStageTag *before_stage;
    const struct ScaledTableTag *before_table;
    unsigned int before_limbs;
    const struct ScaledStageTag *also_stage;
    const struct ScaledTableTag *also_table;
    unsigned int also_limbs;
    // the body each lane reads of each member, a lane's members in a row, `index_count` words, or none where a lane
    // reads its own
    unsigned int *index;
    unsigned long long index_count;
    // the outputs summed over each run of `group` lanes on the device, `summed_count` of them, and the sums,
    // `sum_limbs` limbs each, in cells of the temporary tier
    unsigned long long group;
    unsigned int summed[SCALED_SUMMED];
    unsigned int summed_count;
    unsigned int sum_limbs[SCALED_SUMMED];
    unsigned int *sums[SCALED_SUMMED];
    unsigned long long sum_count[SCALED_SUMMED];
    int sums_same;
} ScaledStage;

static unsigned int scaled_step(ScaledProgram *program, EngineRecordOperation operation, unsigned int left,
                                unsigned int right, unsigned int member)
{
    if (program->steps != EMBED_NULL)
    {
        if (program->count >= program->room)
        {
            program->full = 1;
            return 0u;
        }
        program->steps[program->count] = EngineRecordStep{operation, left, right, member};
    }
    program->count += 1u;
    return program->count - 1u;
}

static unsigned int scaled_constant(ScaledProgram *program, unsigned long long value)
{
    return scaled_step(program, ENGINE_RECORD_CONSTANT, (unsigned int)(value & 0xFFFFFFFFULL),
                       (unsigned int)(value >> 32u), 0u);
}

static unsigned int scaled_member_field(ScaledProgram *program, unsigned int bits, unsigned int offset);

// a field of the shared record, `bits` wide and signed, at the next bit of the record. The code writes the step that
// reads it where it reads it, and the register is live only from there to its reader
static unsigned int scaled_field(ScaledProgram *program, unsigned int bits)
{
    const unsigned int field = scaled_member_field(program, bits, program->shared_bits);
    program->shared_bits += bits;
    return field;
}

static unsigned int scaled_read(ScaledProgram *program, unsigned int field)
{
    return scaled_step(program, ENGINE_RECORD_FIELD_SIGNED, field, 0u, 0u);
}

// a field of member 1's record, `bits` wide at `offset`, an output of the stage before
static unsigned int scaled_member_field(ScaledProgram *program, unsigned int bits, unsigned int offset)
{
    if (program->field_bits != EMBED_NULL)
    {
        if (program->field_count >= program->field_room)
        {
            program->full = 1;
            return 0u;
        }
        program->field_bits[program->field_count] = bits;
        program->field_offset[program->field_count] = offset;
    }
    program->field_count += 1u;
    return program->field_count - 1u;
}

static unsigned int scaled_read_before(ScaledProgram *program, unsigned int field)
{
    return scaled_step(program, ENGINE_RECORD_FIELD_SIGNED, field, 0u, 1u);
}

static unsigned int scaled_read_also(ScaledProgram *program, unsigned int field)
{
    return scaled_step(program, ENGINE_RECORD_FIELD_SIGNED, field, 0u, 2u);
}

// the field of a stage's output `at`, read from that stage's records as a member
static unsigned int scaled_output_field(ScaledProgram *program, const ScaledStage *from, unsigned int at)
{
    const DeviceRecordStep *const place = &from->layout.step_table[from->outputs[at]];
    return scaled_member_field(program, place->out_bits, place->out_offset);
}

static void scaled_output(ScaledStage *stage, const char *name, unsigned int step, long long exponent)
{
    if (stage->outputs != EMBED_NULL)
    {
        if (stage->output_count >= stage->output_room)
        {
            stage->program.full = 1;
            return;
        }
        stage->outputs[stage->output_count] = step;
        stage->names[stage->output_count] = name;
        stage->exponents[stage->output_count] = exponent;
    }
    stage->output_count += 1u;
}

// a cell of `count` elements of `size` bytes, cleared, on the temporary tier where `ephemeral` is 1. EMBED_NULL where
// the pool cannot meet it
static void *scaled_cleared(unsigned long long count, unsigned long long size, int ephemeral)
{
    return platform_cell_cleared((count != 0ULL) ? count : 1ULL, size, platform_place_g_program_owner, ephemeral);
}

// a cell given back, where there is one
static void scaled_released(void *cell)
{
    if (cell != EMBED_NULL)
    {
        platform_cell_released(cell, platform_place_g_program_owner);
    }
}

// a check whose text is `front`, the stage's name and `back`, in a line of a fixed bound
static void scaled_check(SimResults *job, int passed, const char *front, const char *name, const char *back)
{
    char text[SCALED_CHECK_BYTES];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, front);
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, back);
    sim_check(job, passed, text);
}

// the program of a stage and its outputs given back, and the stage at rest with no program
static void scaled_program_released(ScaledStage *stage)
{
    ScaledProgram *const program = &stage->program;
    scaled_released(program->steps);
    scaled_released(program->field_bits);
    scaled_released(program->field_offset);
    scaled_released(stage->outputs);
    scaled_released((void *)stage->names);
    scaled_released(stage->exponents);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = program, .bytes = EMBED_SIZEOF(*program), .val = 0);
    stage->outputs = EMBED_NULL;
    stage->names = EMBED_NULL;
    stage->exponents = EMBED_NULL;
    stage->output_count = 0u;
    stage->output_room = 0u;
}

// A stage's program built by `build`, twice. The first build counts the steps, the fields and the outputs. This call
// takes the cells at those counts on the persistent tier, and the second build fills them. The result is 1 where the
// second build fits the counts of the first. The cells live with the stage. The persistent tier holds them to its
// release
template <typename Build> static int scaled_built(ScaledStage *stage, Build build)
{
    ScaledProgram *const program = &stage->program;
    scaled_program_released(stage);
    build();
    program->room = program->count;
    program->field_room = program->field_count;
    stage->output_room = stage->output_count;
    program->steps = (EngineRecordStep *)scaled_cleared(program->room, EMBED_SIZEOF(EngineRecordStep), 0);
    program->field_bits = (unsigned int *)scaled_cleared(program->field_room, EMBED_SIZEOF(unsigned int), 0);
    program->field_offset = (unsigned int *)scaled_cleared(program->field_room, EMBED_SIZEOF(unsigned int), 0);
    stage->outputs = (unsigned int *)scaled_cleared(stage->output_room, EMBED_SIZEOF(unsigned int), 0);
    stage->names = (const char **)scaled_cleared(stage->output_room, EMBED_SIZEOF(const char *), 0);
    stage->exponents = (long long *)scaled_cleared(stage->output_room, EMBED_SIZEOF(long long), 0);
    const int taken = (program->steps != EMBED_NULL) && (program->field_bits != EMBED_NULL) &&
                      (program->field_offset != EMBED_NULL) && (stage->outputs != EMBED_NULL) &&
                      (stage->names != EMBED_NULL) && (stage->exponents != EMBED_NULL);
    program->count = 0u;
    program->field_count = 0u;
    program->shared_bits = 0u;
    stage->output_count = 0u;
    if (taken)
    {
        build();
    }
    else
    {
        program->full = 1;
    }
    return !program->full;
}

// the lane, below 2^bits, and the and with 2^bits - 1 gives its register that width and preserves its value
static unsigned int scaled_lane_below(ScaledProgram *program, unsigned int bits)
{
    const unsigned int counted = scaled_step(program, ENGINE_RECORD_LANE, 0u, 0u, 0u);
    return scaled_step(program, ENGINE_RECORD_AND, counted, scaled_constant(program, (1ULL << bits) - 1ULL), 0u);
}

// the lane, at max 2^b
static unsigned int scaled_lane(ScaledProgram *program, unsigned int b)
{
    return scaled_lane_below(program, b + 1u);
}

// [left > right], 1 or 0: (c + |c|) / 2, c = compare(left, right)
static unsigned int scaled_above(ScaledProgram *program, unsigned int left, unsigned int right)
{
    const unsigned int c = scaled_step(program, ENGINE_RECORD_COMPARE, left, right, 0u);
    return scaled_step(
        program, ENGINE_RECORD_QUOTIENT,
        scaled_step(program, ENGINE_RECORD_SUM, c, scaled_step(program, ENGINE_RECORD_ABSOLUTE, c, 0u, 0u), 0u),
        scaled_constant(program, 2ULL), 0u);
}

// a value known to lie in [-2^(bits - 1), 2^(bits - 1)), its register given that width: its residue mod 2^bits, read
// back signed, is the value
static unsigned int scaled_wrap(ScaledProgram *program, unsigned int value, unsigned int bits)
{
    return scaled_step(program, ENGINE_RECORD_WRAP, value, bits, 0u);
}

// 2^bits as a register: one constant below 64 bits, a product of constants past it
static unsigned int scaled_power(ScaledProgram *program, unsigned int bits)
{
    unsigned int out = scaled_constant(program, 1ULL << (bits % 63u));
    for (unsigned int at = 0u; at < bits / 63u; at += 1u)
    {
        out = scaled_step(program, ENGINE_RECORD_PRODUCT, out, scaled_constant(program, 1ULL << 63u), 0u);
    }
    return out;
}

static unsigned int scaled_down(ScaledProgram *program, unsigned int left, unsigned int right);
static unsigned int scaled_up(ScaledProgram *program, unsigned int left, unsigned int right);
static unsigned int scaled_bits_of(unsigned long long value);

// the curves C_0 to C_K of the remainder at `u = U / 2^b`, each bounded below and above at 2^-X. Also
// `T = sum over n of C_n 4^(bn) U^(2 (K - n))` at both ends.
// The record holds s, U_0 and each g_(n,j) at its width gamma_bits[n][j], at 2^-E. `Zt = 4^b - 2V`, with
// `V = U^2 - nu 4^b`, the remainder of U^2 by 4^b where `nu 4^b <= U^2 < (nu + 1) 4^b`.
// The outputs: s T at its lower end, the denominator U^(2K + 1), U^2, and s T at its upper end, each end at
// 2^(b - X).
//
// The widths of the g_(n,j) are flat: those of curve n are `gamma_count[n]` from place `gamma_first[n]`, in the order
// of the curves. The fields of the g take the same places from the field after U_0, one after another
static void scaled_curves_build(ScaledStage *stage, unsigned int b, unsigned int x, unsigned int big_e,
                                unsigned int first_bits, const unsigned int *gamma_bits,
                                const unsigned int *gamma_first, const unsigned int *gamma_count, unsigned int curves)
{
    ScaledProgram *const program = &stage->program;
    program->shared_bits = 0u;
    const unsigned int sign_field = scaled_field(program, 2u);
    const unsigned int first_field = scaled_field(program, first_bits);
    const unsigned int gamma_field = first_field + 1u;
    for (unsigned int n = 0u; n < curves; n += 1u)
    {
        for (unsigned int j = 0u; j < gamma_count[n]; j += 1u)
        {
            (void)scaled_field(program, gamma_bits[gamma_first[n] + j]);
        }
    }
    const unsigned int lane_index = scaled_lane(program, b);
    const unsigned int big_u =
        scaled_step(program, ENGINE_RECORD_SUM, lane_index, scaled_read(program, first_field), 0u);
    const unsigned int square = scaled_step(program, ENGINE_RECORD_PRODUCT, big_u, big_u, 0u);
    const unsigned int whole = scaled_power(program, 2u * b);
    const unsigned int past = scaled_step(program, ENGINE_RECORD_REMAINDER, square, whole, 0u);
    const unsigned int zt = scaled_step(program, ENGINE_RECORD_DIFFERENCE, whole,
                                        scaled_step(program, ENGINE_RECORD_SUM, past, past, 0u), 0u);
    const unsigned int turned = scaled_above(program, scaled_constant(program, 0ULL), zt);
    const unsigned int lift = scaled_power(program, x - big_e);
    unsigned int low = 0u;
    unsigned int high = 0u;
    for (unsigned int n = 0u; n < curves; n += 1u)
    {
        const unsigned int count = gamma_count[n];
        const unsigned int *const bits = &gamma_bits[gamma_first[n]];
        const unsigned int field = gamma_field + gamma_first[n];
        // |z| <= 1: every partial sum is at max the sum of the |g_j|, below 2^(widest + bits of the count) at 2^-E,
        // and its reads with it, one a step
        unsigned int widest = 0u;
        for (unsigned int j = 0u; j < count; j += 1u)
        {
            widest = (bits[j] > widest) ? bits[j] : widest;
        }
        const unsigned int wide = widest + (x - big_e) + scaled_bits_of(count) + 2u;
        const unsigned int top =
            scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_read(program, field + count - 1u), lift, 0u);
        unsigned int c_low = top;
        unsigned int c_high = top;
        for (unsigned int j = count - 1u; j > 0u; j -= 1u)
        {
            const unsigned int by_low = scaled_step(program, ENGINE_RECORD_PRODUCT, c_low, zt, 0u);
            const unsigned int by_high = scaled_step(program, ENGINE_RECORD_PRODUCT, c_high, zt, 0u);
            const unsigned int swap =
                scaled_step(program, ENGINE_RECORD_PRODUCT, turned,
                            scaled_step(program, ENGINE_RECORD_DIFFERENCE, by_high, by_low, 0u), 0u);
            const unsigned int g =
                scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_read(program, field + j - 1u), lift, 0u);
            c_low = scaled_wrap(
                program,
                scaled_step(program, ENGINE_RECORD_SUM,
                            scaled_down(program, scaled_step(program, ENGINE_RECORD_SUM, by_low, swap, 0u), whole), g,
                            0u),
                wide);
            c_high = scaled_wrap(
                program,
                scaled_step(
                    program, ENGINE_RECORD_SUM,
                    scaled_up(program, scaled_step(program, ENGINE_RECORD_DIFFERENCE, by_high, swap, 0u), whole), g,
                    0u),
                wide);
        }
        if (n == 0u)
        {
            low = c_low;
            high = c_high;
            continue;
        }
        const unsigned int scale = scaled_power(program, 2u * b * n);
        low = scaled_step(program, ENGINE_RECORD_SUM, scaled_step(program, ENGINE_RECORD_PRODUCT, low, square, 0u),
                          scaled_step(program, ENGINE_RECORD_PRODUCT, c_low, scale, 0u), 0u);
        high = scaled_step(program, ENGINE_RECORD_SUM, scaled_step(program, ENGINE_RECORD_PRODUCT, high, square, 0u),
                           scaled_step(program, ENGINE_RECORD_PRODUCT, c_high, scale, 0u), 0u);
    }
    // s T: the ends as they are where s is 1. Where it is -1, the code turns and swaps them
    const unsigned int sign = scaled_read(program, sign_field);
    const unsigned int positive = scaled_above(program, sign, scaled_constant(program, 0ULL));
    const unsigned int first =
        scaled_step(program, ENGINE_RECORD_SUM, high,
                    scaled_step(program, ENGINE_RECORD_PRODUCT, positive,
                                scaled_step(program, ENGINE_RECORD_DIFFERENCE, low, high, 0u), 0u),
                    0u);
    const unsigned int second =
        scaled_step(program, ENGINE_RECORD_SUM, low,
                    scaled_step(program, ENGINE_RECORD_PRODUCT, positive,
                                scaled_step(program, ENGINE_RECORD_DIFFERENCE, high, low, 0u), 0u),
                    0u);
    const long long exponent = (long long)b - (long long)x;
    scaled_output(stage, "remainder_low", scaled_step(program, ENGINE_RECORD_PRODUCT, sign, first, 0u), exponent);
    unsigned int power = big_u;
    for (unsigned int k = 0u; k + 1u < curves; k += 1u)
    {
        power = scaled_step(program, ENGINE_RECORD_PRODUCT, power, square, 0u);
    }
    scaled_output(stage, "denominator", power, 0);
    scaled_output(stage, "square", square, -2LL * (long long)b);
    scaled_output(stage, "remainder_high", scaled_step(program, ENGINE_RECORD_PRODUCT, sign, second, 0u), exponent);
}

// the logarithm `A = ln(U / U_0) = 2 artanh(l / D)`, with `D = U + U_0`, below and above at 2^-Y.
// `2 l S / (Lambda D^(2L - 1))` reads below. Above, the rest past the last term, below
// `2 l^(2L + 1) / ((2L + 1) D^(2L - 1) (D^2 - l^2))`, adds in before the read.
// The record holds U_0, `first_bits` wide, the `terms` c_k at their widths, Lambda and 2L + 1. c_k takes the field k
// places after that of c_0
static void scaled_log_build(ScaledStage *stage, unsigned int b, unsigned int y, unsigned int first_bits,
                             const unsigned int *c_bits, unsigned int terms, unsigned int lambda_bits,
                             unsigned int odd_bits)
{
    ScaledProgram *const program = &stage->program;
    program->shared_bits = 0u;
    const unsigned int first_field = scaled_field(program, first_bits);
    const unsigned int c = first_field + 1u;
    for (unsigned int k = 0u; k < terms; k += 1u)
    {
        (void)scaled_field(program, c_bits[k]);
    }
    const unsigned int lambda_field = scaled_field(program, lambda_bits);
    const unsigned int odd_field = scaled_field(program, odd_bits);
    const unsigned int lane_index = scaled_lane(program, b);
    const unsigned int big_u =
        scaled_step(program, ENGINE_RECORD_SUM, lane_index, scaled_read(program, first_field), 0u);
    const unsigned int big_d = scaled_step(program, ENGINE_RECORD_SUM, big_u, scaled_read(program, first_field), 0u);
    const unsigned int u = scaled_step(program, ENGINE_RECORD_PRODUCT, lane_index, lane_index, 0u);
    const unsigned int v = scaled_step(program, ENGINE_RECORD_PRODUCT, big_d, big_d, 0u);
    // Horner's rule from c_(L-1) down: the step that adds c_(k-1) turns the sum by l^2 and positions c_(k-1) at D^(2(L
    // - k))
    unsigned int acc = scaled_read(program, c + terms - 1u);
    unsigned int v_power = v;
    for (unsigned int k = terms - 1u; k > 0u; k -= 1u)
    {
        const unsigned int turned = scaled_step(program, ENGINE_RECORD_PRODUCT, acc, u, 0u);
        const unsigned int positioned =
            scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_read(program, c + k - 1u), v_power, 0u);
        acc = scaled_step(program, ENGINE_RECORD_SUM, turned, positioned, 0u);
        if (k > 1u)
        {
            v_power = scaled_step(program, ENGINE_RECORD_PRODUCT, v_power, v, 0u);
        }
    }
    const unsigned int power = scaled_step(program, ENGINE_RECORD_PRODUCT, big_d, v_power, 0u);
    const unsigned int doubled = scaled_power(program, y + 1u);
    const unsigned int low =
        scaled_step(program, ENGINE_RECORD_QUOTIENT,
                    scaled_step(program, ENGINE_RECORD_PRODUCT,
                                scaled_step(program, ENGINE_RECORD_PRODUCT, lane_index, acc, 0u), doubled, 0u),
                    scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_read(program, lambda_field), power, 0u), 0u);
    unsigned int tail = lane_index;
    for (unsigned int k = 0u; k < terms; k += 1u)
    {
        tail = scaled_step(program, ENGINE_RECORD_PRODUCT, tail, u, 0u);
    }
    const unsigned int rest =
        scaled_up(program, scaled_step(program, ENGINE_RECORD_PRODUCT, tail, doubled, 0u),
                  scaled_step(program, ENGINE_RECORD_PRODUCT,
                              scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_read(program, odd_field), power, 0u),
                              scaled_step(program, ENGINE_RECORD_DIFFERENCE, v, u, 0u), 0u));
    scaled_output(stage, "low", low, -(long long)y);
    scaled_output(stage, "high",
                  scaled_step(program, ENGINE_RECORD_SUM, scaled_step(program, ENGINE_RECORD_SUM, low, rest, 0u),
                              scaled_constant(program, 1ULL), 0u),
                  -(long long)y);
}

// theta / pi at `u = U / 2^b`, below and above at 2^-Y, with Y > W. It comes from the records of the log stage as
// member 1, and from the stored constants at 2^-W:
//   - ln(U_0 / 2^b), 1 / (96 pi^2), 7 / (46080 pi^4) and 31 / (2580480 pi^6), below and above.
//   - the bound on |R_theta| / pi times u^28, above.
//
// Each field is `widths[k]` wide, in that order, and U_0 is `first_bits` wide. With `u^4 = U^4 / 16^b` and
// `ln u = ln(U_0 / 2^b) + A`, the code reads each term at 2^-Y outward.
// The terms are `u^4 (4 ln u - 1)`, the 1/8 of the cell, the three powers of 1 / u^4, and the bound past them. Each
// is a quotient by a power of two or a power of U^4
static void scaled_theta_build(ScaledStage *stage, unsigned int b, unsigned int w, unsigned int y,
                               unsigned int first_bits, const unsigned int *widths, const ScaledStage *log)
{
    ScaledProgram *const program = &stage->program;
    program->shared_bits = 0u;
    const unsigned int first_field = scaled_field(program, first_bits);
    unsigned int constant[9];
    for (unsigned int k = 0u; k < 9u; k += 1u)
    {
        constant[k] = scaled_field(program, widths[k]);
    }
    const unsigned int a_low_field = scaled_output_field(program, log, 0u);
    const unsigned int a_high_field = scaled_output_field(program, log, 1u);
    const unsigned int lane_index = scaled_lane(program, b);
    const unsigned int big_u =
        scaled_step(program, ENGINE_RECORD_SUM, lane_index, scaled_read(program, first_field), 0u);
    const unsigned int u2 = scaled_step(program, ENGINE_RECORD_PRODUCT, big_u, big_u, 0u);
    const unsigned int u4 = scaled_step(program, ENGINE_RECORD_PRODUCT, u2, u2, 0u);
    const unsigned int sixteen = scaled_power(program, 4u * b);
    const unsigned int lift = scaled_power(program, y - w);
    const unsigned int whole = scaled_power(program, y);
    // u^4 (4 ln u - 1): U^4 (4 L - 2^Y) / 16^b, L = ln(U_0 / 2^b) 2^(Y - W) + A at 2^-Y
    unsigned int ends[2];
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        const unsigned int ln_u =
            scaled_step(program, ENGINE_RECORD_SUM,
                        scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_read(program, constant[side]), lift, 0u),
                        scaled_read_before(program, (side == 0u) ? a_low_field : a_high_field), 0u);
        const unsigned int four = scaled_step(program, ENGINE_RECORD_PRODUCT, ln_u, scaled_constant(program, 4ULL), 0u);
        const unsigned int head = scaled_step(program, ENGINE_RECORD_PRODUCT, u4,
                                              scaled_step(program, ENGINE_RECORD_DIFFERENCE, four, whole, 0u), 0u);
        ends[side] = (side == 0u) ? scaled_down(program, head, sixteen) : scaled_up(program, head, sixteen);
    }
    // P / u^(4m) = P 16^(bm) 2^(Y - W) / U^(4m), m = 1, 3 and 5, and the bound at m = 7
    unsigned int over = u4;
    unsigned int under = sixteen;
    const unsigned int u8 = scaled_step(program, ENGINE_RECORD_PRODUCT, u4, u4, 0u);
    const unsigned int sixteen_two = scaled_power(program, 8u * b);
    for (unsigned int m = 0u; m < 4u; m += 1u)
    {
        if (m > 0u)
        {
            over = scaled_step(program, ENGINE_RECORD_PRODUCT, over, u8, 0u);
            under = scaled_step(program, ENGINE_RECORD_PRODUCT, under, sixteen_two, 0u);
        }
        const unsigned int scale = scaled_step(program, ENGINE_RECORD_PRODUCT, under, lift, 0u);
        if (m < 3u)
        {
            ends[0] = scaled_step(program, ENGINE_RECORD_SUM, ends[0],
                                  scaled_down(program,
                                              scaled_step(program, ENGINE_RECORD_PRODUCT,
                                                          scaled_read(program, constant[2u + 2u * m]), scale, 0u),
                                              over),
                                  0u);
            ends[1] = scaled_step(program, ENGINE_RECORD_SUM, ends[1],
                                  scaled_up(program,
                                            scaled_step(program, ENGINE_RECORD_PRODUCT,
                                                        scaled_read(program, constant[3u + 2u * m]), scale, 0u),
                                            over),
                                  0u);
            continue;
        }
        const unsigned int bound = scaled_up(
            program, scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_read(program, constant[8]), scale, 0u), over);
        ends[0] = scaled_step(program, ENGINE_RECORD_DIFFERENCE, ends[0], bound, 0u);
        ends[1] = scaled_step(program, ENGINE_RECORD_SUM, ends[1], bound, 0u);
    }
    const unsigned int eighth = scaled_power(program, y - 3u);
    scaled_output(stage, "low", scaled_step(program, ENGINE_RECORD_DIFFERENCE, ends[0], eighth, 0u), -(long long)y);
    scaled_output(stage, "high", scaled_step(program, ENGINE_RECORD_DIFFERENCE, ends[1], eighth, 0u), -(long long)y);
}

// the record of the pole, one a body, read through the index as member 0. It holds U_0, then ln n and n^(-1/2), each
// below and above at 2^-W. Then it holds B, the bound on the rest of cos at 2^-W. Each program that reads it lays it
// out alike
enum
{
    SCALED_POLE_FIRST,
    SCALED_POLE_LN_LOW,
    SCALED_POLE_LN_HIGH,
    SCALED_POLE_ROOT_LOW,
    SCALED_POLE_ROOT_HIGH,
    SCALED_POLE_BOUND,
    SCALED_POLE_FIELDS
};

static void scaled_pole_fields(ScaledProgram *program, const unsigned int *widths,
                               unsigned int fields[SCALED_POLE_FIELDS])
{
    program->shared_bits = 0u;
    for (unsigned int k = 0u; k < SCALED_POLE_FIELDS; k += 1u)
    {
        fields[k] = scaled_field(program, widths[k]);
    }
}

// the phase `phi_n = theta / pi - 2 u^4 ln n` at lane (point, n), point nu + n - 1, read at 2^-W below and above,
// and folded.
//
// The records of the theta stage bound theta / pi below and above at 2^-Y. Member 1 gives the lower end, and member
// 2 the upper. `u^4 ln n = U^4 Ln 2^(Y - W) / 16^b` at 2^-Y.
// So over 16^b, the phase at 2^-Y is `Theta 16^b - 2 U^4 Ln 2^(Y - W)`, with Theta and Ln each below and above.
// The values a and c, the quotients by `16^b 2^(Y - W)` less 1 and more 1, are below and above `phi 2^W`.
//
// cos is even and of period 2. Take the remainder of a by 2^(W + 1), and its magnitude m. Use `2^(W + 1) - m` where
// m passes 2^W, and `2^W - m` with the sign turned where m passes 2^(W - 1).
// That leaves m in [0, 2^(W - 1)], with `cos(pi a 2^-W) = s cos(pi m 2^-W)`. The outputs are `y = m^2` at 2^-2W, s,
// and c - a, which bounds `|phi - a 2^-W|` by 2^-W times it.
//
// With `fixed`, the lower end of theta / pi serves for both, an exact value. The phase is then
// `theta~ / pi - 2 u^4 ln n`, with theta~ that end times pi
static void scaled_phase_build(ScaledStage *stage, unsigned int b, unsigned int w, unsigned long long nu,
                               unsigned int lane_bits, const unsigned int *pole_widths, const ScaledStage *theta,
                               int fixed)
{
    ScaledProgram *const program = &stage->program;
    unsigned int pole[SCALED_POLE_FIELDS];
    scaled_pole_fields(program, pole_widths, pole);
    const unsigned int low_field = scaled_output_field(program, theta, 0u);
    const unsigned int high_field = scaled_output_field(program, theta, fixed ? 0u : 1u);
    const unsigned int y = (unsigned int)(-theta->exponents[0]);
    const unsigned int lane_index = scaled_lane_below(program, lane_bits);
    const unsigned int point =
        scaled_step(program, ENGINE_RECORD_QUOTIENT, lane_index, scaled_constant(program, nu), 0u);
    const unsigned int big_u =
        scaled_step(program, ENGINE_RECORD_SUM, point, scaled_read(program, pole[SCALED_POLE_FIRST]), 0u);
    const unsigned int u2 = scaled_step(program, ENGINE_RECORD_PRODUCT, big_u, big_u, 0u);
    const unsigned int sixteen = scaled_power(program, 4u * b);
    const unsigned int slope =
        scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_step(program, ENGINE_RECORD_PRODUCT, u2, u2, 0u),
                    scaled_power(program, y - w + 1u), 0u);
    const unsigned int p_low = scaled_step(
        program, ENGINE_RECORD_DIFFERENCE,
        scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_read_before(program, low_field), sixteen, 0u),
        scaled_step(program, ENGINE_RECORD_PRODUCT, slope, scaled_read(program, pole[SCALED_POLE_LN_HIGH]), 0u), 0u);
    const unsigned int p_high = scaled_step(
        program, ENGINE_RECORD_DIFFERENCE,
        scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_read_also(program, high_field), sixteen, 0u),
        scaled_step(program, ENGINE_RECORD_PRODUCT, slope, scaled_read(program, pole[SCALED_POLE_LN_LOW]), 0u), 0u);
    const unsigned int unit = scaled_step(program, ENGINE_RECORD_PRODUCT, sixteen, scaled_power(program, y - w), 0u);
    const unsigned int one = scaled_constant(program, 1ULL);
    const unsigned int a = scaled_step(program, ENGINE_RECORD_DIFFERENCE,
                                       scaled_step(program, ENGINE_RECORD_QUOTIENT, p_low, unit, 0u), one, 0u);
    const unsigned int c = scaled_step(program, ENGINE_RECORD_SUM,
                                       scaled_step(program, ENGINE_RECORD_QUOTIENT, p_high, unit, 0u), one, 0u);
    const unsigned int whole = scaled_power(program, w);
    const unsigned int period = scaled_step(program, ENGINE_RECORD_SUM, whole, whole, 0u);
    const unsigned int m = scaled_step(program, ENGINE_RECORD_ABSOLUTE,
                                       scaled_step(program, ENGINE_RECORD_REMAINDER, a, period, 0u), 0u, 0u);
    const unsigned int past_whole = scaled_above(program, m, whole);
    const unsigned int m_twice = scaled_step(program, ENGINE_RECORD_SUM, m, m, 0u);
    const unsigned int m1 =
        scaled_step(program, ENGINE_RECORD_SUM, m,
                    scaled_step(program, ENGINE_RECORD_PRODUCT, past_whole,
                                scaled_step(program, ENGINE_RECORD_DIFFERENCE, period, m_twice, 0u), 0u),
                    0u);
    const unsigned int past_half = scaled_above(program, m1, scaled_power(program, w - 1u));
    const unsigned int m1_twice = scaled_step(program, ENGINE_RECORD_SUM, m1, m1, 0u);
    const unsigned int m2 =
        scaled_step(program, ENGINE_RECORD_SUM, m1,
                    scaled_step(program, ENGINE_RECORD_PRODUCT, past_half,
                                scaled_step(program, ENGINE_RECORD_DIFFERENCE, whole, m1_twice, 0u), 0u),
                    0u);
    scaled_output(stage, "y", scaled_step(program, ENGINE_RECORD_PRODUCT, m2, m2, 0u), -2LL * (long long)w);
    scaled_output(stage, "sign",
                  scaled_step(program, ENGINE_RECORD_DIFFERENCE, one,
                              scaled_step(program, ENGINE_RECORD_SUM, past_half, past_half, 0u), 0u),
                  0);
    // c - a within W + 3 bits: its remainder by 2^(W + 1), and 2^(W + 1) more where that is not c - a itself.
    // Then a spread of 2^(W + 1) or more still bounds `|cos(pi phi) - s cos(pi m 2^-W)|` by 2 or more
    const unsigned int spread = scaled_step(program, ENGINE_RECORD_DIFFERENCE, c, a, 0u);
    const unsigned int remainder = scaled_step(program, ENGINE_RECORD_REMAINDER, spread, period, 0u);
    scaled_output(
        stage, "spread",
        scaled_step(program, ENGINE_RECORD_SUM, remainder,
                    scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_above(program, spread, remainder), period, 0u),
                    0u),
        -(long long)w);
}

// `cos(pi m 2^-W)` by its first J terms, `sum over j < J of (-1)^j k_j (y 4^-W)^j`, with `k_j = pi^(2j) / (2j)!`.
// Each k_j has a bound at 2^-W below, its magnitude in the record. The rule of Horner bounds the sum below and above
// at 2^-X, with `X = W + 16`.
// The value y is never negative, and each step reads its quotient by 4^W outward.
// The rest past J terms and the reads of the k_j, with `y 2^-2W` at max 1/4, together lie within `B 2^-W`, with B
// that of the pole record. The sign s of the phase turns the two ends, s v below and above, and its spread passes on.
//
// k_j takes the field j places after that of k_0, the first field of the program
static void scaled_cos_build(ScaledStage *stage, const unsigned int *k_bits, unsigned int terms, unsigned int w,
                             const ScaledStage *phase)
{
    ScaledProgram *const program = &stage->program;
    program->shared_bits = 0u;
    const unsigned int k = program->field_count;
    for (unsigned int j = 0u; j < terms; j += 1u)
    {
        (void)scaled_field(program, k_bits[j]);
    }
    const unsigned int y_field = scaled_output_field(program, phase, 0u);
    const unsigned int sign_field = scaled_output_field(program, phase, 1u);
    const unsigned int spread_field = scaled_output_field(program, phase, 2u);
    const unsigned int y = scaled_read_before(program, y_field);
    const unsigned int square = scaled_power(program, 2u * w);
    const unsigned int lift = scaled_power(program, 16u);
    const unsigned int zero = scaled_constant(program, 0ULL);
    // the coefficient of y^j at 2^-X, its sign (-1)^j
    auto coefficient = [&k, &lift, &program, &zero](unsigned int j) {
        const unsigned int positioned =
            scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_read(program, k + j), lift, 0u);
        return (j % 2u == 0u) ? positioned : scaled_step(program, ENGINE_RECORD_DIFFERENCE, zero, positioned, 0u);
    };
    // every partial sum is at max cosh(pi / 2) < 4 in magnitude, and its reads with it below 2^(X + 3)
    const unsigned int wide = w + 16u + 4u;
    unsigned int low = coefficient(terms - 1u);
    unsigned int high = low;
    for (unsigned int j = terms - 1u; j > 0u; j -= 1u)
    {
        const unsigned int g = coefficient(j - 1u);
        low = scaled_wrap(
            program,
            scaled_step(program, ENGINE_RECORD_SUM,
                        scaled_down(program, scaled_step(program, ENGINE_RECORD_PRODUCT, low, y, 0u), square), g, 0u),
            wide);
        high = scaled_wrap(
            program,
            scaled_step(program, ENGINE_RECORD_SUM,
                        scaled_up(program, scaled_step(program, ENGINE_RECORD_PRODUCT, high, y, 0u), square), g, 0u),
            wide);
    }
    const unsigned int sign = scaled_read_before(program, sign_field);
    const unsigned int positive = scaled_above(program, sign, zero);
    const unsigned int first =
        scaled_step(program, ENGINE_RECORD_SUM, high,
                    scaled_step(program, ENGINE_RECORD_PRODUCT, positive,
                                scaled_step(program, ENGINE_RECORD_DIFFERENCE, low, high, 0u), 0u),
                    0u);
    const unsigned int second =
        scaled_step(program, ENGINE_RECORD_SUM, low,
                    scaled_step(program, ENGINE_RECORD_PRODUCT, positive,
                                scaled_step(program, ENGINE_RECORD_DIFFERENCE, high, low, 0u), 0u),
                    0u);
    const long long x = (long long)w + 16LL;
    scaled_output(stage, "low", scaled_step(program, ENGINE_RECORD_PRODUCT, sign, first, 0u), -x);
    scaled_output(stage, "high", scaled_step(program, ENGINE_RECORD_PRODUCT, sign, second, 0u), -x);
    scaled_output(stage, "spread", scaled_read_before(program, spread_field), phase->exponents[2]);
}

// the term `n^(-1/2) cos(pi phi_n)`, below where `side` is 0 and above where it is 1, at 2^-(X + W). It reads the
// record of the pole as member 0, and that of the cos stage as member 1.
// `cos(pi phi)` lies within `(B + 4 (c - a)) 2^-W` of s v, with pi below 4, and s v between the two ends of the cos
// stage.
// The product with [r_lo, r_hi] takes r_hi at a lower end below zero, and r_lo at one above. At an upper end, it is
// the other way
static void scaled_term_build(ScaledStage *stage, unsigned int side, unsigned int w, const unsigned int *pole_widths,
                              const ScaledStage *cos)
{
    ScaledProgram *const program = &stage->program;
    unsigned int pole[SCALED_POLE_FIELDS];
    scaled_pole_fields(program, pole_widths, pole);
    const unsigned int cos_field = scaled_output_field(program, cos, (side == 0u) ? 0u : 1u);
    const unsigned int spread_field = scaled_output_field(program, cos, 2u);
    const long long x = -cos->exponents[0];
    const unsigned int extra =
        scaled_step(program, ENGINE_RECORD_PRODUCT,
                    scaled_step(program, ENGINE_RECORD_SUM, scaled_read(program, pole[SCALED_POLE_BOUND]),
                                scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_read_before(program, spread_field),
                                            scaled_constant(program, 4ULL), 0u),
                                0u),
                    scaled_power(program, (unsigned int)(x - (long long)w)), 0u);
    const unsigned int centre = scaled_read_before(program, cos_field);
    const unsigned int root_low = scaled_read(program, pole[SCALED_POLE_ROOT_LOW]);
    const unsigned int root_high = scaled_read(program, pole[SCALED_POLE_ROOT_HIGH]);
    const unsigned int zero = scaled_constant(program, 0ULL);
    const unsigned int span = scaled_step(program, ENGINE_RECORD_DIFFERENCE, root_high, root_low, 0u);
    const unsigned int end =
        scaled_step(program, (side == 0u) ? ENGINE_RECORD_DIFFERENCE : ENGINE_RECORD_SUM, centre, extra, 0u);
    const unsigned int turn = scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_above(program, end, zero), span, 0u);
    const unsigned int root = (side == 0u) ? scaled_step(program, ENGINE_RECORD_DIFFERENCE, root_high, turn, 0u)
                                           : scaled_step(program, ENGINE_RECORD_SUM, root_low, turn, 0u);
    scaled_output(stage, (side == 0u) ? "lower" : "upper", scaled_step(program, ENGINE_RECORD_PRODUCT, end, root, 0u),
                  -(x + (long long)w));
}

// Z at the point against zero: `Z = 2 sum + R` and `|Z - 2 sum - R| < G + E_r`. Here
// `G = d_K t^(-(2K + 3) / 4)` at max `d_K (2 pi nu^2)^(-(2K + 3) / 4)` over the cell (Gabcke's thesis, Satz 3.2.2,
// for t >= 200). E_r is the bound on the coefficient reads of the curves. The two together are `B 2^-W`, with B that
// of the shared record.
//
// With `D = U^(2K + 1)` and `R = r 2^least / D`, take the sums at 2^-S, and e the least of -S + 1, least and -W.
// Then `Z D 2^-e` is an integer: `2 sum D 2^(-S + 1 - e) + r 2^(least - e) -+ B D 2^(-W - e)`.
// `Z > 0` where `sum_lo D 2^(-S + 1 - e) > T_lo 2^c`. `Z < 0` where `T_hi 2^c > sum_hi D 2^(-S + 1 - e)`.
// Here c is the lesser of least - e and -W - e, with `T_lo = B D 2^(-W - e - c) - r 2^(least - e - c)` and
// `T_hi = -(B D 2^(-W - e - c) + r 2^(least - e - c))`.
//
// Each side sums before the code puts a power of two on it, and the verdict puts 2^c on where it compares. The
// tolerance gives T_lo where `side` is 0, with D, and T_hi where it is 1.
// It reads the records of the remainder as member 1: r is the lower end for T_lo, and the upper end for T_hi
static void scaled_tolerance_build(ScaledStage *stage, unsigned int side, unsigned int bound_bits,
                                   const ScaledStage *curves, long long least_shift, long long bound_shift)
{
    ScaledProgram *const program = &stage->program;
    program->shared_bits = 0u;
    const unsigned int bound_field = scaled_field(program, bound_bits);
    const unsigned int remainder_field = scaled_output_field(program, curves, (side == 0u) ? 0u : 3u);
    const unsigned int denominator_field = scaled_output_field(program, curves, 1u);
    const unsigned int den = scaled_read_before(program, denominator_field);
    const unsigned int bound =
        scaled_step(program, ENGINE_RECORD_PRODUCT,
                    scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_read(program, bound_field), den, 0u),
                    scaled_power(program, (unsigned int)bound_shift), 0u);
    const unsigned int r = scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_read_before(program, remainder_field),
                                       scaled_power(program, (unsigned int)least_shift), 0u);
    const unsigned int side_value = (side == 0u)
                                        ? scaled_step(program, ENGINE_RECORD_DIFFERENCE, bound, r, 0u)
                                        : scaled_step(program, ENGINE_RECORD_DIFFERENCE, scaled_constant(program, 0ULL),
                                                      scaled_step(program, ENGINE_RECORD_SUM, bound, r, 0u), 0u);
    scaled_output(stage, (side == 0u) ? "low" : "high", side_value, 0);
    scaled_output(stage, "denominator", scaled_read_before(program, denominator_field), 0);
}

// one side of the sign of Z at the point. Member 0 is the term sums below and above, one body a point, `sum_bits`
// wide each and `sum_stride` bits apart. Member 1 is the tolerance of `side`, with 2^c on it and 2^(-S + 1 - e) on the
// sum.
// Where `side` is 0, the output is [Z > 0]. Where it is 1, member 2 is the records of that side, and the output is
// the sign: 1, -1, or 0 where neither is true
static void scaled_verdict_build(ScaledStage *stage, unsigned int side, unsigned int sum_bits, unsigned int sum_stride,
                                 long long sum_shift, long long common_shift, const ScaledStage *tolerance,
                                 const ScaledStage *above)
{
    ScaledProgram *const program = &stage->program;
    const unsigned int sum_field = scaled_member_field(program, sum_bits, side * sum_stride);
    program->shared_bits = 2u * sum_stride;
    const unsigned int tolerance_field = scaled_output_field(program, tolerance, 0u);
    const unsigned int den_field = scaled_output_field(program, tolerance, 1u);
    const unsigned int scaled_side =
        scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_read_before(program, tolerance_field),
                    scaled_power(program, (unsigned int)common_shift), 0u);
    const unsigned int sum = scaled_step(program, ENGINE_RECORD_PRODUCT,
                                         scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_read(program, sum_field),
                                                     scaled_read_before(program, den_field), 0u),
                                         scaled_power(program, (unsigned int)sum_shift), 0u);
    if (side == 0u)
    {
        scaled_output(stage, "above", scaled_above(program, sum, scaled_side), 0);
        return;
    }
    const unsigned int above_field = scaled_output_field(program, above, 0u);
    const unsigned int below = scaled_above(program, scaled_side, sum);
    scaled_output(stage, "sign",
                  scaled_step(program, ENGINE_RECORD_DIFFERENCE, scaled_read_also(program, above_field), below, 0u), 0);
}

// a sign change between points next to each other. It is 1 where the verdicts at points l and l + 1, members 1 and 2,
// have opposite signs. It is 0 where either is 0, or they agree
static void scaled_change_build(ScaledStage *stage, const ScaledStage *verdict)
{
    ScaledProgram *const program = &stage->program;
    program->shared_bits = 0u;
    scaled_field(program, 1u);
    const unsigned int sign_field = scaled_output_field(program, verdict, 0u);
    const unsigned int product = scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_read_before(program, sign_field),
                                             scaled_read_also(program, sign_field), 0u);
    scaled_output(stage, "change", scaled_above(program, scaled_constant(program, 0ULL), product), 0);
}

// the clock at the point: theta / pi read at 2^-W below and above. These are the quotients of the ends of theta / pi at
// 2^-Y by 2^(Y - W), less 1 and more 1. They come from the records of the theta stage as members 1 and 2. Also
// U^4 at 4^-2b
static void scaled_clock_build(ScaledStage *stage, unsigned int b, unsigned int w, unsigned int first_bits,
                               const ScaledStage *theta)
{
    ScaledProgram *const program = &stage->program;
    program->shared_bits = 0u;
    const unsigned int first_field = scaled_field(program, first_bits);
    const unsigned int low_field = scaled_output_field(program, theta, 0u);
    const unsigned int high_field = scaled_output_field(program, theta, 1u);
    const unsigned int unit = scaled_power(program, (unsigned int)(-theta->exponents[0]) - w);
    const unsigned int one = scaled_constant(program, 1ULL);
    scaled_output(
        stage, "low",
        scaled_step(program, ENGINE_RECORD_DIFFERENCE,
                    scaled_step(program, ENGINE_RECORD_QUOTIENT, scaled_read_before(program, low_field), unit, 0u), one,
                    0u),
        -(long long)w);
    scaled_output(
        stage, "high",
        scaled_step(program, ENGINE_RECORD_SUM,
                    scaled_step(program, ENGINE_RECORD_QUOTIENT, scaled_read_also(program, high_field), unit, 0u), one,
                    0u),
        -(long long)w);
    const unsigned int big_u =
        scaled_step(program, ENGINE_RECORD_SUM, scaled_lane(program, b), scaled_read(program, first_field), 0u);
    const unsigned int square = scaled_step(program, ENGINE_RECORD_PRODUCT, big_u, big_u, 0u);
    scaled_output(stage, "fourth", scaled_step(program, ENGINE_RECORD_PRODUCT, square, square, 0u),
                  -4LL * (long long)b);
}

// the sums of Turing over the cell, one lane a step i from point i to i + 1. Member 0 is the change at the step, and
// members 1 and 2 the clock at points i and i + 1. `d_i = x^2 at i + 1 less x^2 at i`, with `x^2 = U^4 / 16^b`.
//   - below point a, the window under N at point a: d_i Theta_i below, and at a change, U_i^4 and 1.
//   - from point e on, the window over N at point e: d_i Theta_(i + 1) above, and at a change, U_(i + 1)^4 and 1.
//   - between them, the changes alone.
static void scaled_turing_build(ScaledStage *stage, unsigned int lane_bits, unsigned long long a, unsigned long long e,
                                const ScaledStage *change, const ScaledStage *clock)
{
    ScaledProgram *const program = &stage->program;
    program->shared_bits = 0u;
    const unsigned int change_field = scaled_output_field(program, change, 0u);
    program->shared_bits = change->layout.out_limbs * 32u;
    const unsigned int low_field = scaled_output_field(program, clock, 0u);
    const unsigned int high_field = scaled_output_field(program, clock, 1u);
    const unsigned int fourth_field = scaled_output_field(program, clock, 2u);
    const unsigned int lane_index = scaled_lane_below(program, lane_bits);
    const unsigned int below = scaled_above(program, scaled_constant(program, a), lane_index);
    const unsigned int past = scaled_above(program, lane_index, scaled_constant(program, e - 1ULL));
    const unsigned int one = scaled_constant(program, 1ULL);
    const unsigned int between = scaled_step(program, ENGINE_RECORD_DIFFERENCE,
                                             scaled_step(program, ENGINE_RECORD_DIFFERENCE, one, below, 0u), past, 0u);
    const unsigned int changed = scaled_read(program, change_field);
    const unsigned int here = scaled_read_before(program, fourth_field);
    const unsigned int next = scaled_read_also(program, fourth_field);
    const unsigned int step = scaled_step(program, ENGINE_RECORD_DIFFERENCE, next, here, 0u);
    const long long w = -clock->exponents[0];
    const long long x = clock->exponents[2];
    const unsigned int changed_below = scaled_step(program, ENGINE_RECORD_PRODUCT, below, changed, 0u);
    const unsigned int changed_past = scaled_step(program, ENGINE_RECORD_PRODUCT, past, changed, 0u);
    scaled_output(
        stage, "below_theta",
        scaled_step(program, ENGINE_RECORD_PRODUCT, below,
                    scaled_step(program, ENGINE_RECORD_PRODUCT, step, scaled_read_before(program, low_field), 0u), 0u),
        x - w);
    scaled_output(stage, "below_zeros", scaled_step(program, ENGINE_RECORD_PRODUCT, changed_below, here, 0u), x);
    scaled_output(stage, "below_count", changed_below, 0);
    scaled_output(
        stage, "past_theta",
        scaled_step(program, ENGINE_RECORD_PRODUCT, past,
                    scaled_step(program, ENGINE_RECORD_PRODUCT, step, scaled_read_also(program, high_field), 0u), 0u),
        x - w);
    scaled_output(stage, "past_zeros", scaled_step(program, ENGINE_RECORD_PRODUCT, changed_past, next, 0u), x);
    scaled_output(stage, "past_count", changed_past, 0);
    scaled_output(stage, "between_count", scaled_step(program, ENGINE_RECORD_PRODUCT, between, changed, 0u), 0);
}

// `bits` of a two's complement value, its magnitude's `count` limbs given, positioned into the record at `offset`. The
// code takes the complement of each limb as the bits reach it, with the carry of the limb before
static void scaled_put(unsigned int *record, unsigned int offset, unsigned int bits, const unsigned int *limbs,
                       unsigned int count, long long sign)
{
    unsigned long long carry = 1ULL;
    unsigned int word = 0u;
    for (unsigned int bit = 0u; bit < bits; bit += 1u)
    {
        if ((bit % 32u) == 0u)
        {
            const unsigned int at = bit / 32u;
            word = (at < count) ? limbs[at] : 0u;
            if (sign < 0)
            {
                carry += (unsigned long long)(unsigned int)~word;
                word = (unsigned int)carry;
                carry >>= 32u;
            }
        }
        const unsigned int to = offset + bit;
        const unsigned int value = (word >> (bit % 32u)) & 1u;
        record[to / 32u] = (record[to / 32u] & ~(1u << (to % 32u))) | (value << (to % 32u));
    }
}

// a cell of `count` words of the temporary tier, cleared, in place of the one at `cell`, and its count. A count of 0
// takes no cell
static void scaled_words_taken(unsigned int **cell, unsigned long long *held, unsigned long long count)
{
    scaled_released(*cell);
    *cell = (count != 0ULL) ? (unsigned int *)scaled_cleared(count, EMBED_SIZEOF(unsigned int), 1) : EMBED_NULL;
    *held = (*cell != EMBED_NULL) ? count : 0ULL;
}

// the shared record a copy of `count` words
static void scaled_shared_copied(ScaledStage *stage, const unsigned int *words, unsigned long long count)
{
    scaled_words_taken(&stage->shared, &stage->shared_count, count);
    if (stage->shared_count != 0ULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = stage->shared, .src = words,
                   .bytes = stage->shared_count * EMBED_SIZEOF(unsigned int));
    }
}

// the index a cell of `count` words, cleared, which the caller fills. A pool that cannot meet it stops the program
static void scaled_index_taken(ScaledStage *stage, unsigned long long count)
{
    scaled_words_taken(&stage->index, &stage->index_count, count);
    if (stage->index_count != count)
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "  exact_zeta_scaled: the pool cannot meet the index of ");
            mmgr_line_decimal(&error_line, (embed_u64)(count), 1u);
            mmgr_line_put(&error_line, " words of the ");
            mmgr_line_put(&error_line, stage->name);
            mmgr_line_put(&error_line, " stage\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        platform_process_ended(1);
    }
}

// the outputs that the device sums over each run of `group` lanes, `count` of them, at max SCALED_SUMMED
static void scaled_summed(ScaledStage *stage, const unsigned int *outputs, unsigned int count)
{
    stage->summed_count = (count < SCALED_SUMMED) ? count : SCALED_SUMMED;
    for (unsigned int at = 0u; at < stage->summed_count; at += 1u)
    {
        stage->summed[at] = outputs[at];
    }
}

// the record that holds the fields of a stage, sized to them
static void scaled_open_shared(ScaledStage *stage)
{
    scaled_words_taken(&stage->shared, &stage->shared_count, (stage->program.shared_bits + 31u) / 32u + 1u);
}

// The limbs of a whole number off the device at max. The widest is a d of the curves at 1024 coefficients a curve,
// about 27200 bits. A wider value stops the program with its width
#define SCALED_WIDE_LIMBS 1024u

// a whole number off the device: its magnitude's `count` limbs, least significant first, and its sign
typedef struct
{
    unsigned int limbs[SCALED_WIDE_LIMBS];
    unsigned int count;
    long long sign;
} ScaledWide;

// the records of the poles, one a body, laid out as scaled_pole_fields lays them out in the program of the stage.
// They hold U_0, four values a pole, and B
static void scaled_pole_records(ScaledStage *stage, const ScaledWide &first, const ScaledWide &bound,
                                const ScaledWide *values, unsigned long long value_count)
{
    const ScaledProgram *const program = &stage->program;
    const unsigned int limbs = stage->shared_limbs;
    const unsigned long long poles = value_count / 4ULL;
    scaled_words_taken(&stage->shared, &stage->shared_count, poles * limbs);
    // a pool that cannot meet the records leaves the stage with none, and its sweep fails
    if (stage->shared_count != (unsigned long long)poles * limbs)
    {
        return;
    }
    for (embed_word n = 0u; n < poles; n += 1u)
    {
        // each field ends inside the `limbs` limbs of its record. The code writes it in place
        unsigned int *const record = &stage->shared[n * limbs];
        scaled_put(record, program->field_offset[SCALED_POLE_FIRST], program->field_bits[SCALED_POLE_FIRST],
                   first.limbs, first.count, first.sign);
        for (unsigned int k = 0u; k < 4u; k += 1u)
        {
            const ScaledWide *const value = &values[4u * n + k];
            scaled_put(record, program->field_offset[SCALED_POLE_LN_LOW + k],
                       program->field_bits[SCALED_POLE_LN_LOW + k], value->limbs, value->count, value->sign);
        }
        scaled_put(record, program->field_offset[SCALED_POLE_BOUND], program->field_bits[SCALED_POLE_BOUND],
                   bound.limbs, bound.count, bound.sign);
    }
}

static void scaled_open_stage(ScaledStage *stage, const char *name)
{
    stage->name = name;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &stage->program, .bytes = EMBED_SIZEOF(stage->program), .val = 0);
    stage->outputs = EMBED_NULL;
    stage->names = EMBED_NULL;
    stage->exponents = EMBED_NULL;
    stage->output_count = 0u;
    stage->output_room = 0u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &stage->key, .bytes = EMBED_SIZEOF(stage->key), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &stage->layout, .bytes = EMBED_SIZEOF(stage->layout), .val = 0);
    stage->record = EMBED_NULL;
    stage->same = 0;
    stage->shared = EMBED_NULL;
    stage->shared_count = 0ULL;
    stage->records = EMBED_NULL;
    stage->record_count = 0ULL;
    stage->shared_limbs = 0u;
    stage->before_stage = EMBED_NULL;
    stage->before_table = EMBED_NULL;
    stage->before_limbs = 0u;
    stage->also_stage = EMBED_NULL;
    stage->also_table = EMBED_NULL;
    stage->also_limbs = 0u;
    stage->index = EMBED_NULL;
    stage->index_count = 0ULL;
    stage->group = 0ULL;
    stage->summed_count = 0u;
    for (unsigned int at = 0u; at < SCALED_SUMMED; at += 1u)
    {
        stage->sum_limbs[at] = 0u;
        stage->sums[at] = EMBED_NULL;
        stage->sum_count[at] = 0ULL;
    }
    stage->sums_same = 1;
}

// the members a stage's program reads
static unsigned int scaled_members(const ScaledStage *stage)
{
    const int also = (stage->also_stage != EMBED_NULL) || (stage->also_table != EMBED_NULL);
    const int before = (stage->before_stage != EMBED_NULL) || (stage->before_table != EMBED_NULL);
    return also ? 3u : before ? 2u : 1u;
}

// the words of a table, and their count
static const unsigned int *scaled_table_words(const struct ScaledTableTag *table, unsigned long long *count);

// the words that member 1 or 2 of a stage reads, and their count: the records of a stage, the words of a table, or
// none
static const unsigned int *scaled_member_words(const ScaledStage *from, const struct ScaledTableTag *table,
                                               unsigned long long *count)
{
    *count = 0ULL;
    if (from != EMBED_NULL)
    {
        *count = from->record_count;
        return from->records;
    }
    return (table != EMBED_NULL) ? scaled_table_words(table, count) : EMBED_NULL;
}

// imprints and arranges a stage's program, and reports where the imprint stops when it does
static int scaled_position(SimResults *job, ScaledStage *stage, EngineError *error)
{
    ScaledProgram *const program = &stage->program;
    const unsigned int fields = program->field_count;
    // a program whose cells do not hold its steps, fields and outputs fails the imprint
    const int built = (program->steps != EMBED_NULL) && !program->full;
    const KeymathRecordRequest encode = {
        program->steps, program->count,      program->field_bits, fields, scaled_members(stage),
        stage->outputs, stage->output_count, EMBED_NULL,          0u,     &stage->key,
        error};
    int ok = built && (keymath_record_encode(&encode) != KEYMATH_ERROR);
    if (built && !ok)
    {
        const EngineRecordStep *const first = program->steps;
        const EngineRecordStep *const last = first + program->count;
        const EngineRecordStep *const at = (const EngineRecordStep *)error->evacaddr;
        const long long step = ((at >= first) && (at < last)) ? (long long)(at - first) : -1;
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "  exact_zeta_scaled: the ");
            mmgr_line_put(&error_line, stage->name);
            mmgr_line_put(&error_line, " imprint errors, site ");
            mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(error->site), 1u);
            mmgr_line_put(&error_line, ", at step ");
            mmgr_line_decimal_signed(&error_line, (embed_i64)(step));
            mmgr_line_put(&error_line, " of ");
            mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(program->count), 1u);
            mmgr_line_put(&error_line, ", operation ");
            mmgr_line_decimal_signed(&error_line, (embed_i64)(int)((step >= 0) ? (int)at->operation : -1));
            mmgr_line_put(&error_line, " left ");
            mmgr_line_decimal(&error_line, (embed_u64)(unsigned)((step >= 0) ? at->left : 0u), 1u);
            mmgr_line_put(&error_line, " right ");
            mmgr_line_decimal(&error_line, (embed_u64)(unsigned)((step >= 0) ? at->right : 0u), 1u);
            mmgr_line_put(&error_line, "\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
    }
    scaled_check(job, ok, "keymath imprints the ", stage->name, " program");
    stage->shared_limbs = (program->shared_bits + 31u) / 32u;
    unsigned int in_limbs[ENGINE_RECORD_MEMBERS_MAX] = {stage->shared_limbs, stage->before_limbs, stage->also_limbs};
    const KeyScheduleRecordRequest position = {&stage->key, program->field_offset, fields, in_limbs,
                                               1,           &stage->layout,        error};
    const int positioned = ok && (key_schedule_record_layout(&position) != KEY_SCHEDULE_ERROR);
    if (ok && !positioned)
    {
        const char *const end = (error->evacaddr == (embed_word)&stage->key)         ? "the register file"
                                : (error->evacaddr == (embed_word)stage->key.output) ? "the outputs"
                                                                                     : "a step";
        const long long step =
            (end[0] == 'a') ? (long long)((const EngineRecordTerm *)error->evacaddr - stage->key.term) : -1;
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "  exact_zeta_scaled: the ");
            mmgr_line_put(&error_line, stage->name);
            mmgr_line_put(&error_line, " layout ends at ");
            mmgr_line_put(&error_line, end);
            mmgr_line_put(&error_line, ", step ");
            mmgr_line_decimal_signed(&error_line, (embed_i64)(step));
            mmgr_line_put(&error_line, " of ");
            mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(program->count), 1u);
            mmgr_line_put(&error_line, "\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        // the limbs live at each step, a register live from its step to its last reader and an output to the end
        const unsigned int steps = stage->key.steps;
        // the last reader of each step, in a cell of the temporary tier that the report gives back. A pool that
        // cannot meet it gives a report of the step alone
        unsigned int *const last = (unsigned int *)scaled_cleared(steps, EMBED_SIZEOF(unsigned int), 1);
        for (unsigned int at = 0u; (last != EMBED_NULL) && (at < steps); at += 1u)
        {
            last[at] = at;
            const EngineRecordTerm *const term = &stage->key.term[at];
            const int reads = (term->operation != ENGINE_RECORD_FIELD) &&
                              (term->operation != ENGINE_RECORD_FIELD_SIGNED) &&
                              (term->operation != ENGINE_RECORD_CONSTANT) && (term->operation != ENGINE_RECORD_LANE);
            if (reads)
            {
                last[term->left] = at;
                last[term->right] = (term->operation == ENGINE_RECORD_ABSOLUTE) ? last[term->right] : at;
            }
        }
        for (unsigned int at = 0u; (last != EMBED_NULL) && (at < stage->key.outputs); at += 1u)
        {
            last[stage->key.output[at]] = steps;
        }
        unsigned long long peak = 0ULL;
        unsigned int peak_at = 0u;
        for (unsigned int at = 0u; (last != EMBED_NULL) && (at < steps); at += 1u)
        {
            unsigned long long live = 0ULL;
            for (unsigned int from = 0u; from <= at; from += 1u)
            {
                live += (last[from] >= at) ? (stage->key.term[from].bits + 31u) / 32u : 0u;
            }
            peak_at = (live > peak) ? at : peak_at;
            peak = (live > peak) ? live : peak;
        }
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "  exact_zeta_scaled: ");
            mmgr_line_decimal(&error_line, (embed_u64)(peak), 1u);
            mmgr_line_put(&error_line, " limbs live at step ");
            mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(peak_at), 1u);
            mmgr_line_put(&error_line, ", the widest:");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        for (unsigned int from = 0u; (last != EMBED_NULL) && (from <= peak_at); from += 1u)
        {
            if ((last[from] >= peak_at) && (stage->key.term[from].bits > 256u))
            {
                {
                    char error_text[512];
                    VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
                    mmgr_line_put(&error_line, " step ");
                    mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(from), 1u);
                    mmgr_line_put(&error_line, " op ");
                    mmgr_line_decimal_signed(&error_line, (embed_i64)(int)((int)stage->key.term[from].operation));
                    mmgr_line_put(&error_line, " ");
                    mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(stage->key.term[from].bits), 1u);
                    mmgr_line_put(&error_line, " bits;");
                    platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
                }
            }
        }
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        scaled_released(last);
    }
    ok = positioned;
    scaled_check(job, ok, "the scheduler positions the ", stage->name, " program out");
    // a shared record of one record, or of none, holds exactly one record of `shared_limbs` limbs, zeros past its words
    if (stage->shared_count <= stage->shared_limbs + 1ULL)
    {
        if (stage->shared_count >= stage->shared_limbs)
        {
            stage->shared_count = stage->shared_limbs;
        }
        else
        {
            unsigned int *held = stage->shared;
            const unsigned long long held_count = stage->shared_count;
            stage->shared = EMBED_NULL;
            scaled_words_taken(&stage->shared, &stage->shared_count, stage->shared_limbs);
            if ((stage->shared_count != 0ULL) && (held_count != 0ULL))
            {
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = stage->shared, .src = held,
                           .bytes = held_count * EMBED_SIZEOF(unsigned int));
            }
            scaled_released(held);
        }
    }
    return ok;
}

// a device copy of `count` words, or EMBED_NULL where there are none or the copy fails
static unsigned int *scaled_upload(const unsigned int *values, unsigned long long count, int *ok)
{
    unsigned int *out = EMBED_NULL;
    if ((values == EMBED_NULL) || (count == 0ULL) || !*ok)
    {
        return EMBED_NULL;
    }
    *ok = (platform_device_room_taken(count * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, 1,
                                      (void **)&out)) &&
          (platform_device_crossed_into(out, values, count * EMBED_SIZEOF(unsigned int)));
    return out;
}

// the limbs a sum of output `at` over a run of `group` lanes takes: the output's bits and the group's beside them
static unsigned int scaled_sum_limbs(const ScaledStage *stage, unsigned int at)
{
    unsigned int group_bits = 0u;
    while ((stage->group >> group_bits) != 0ULL)
    {
        group_bits += 1u;
    }
    return (stage->layout.step_table[stage->outputs[at]].out_bits + group_bits + 31u) / 32u + 1u;
}

// loads a stage onto the device, runs every lane, and checks the host's first `checked` records against the device's
static int scaled_sweep(SimResults *job, ScaledStage *stage, unsigned long long lanes, unsigned long long checked,
                        EngineError *error)
{
    const char *const name = stage->name;
    int ok = (stage->record != EMBED_NULL) || (cycle_record_load(&stage->layout, &stage->record, error) != CYCLE_ERROR);
    scaled_check(job, ok, "the ", name, " program loads onto the device");
    const unsigned int out_limbs = stage->layout.out_limbs;
    // each member's words and their count as the sweep finds them: member 0 the shared record, members 1 and 2 what
    // the stage reads, where it reads them
    const unsigned int *in[3] = {stage->shared, EMBED_NULL, EMBED_NULL};
    unsigned long long in_count[3] = {stage->shared_count, 0ULL, 0ULL};
    in[1] = scaled_member_words(stage->before_stage, stage->before_table, &in_count[1]);
    in[2] = scaled_member_words(stage->also_stage, stage->also_table, &in_count[2]);
    const int present[3] = {1, (stage->before_stage != EMBED_NULL) || (stage->before_table != EMBED_NULL),
                            (stage->also_stage != EMBED_NULL) || (stage->also_table != EMBED_NULL)};
    const unsigned int in_limbs[3] = {stage->shared_limbs, stage->before_limbs, stage->also_limbs};
    unsigned int *device_in[3] = {EMBED_NULL, EMBED_NULL, EMBED_NULL};
    unsigned long long bodies[3] = {0ULL, 0ULL, 0ULL};
    for (unsigned int member = 0u; member < 3u; member += 1u)
    {
        device_in[member] = scaled_upload(in[member], in_count[member], &ok);
        bodies[member] = (present[member] && (in_limbs[member] > 0u)) ? in_count[member] / in_limbs[member] : 0ULL;
    }
    unsigned int *const device_index = scaled_upload(stage->index, stage->index_count, &ok);
    unsigned int *device_out = EMBED_NULL;
    ok = ok && (platform_device_room_taken(lanes * out_limbs * EMBED_SIZEOF(unsigned int),
                                           platform_place_g_program_owner, 1, (void **)&device_out));
    const CycleRecordRunRequest run = {stage->record,
                                       {device_in[0], device_in[1], device_in[2]},
                                       {bodies[0], bodies[1], bodies[2]},
                                       device_index,
                                       lanes,
                                       device_out,
                                       error};
    // the code reports a run that the device does not finish, and runs it once more. It checks its records against
    // those of the host either way
    int ran = ok && (cycle_record_run(&run) == (long)lanes);
    if (ok && !ran)
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "  exact_zeta_scaled: the ");
            mmgr_line_put(&error_line, name);
            mmgr_line_put(&error_line, " program over ");
            mmgr_line_decimal(&error_line, (embed_u64)(lanes), 1u);
            mmgr_line_put(&error_line, " lanes did not finish on the device: type ");
            mmgr_line_decimal_signed(&error_line, (embed_i64)(int)((int)error->type));
            mmgr_line_put(&error_line, ", status ");
            mmgr_line_decimal_signed(&error_line, (embed_i64)(int)(error->status));
            mmgr_line_put(&error_line, ", site ");
            mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(error->site), 1u);
            mmgr_line_put(&error_line, "\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        ran = cycle_record_run(&run) == (long)lanes;
    }
    ok = ok && ran;
    scaled_check(job, ok, "every lane runs the ", name, " program on the device");
    const unsigned long long record_count = ok ? lanes * out_limbs : 0ULL;
    scaled_words_taken(&stage->records, &stage->record_count, record_count);
    ok = ok && (stage->record_count == record_count) &&
         (platform_device_crossed_out(stage->records, device_out, stage->record_count * EMBED_SIZEOF(unsigned int)));
    // the host's run of the first `checked` lanes, in a cell of the temporary tier that the sweep gives back
    const unsigned long long host_count = checked * out_limbs;
    unsigned int *const host_out = (unsigned int *)scaled_cleared(host_count, EMBED_SIZEOF(unsigned int), 1);
    const CycleRecordHostRequest host = {&stage->layout,
                                         {in[0], in[1], in[2]},
                                         {bodies[0], bodies[1], bodies[2]},
                                         stage->index,
                                         checked,
                                         host_out,
                                         error,
                                         0ULL};
    stage->same = ok && (host_out != EMBED_NULL) && (cycle_record_run_host(&host) == (long)checked) &&
                  (EMBED_CALL(memor.cmp, MemoriaCfg, .src = host_out, .other = stage->records,
                              .bytes = host_count * EMBED_SIZEOF(unsigned int)) == 0);
    scaled_released(host_out);
    scaled_check(job, stage->same, "the host's ", name, " records equal the device's word for word");
    // each summed output over each run of `group` lanes, on the device, and the same sums over the host's copy
    for (unsigned int at = 0u; at < SCALED_SUMMED; at += 1u)
    {
        scaled_words_taken(&stage->sums[at], &stage->sum_count[at], 0ULL);
        stage->sum_limbs[at] = 0u;
    }
    for (unsigned int at = 0u; ok && (at < stage->summed_count); at += 1u)
    {
        const DeviceRecordStep *const place = &stage->layout.step_table[stage->outputs[stage->summed[at]]];
        stage->sum_limbs[at] = scaled_sum_limbs(stage, stage->summed[at]);
        const unsigned long long size = (lanes / stage->group) * stage->sum_limbs[at];
        scaled_words_taken(&stage->sums[at], &stage->sum_count[at], size);
        unsigned int *const host_sums = (unsigned int *)scaled_cleared(size, EMBED_SIZEOF(unsigned int), 1);
        const CycleRecordSumRequest device_sum = {
            device_out,           lanes,           stage->group, out_limbs, place->out_offset, place->out_bits,
            stage->sum_limbs[at], stage->sums[at], error};
        const CycleRecordSumRequest host_sum = {
            stage->records,       lanes,     stage->group, out_limbs, place->out_offset, place->out_bits,
            stage->sum_limbs[at], host_sums, error};
        ok = (stage->sum_count[at] == size) && (host_sums != EMBED_NULL) &&
             (cycle_record_sum(&device_sum) != CYCLE_ERROR) && (cycle_record_sum_host(&host_sum) != CYCLE_ERROR);
        stage->sums_same = stage->sums_same && ok &&
                           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = host_sums, .other = stage->sums[at],
                                       .bytes = size * EMBED_SIZEOF(unsigned int)) == 0);
        scaled_released(host_sums);
    }
    if (stage->summed_count != 0u)
    {
        scaled_check(job, ok && stage->sums_same, "the device's sums of the ", name,
                     " records over each point equal the host's");
    }
    for (unsigned int member = 0u; member < 3u; member += 1u)
    {
        platform_device_given(device_in[member], platform_place_g_program_owner);
    }
    platform_device_given(device_index, platform_place_g_program_owner);
    platform_device_given(device_out, platform_place_g_program_owner);
    return ok;
}

static void scaled_release(ScaledStage *stage)
{
    if (stage->record != EMBED_NULL)
    {
        cycle_record_release(stage->record);
    }
    key_schedule_record_release(&stage->layout);
    keymath_record_release(&stage->key);
    scaled_program_released(stage);
    scaled_words_taken(&stage->shared, &stage->shared_count, 0ULL);
    scaled_words_taken(&stage->records, &stage->record_count, 0ULL);
    scaled_words_taken(&stage->index, &stage->index_count, 0ULL);
    for (unsigned int at = 0u; at < SCALED_SUMMED; at += 1u)
    {
        scaled_words_taken(&stage->sums[at], &stage->sum_count[at], 0ULL);
    }
}

// THE CONSTANTS, ON THE DEVICE
//
// Each constant that the stages read is the output of a program:
//   - pi by the arctangents of Machin, and each logarithm by artanh.
//   - each root by the rule of Newton on integers.
//   - the coefficients of cos and of theta, the curves of Gabcke from the Euler numbers, and each bound.
//
// A value read at a width reads below and above it, with the bracket outward.

static ScaledWide scaled_wide_small(long long value)
{
    ScaledWide out;
    const unsigned long long magnitude = (value < 0) ? (unsigned long long)(-value) : (unsigned long long)value;
    out.limbs[0] = (unsigned int)magnitude;
    out.limbs[1] = (unsigned int)(magnitude >> 32u);
    out.count = 2u;
    out.sign = (value > 0) - (value < 0);
    return out;
}

// `bits` of two's complement at bit `offset` of `words`, as a magnitude and a sign. A value wider than
// SCALED_WIDE_LIMBS limbs stops the program with its width
static ScaledWide scaled_wide_at(const unsigned int *words, unsigned int offset, unsigned int bits)
{
    ScaledWide out;
    out.count = (bits + 31u) / 32u;
    if (out.count > SCALED_WIDE_LIMBS)
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "  exact_zeta_scaled: a value of ");
            mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(bits), 1u);
            mmgr_line_put(&error_line, " bits passes the ");
            mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(SCALED_WIDE_LIMBS), 1u);
            mmgr_line_put(&error_line, " limbs of a whole number\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        platform_process_ended(1);
    }
    unsigned int *const value = out.limbs;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = value, .bytes = out.count * EMBED_SIZEOF(unsigned int), .val = 0);
    for (unsigned int bit = 0u; bit < bits; bit += 1u)
    {
        const unsigned int from = offset + bit;
        value[bit / 32u] |= ((words[from / 32u] >> (from % 32u)) & 1u) << (bit % 32u);
    }
    const unsigned int negative = (value[(bits - 1u) / 32u] >> ((bits - 1u) % 32u)) & 1u;
    if ((negative != 0u) && ((bits % 32u) != 0u))
    {
        value[(bits - 1u) / 32u] |= ~0u << (bits % 32u);
    }
    if (negative != 0u)
    {
        unsigned long long carry = 1ULL;
        for (unsigned int at = 0u; at < out.count; at += 1u)
        {
            carry += (unsigned long long)(unsigned int)~value[at];
            value[at] = (unsigned int)carry;
            carry >>= 32u;
        }
    }
    int any = 0;
    for (unsigned int at = 0u; at < out.count; at += 1u)
    {
        any = any || (value[at] != 0u);
    }
    out.sign = (negative != 0u) ? -1 : (any ? 1 : 0);
    return out;
}

// output `at` of lane `lane` of a stage's records
static ScaledWide scaled_wide_out(const ScaledStage *stage, unsigned long long lane_index, unsigned int at)
{
    const DeviceRecordStep *const place = &stage->layout.step_table[stage->outputs[at]];
    return scaled_wide_at(&stage->records[(embed_word)(lane_index * stage->layout.out_limbs)], place->out_offset,
                          place->out_bits);
}

// the sum of summed output `which` over run `run`
static ScaledWide scaled_wide_sum(const ScaledStage *stage, unsigned int which, unsigned long long run)
{
    const unsigned int limbs = stage->sum_limbs[which];
    return scaled_wide_at(&stage->sums[which][(embed_word)(run * limbs)], 0u, 32u * limbs);
}

// the signed width that represents a value
static unsigned int scaled_wide_width(const ScaledWide &value)
{
    unsigned int width = 32u * value.count;
    while ((width > 0u) && (((value.limbs[(width - 1u) / 32u] >> ((width - 1u) % 32u)) & 1u) == 0u))
    {
        width -= 1u;
    }
    return width + 1u;
}

// the low 64 bits of a value's magnitude, with its sign: a count, an index or a lattice's width read off the device
static long long scaled_wide_word(const ScaledWide &value)
{
    const unsigned long long low = ((value.count == 0u) ? 0ULL : value.limbs[0]) |
                                   (((value.count > 1u) ? (unsigned long long)value.limbs[1] : 0ULL) << 32u);
    return (value.sign < 0) ? -(long long)low : (long long)low;
}

// Rows of values positioned as records, one row a body, each column as wide as its widest value. The words, `limbs` a
// row, and the offset and width of each of the `columns` columns are in cells. The caller gives them back with
// scaled_table_released
typedef struct ScaledTableTag
{
    unsigned int *words;
    unsigned long long word_count;
    unsigned int limbs;
    unsigned int *offset;
    unsigned int *bits;
    unsigned int columns;
} ScaledTable;

// A table of `rows` rows of `columns` values, row after row, each column at least `floor_bits` wide, or 0 wide where
// `floor_bits` is EMBED_NULL. Its cells are on the temporary tier where `ephemeral` is 1. A pool that cannot meet them
// stops the program
static ScaledTable scaled_table(const ScaledWide *values, unsigned long long rows, unsigned int columns,
                                const unsigned int *floor_bits, int ephemeral)
{
    ScaledTable table;
    table.columns = columns;
    table.offset = (unsigned int *)scaled_cleared(columns, EMBED_SIZEOF(unsigned int), ephemeral);
    table.bits = (unsigned int *)scaled_cleared(columns, EMBED_SIZEOF(unsigned int), ephemeral);
    if ((table.offset == EMBED_NULL) || (table.bits == EMBED_NULL))
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "  exact_zeta_scaled: the pool cannot meet a table of ");
            mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(columns), 1u);
            mmgr_line_put(&error_line, " columns\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        platform_process_ended(1);
    }
    unsigned int at = 0u;
    for (unsigned int column = 0u; column < columns; column += 1u)
    {
        unsigned int widest = (floor_bits != EMBED_NULL) ? floor_bits[column] : 0u;
        for (unsigned long long row = 0ULL; row < rows; row += 1ULL)
        {
            const unsigned int width = scaled_wide_width(values[row * columns + column]);
            widest = (width > widest) ? width : widest;
        }
        table.offset[column] = at;
        table.bits[column] = widest;
        at += widest;
    }
    table.limbs = (at + 31u) / 32u;
    table.limbs = (table.limbs == 0u) ? 1u : table.limbs;
    table.word_count = rows * table.limbs;
    table.words = (unsigned int *)scaled_cleared(table.word_count, EMBED_SIZEOF(unsigned int), ephemeral);
    if (table.words == EMBED_NULL)
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "  exact_zeta_scaled: the pool cannot meet a table of ");
            mmgr_line_decimal(&error_line, (embed_u64)(table.word_count), 1u);
            mmgr_line_put(&error_line, " words\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        platform_process_ended(1);
    }
    for (unsigned long long row = 0ULL; row < rows; row += 1ULL)
    {
        // each column ends inside the `limbs` limbs of its row. The code writes it in place
        unsigned int *const record = &table.words[row * table.limbs];
        for (unsigned int column = 0u; column < columns; column += 1u)
        {
            const ScaledWide *const value = &values[row * columns + column];
            scaled_put(record, table.offset[column], table.bits[column], value->limbs, value->count, value->sign);
        }
    }
    return table;
}

// the cells of a table given back, and the table at rest with none
static void scaled_table_released(ScaledTable *table)
{
    scaled_released(table->words);
    scaled_released(table->offset);
    scaled_released(table->bits);
    table->words = EMBED_NULL;
    table->word_count = 0ULL;
    table->offset = EMBED_NULL;
    table->bits = EMBED_NULL;
    table->columns = 0u;
    table->limbs = 0u;
}

// a table at rest, with no cell
static ScaledTable scaled_table_none(void)
{
    ScaledTable table;
    table.words = EMBED_NULL;
    table.word_count = 0ULL;
    table.limbs = 0u;
    table.offset = EMBED_NULL;
    table.bits = EMBED_NULL;
    table.columns = 0u;
    return table;
}

// a column of a table read as a member's field
static unsigned int scaled_table_field(ScaledProgram *program, const ScaledTable &table, unsigned int column)
{
    return scaled_member_field(program, table.bits[column], table.offset[column]);
}

// a table as a stage's member 0, its fields declared with scaled_table_field
static void scaled_shared_table(ScaledStage *stage, const ScaledTable &table)
{
    stage->program.shared_bits = 32u * table.limbs;
    scaled_shared_copied(stage, table.words, table.word_count);
}

static const unsigned int *scaled_table_words(const struct ScaledTableTag *table, unsigned long long *count)
{
    *count = table->word_count;
    return table->words;
}

// a stage with no member 0 of its own: one unread bit
static void scaled_no_shared(ScaledStage *stage)
{
    stage->program.shared_bits = 0u;
    scaled_field(&stage->program, 1u);
    scaled_open_shared(stage);
}

// positions a stage out where it is not yet, and runs `lanes` lanes, the host's first 64 against the device's
static int scaled_run(SimResults *job, ScaledStage *stage, unsigned long long lanes, EngineError *error)
{
    int ok = (stage->layout.steps != 0u) || scaled_position(job, stage, error);
    return ok && scaled_sweep(job, stage, lanes, (lanes < 64ULL) ? lanes : 64ULL, error);
}

// 2^bits - 1, a register known never negative: sums and products of constants
static unsigned int scaled_mask(ScaledProgram *program, unsigned int bits)
{
    if (bits < 63u)
    {
        return scaled_constant(program, (1ULL << bits) - 1ULL);
    }
    const unsigned int rest = scaled_mask(program, bits - 63u);
    return scaled_step(program, ENGINE_RECORD_SUM,
                       scaled_step(program, ENGINE_RECORD_PRODUCT, rest, scaled_constant(program, 1ULL << 63u), 0u),
                       scaled_constant(program, (1ULL << 63u) - 1ULL), 0u);
}

// a value known to lie in [0, 2^bits), its register given that width: the and with 2^bits - 1 preserves it
static unsigned int scaled_narrow(ScaledProgram *program, unsigned int value, unsigned int bits)
{
    return scaled_step(program, ENGINE_RECORD_AND, value, scaled_mask(program, bits), 0u);
}

// the quotient less 1 and more 1: below and above left / right, whatever their signs
static unsigned int scaled_down(ScaledProgram *program, unsigned int left, unsigned int right)
{
    return scaled_step(program, ENGINE_RECORD_DIFFERENCE, scaled_step(program, ENGINE_RECORD_QUOTIENT, left, right, 0u),
                       scaled_constant(program, 1ULL), 0u);
}

static unsigned int scaled_up(ScaledProgram *program, unsigned int left, unsigned int right)
{
    return scaled_step(program, ENGINE_RECORD_SUM, scaled_step(program, ENGINE_RECORD_QUOTIENT, left, right, 0u),
                       scaled_constant(program, 1ULL), 0u);
}

// [left == right], 1 or 0
static unsigned int scaled_equal(ScaledProgram *program, unsigned int left, unsigned int right)
{
    return scaled_step(program, ENGINE_RECORD_DIFFERENCE,
                       scaled_step(program, ENGINE_RECORD_DIFFERENCE, scaled_constant(program, 1ULL),
                                   scaled_above(program, left, right), 0u),
                       scaled_above(program, right, left), 0u);
}

static unsigned int scaled_bits_of(unsigned long long value);

// `floor(x^(1/2))` for `2^least <= x < 2^bits`, by the rule of Newton from 2^ceil(bits / 2). That start is above the
// root by at max `2^((bits - least + 1) / 2)` times.
// Each step takes the lesser of r and `(r + x / r) / 2`. That about halves r while it is twice the root or more. Then
// it doubles the bits that it carries, then falls to the root and stays there
static unsigned int scaled_root_from(ScaledProgram *program, unsigned int x, unsigned int bits, unsigned int least)
{
    const unsigned int top = (bits + 1u) / 2u + 1u;
    unsigned int r = scaled_power(program, (bits + 1u) / 2u);
    const unsigned int two = scaled_constant(program, 2ULL);
    const unsigned int mask_bits = scaled_mask(program, top);
    const unsigned int steps = (bits - least) / 2u + scaled_bits_of(bits) + 6u;
    for (unsigned int step = 0u; step < steps; step += 1u)
    {
        const unsigned int next = scaled_step(
            program, ENGINE_RECORD_QUOTIENT,
            scaled_step(program, ENGINE_RECORD_SUM, r, scaled_step(program, ENGINE_RECORD_QUOTIENT, x, r, 0u), 0u), two,
            0u);
        const unsigned int lesser =
            scaled_step(program, ENGINE_RECORD_DIFFERENCE, r,
                        scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_above(program, r, next),
                                    scaled_step(program, ENGINE_RECORD_DIFFERENCE, r, next, 0u), 0u),
                        0u);
        r = scaled_step(program, ENGINE_RECORD_AND, lesser, mask_bits, 0u);
    }
    return r;
}

// floor(x^(1/2)) for 1 <= x < 2^bits
static unsigned int scaled_root(ScaledProgram *program, unsigned int x, unsigned int bits)
{
    return scaled_root_from(program, x, bits, 0u);
}

// 1 where r is floor(x^(1/2)): r^2 <= x < (r + 1)^2
static unsigned int scaled_root_valid(ScaledProgram *program, unsigned int x, unsigned int r)
{
    const unsigned int next = scaled_step(program, ENGINE_RECORD_SUM, r, scaled_constant(program, 1ULL), 0u);
    return scaled_step(program, ENGINE_RECORD_PRODUCT,
                       scaled_step(program, ENGINE_RECORD_DIFFERENCE, scaled_constant(program, 1ULL),
                                   scaled_above(program, scaled_step(program, ENGINE_RECORD_PRODUCT, r, r, 0u), x), 0u),
                       scaled_above(program, scaled_step(program, ENGINE_RECORD_PRODUCT, next, next, 0u), x), 0u);
}

// base^e for `0 <= e < 2^bits` by repeated squares, with e a register and base a register. It is the product over the
// bits of e of 1, or of base^(2^i) where the bit is 1
static unsigned int scaled_raise(ScaledProgram *program, unsigned int base, unsigned int e, unsigned int bits)
{
    unsigned int out = scaled_constant(program, 1ULL);
    unsigned int square = base;
    const unsigned int one = scaled_constant(program, 1ULL);
    for (unsigned int bit = 0u; bit < bits; bit += 1u)
    {
        const unsigned int set =
            scaled_step(program, ENGINE_RECORD_REMAINDER,
                        scaled_step(program, ENGINE_RECORD_QUOTIENT, e, scaled_power(program, bit), 0u),
                        scaled_constant(program, 2ULL), 0u);
        out = scaled_step(program, ENGINE_RECORD_PRODUCT, out,
                          scaled_step(program, ENGINE_RECORD_SUM, one,
                                      scaled_step(program, ENGINE_RECORD_PRODUCT, set,
                                                  scaled_step(program, ENGINE_RECORD_DIFFERENCE, square, one, 0u), 0u),
                                      0u),
                          0u);
        if (bit + 1u < bits)
        {
            square = scaled_step(program, ENGINE_RECORD_PRODUCT, square, square, 0u);
        }
    }
    return out;
}

static unsigned int scaled_bits_of(unsigned long long value)
{
    unsigned int bits = 0u;
    while ((bits < 64u) && ((value >> bits) != 0ULL))
    {
        bits += 1u;
    }
    return bits;
}

// arctan(1 / k) at 2^-P, one lane a term j to `count`, with count even. `term_j = 1 / ((2j + 1) k^(2j + 1))`, read
// below and above at 2^-P.
// The partial sums alternate about arctan. The one that ends at the odd term count - 1 lies below it, and the one that
// ends at term count lies above.
// Each lane gives its term to the lower end where j < count, with the reads outward, and to the upper end
static void scaled_machin_build(ScaledStage *stage, unsigned long long k, unsigned int precision, unsigned int count)
{
    ScaledProgram *const program = &stage->program;
    scaled_no_shared(stage);
    const unsigned int lane_index = scaled_lane_below(program, scaled_bits_of(count) + 1u);
    const unsigned int odd =
        scaled_step(program, ENGINE_RECORD_SUM, scaled_step(program, ENGINE_RECORD_SUM, lane_index, lane_index, 0u),
                    scaled_constant(program, 1ULL), 0u);
    const unsigned int denominator =
        scaled_step(program, ENGINE_RECORD_PRODUCT, odd,
                    scaled_raise(program, scaled_constant(program, k), odd, scaled_bits_of(2ULL * count + 1ULL)), 0u);
    const unsigned int whole = scaled_power(program, precision);
    const unsigned int below = scaled_step(program, ENGINE_RECORD_QUOTIENT, whole, denominator, 0u);
    const unsigned int above = scaled_step(
        program, ENGINE_RECORD_SUM, below,
        scaled_above(program, whole, scaled_step(program, ENGINE_RECORD_PRODUCT, below, denominator, 0u)), 0u);
    const unsigned int odd_term =
        scaled_step(program, ENGINE_RECORD_REMAINDER, lane_index, scaled_constant(program, 2ULL), 0u);
    const unsigned int both = scaled_step(program, ENGINE_RECORD_SUM, below, above, 0u);
    const unsigned int low = scaled_step(program, ENGINE_RECORD_DIFFERENCE, below,
                                         scaled_step(program, ENGINE_RECORD_PRODUCT, odd_term, both, 0u), 0u);
    const unsigned int high = scaled_step(program, ENGINE_RECORD_DIFFERENCE, above,
                                          scaled_step(program, ENGINE_RECORD_PRODUCT, odd_term, both, 0u), 0u);
    scaled_output(stage, "low",
                  scaled_step(program, ENGINE_RECORD_PRODUCT, low,
                              scaled_above(program, scaled_constant(program, count), lane_index), 0u),
                  -(long long)precision);
    scaled_output(stage, "high", high, -(long long)precision);
    stage->group = count + 1u;
    {
        const unsigned int summed[2] = {0u, 1u};
        scaled_summed(stage, summed, 2u);
    }
}

// pi = 16 arctan(1/5) - 4 arctan(1/239) below and above at 2^-P from the four sums, member 0's one record, and the 64
// bits after the point at each end
static void scaled_pi_build(ScaledStage *stage, const ScaledTable &sums, unsigned int precision)
{
    ScaledProgram *const program = &stage->program;
    unsigned int field[4];
    for (unsigned int k = 0u; k < 4u; k += 1u)
    {
        field[k] = scaled_table_field(program, sums, k);
    }
    scaled_shared_table(stage, sums);
    const unsigned int sixteen = scaled_constant(program, 16ULL);
    const unsigned int four = scaled_constant(program, 4ULL);
    const unsigned int low =
        scaled_step(program, ENGINE_RECORD_DIFFERENCE,
                    scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_read(program, field[0]), sixteen, 0u),
                    scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_read(program, field[3]), four, 0u), 0u);
    const unsigned int high =
        scaled_step(program, ENGINE_RECORD_DIFFERENCE,
                    scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_read(program, field[1]), sixteen, 0u),
                    scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_read(program, field[2]), four, 0u), 0u);
    scaled_output(stage, "low", low, -(long long)precision);
    scaled_output(stage, "high", high, -(long long)precision);
    const unsigned int three = scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_constant(program, 3ULL),
                                           scaled_power(program, precision), 0u);
    const unsigned int point = scaled_power(program, precision - 64u);
    scaled_output(stage, "lead_low",
                  scaled_step(program, ENGINE_RECORD_QUOTIENT,
                              scaled_step(program, ENGINE_RECORD_DIFFERENCE, low, three, 0u), point, 0u),
                  0);
    scaled_output(stage, "lead_high",
                  scaled_step(program, ENGINE_RECORD_QUOTIENT,
                              scaled_step(program, ENGINE_RECORD_DIFFERENCE, high, three, 0u), point, 0u),
                  0);
}

// Lambda, the least common multiple of the odd numbers below 2L, by gcds, and c_k = Lambda / (2k + 1) for k < L
static void scaled_lambda_build(ScaledStage *stage, unsigned int terms)
{
    ScaledProgram *const program = &stage->program;
    scaled_no_shared(stage);
    unsigned int lambda = scaled_constant(program, 1ULL);
    for (unsigned long long odd = 3ULL; odd < 2ULL * terms; odd += 2ULL)
    {
        const unsigned int o = scaled_constant(program, odd);
        lambda = scaled_step(program, ENGINE_RECORD_EXACT_QUOTIENT,
                             scaled_step(program, ENGINE_RECORD_PRODUCT, lambda, o, 0u),
                             scaled_step(program, ENGINE_RECORD_GCD, lambda, o, 0u), 0u);
    }
    scaled_output(stage, "lambda", lambda, 0);
    for (unsigned long long k = 0ULL; k < terms; k += 1ULL)
    {
        scaled_output(
            stage, "c",
            scaled_step(program, ENGINE_RECORD_EXACT_QUOTIENT, lambda, scaled_constant(program, 2ULL * k + 1ULL), 0u),
            0);
    }
}

// ln(p / q) below and above at 2^-P, one lane a value. The record of member 0 is a, c, m, with
// `p / (q 2^m) = (c + a) / (c - a)`.
//   - `2 artanh(a / c)` by its first L terms, `2 a S / (Lambda c^(2L - 1))`.
//   - `S = sum over k < L of c_k a^(2k) c^(2(L - 1 - k))`, by the rule of Horner.
//   - its rest, positive and below `2 a^(2L + 1) / ((2L + 1) c^(2L - 1) (c^2 - a^2))`.
//   - then m ln 2.
//
// The one record of member 1 holds Lambda, the c_k, and ln 2 below and above. The code reads each end again at
// 2^-`read`, outward
static void scaled_ln_build(ScaledStage *stage, unsigned int precision, const ScaledTable &values,
                            const ScaledTable &constants, unsigned int terms, unsigned int read)
{
    ScaledProgram *const program = &stage->program;
    const unsigned int a_field = scaled_table_field(program, values, 0u);
    const unsigned int c_field = scaled_table_field(program, values, 1u);
    const unsigned int m_field = scaled_table_field(program, values, 2u);
    scaled_shared_table(stage, values);
    const unsigned int lambda_field = scaled_table_field(program, constants, 0u);
    // c_k takes the field k places after that of c_0, the field after Lambda's
    const unsigned int c = lambda_field + 1u;
    for (unsigned int k = 0u; k < terms; k += 1u)
    {
        (void)scaled_table_field(program, constants, 1u + k);
    }
    const unsigned int two_low_field = scaled_table_field(program, constants, 1u + terms);
    const unsigned int two_high_field = scaled_table_field(program, constants, 2u + terms);
    const unsigned int a = scaled_read(program, a_field);
    const unsigned int big_c = scaled_read(program, c_field);
    const unsigned int u = scaled_step(program, ENGINE_RECORD_PRODUCT, a, a, 0u);
    const unsigned int v = scaled_step(program, ENGINE_RECORD_PRODUCT, big_c, big_c, 0u);
    unsigned int acc = scaled_read_before(program, c + terms - 1u);
    unsigned int v_power = v;
    for (unsigned int k = terms - 1u; k > 0u; k -= 1u)
    {
        acc = scaled_step(
            program, ENGINE_RECORD_SUM, scaled_step(program, ENGINE_RECORD_PRODUCT, acc, u, 0u),
            scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_read_before(program, c + k - 1u), v_power, 0u), 0u);
        if (k > 1u)
        {
            v_power = scaled_step(program, ENGINE_RECORD_PRODUCT, v_power, v, 0u);
        }
    }
    const unsigned int power = (terms > 1u) ? scaled_step(program, ENGINE_RECORD_PRODUCT, big_c, v_power, 0u) : big_c;
    // a / c at max 1/3: the sum and its rest are at max ln 2, below 2^P at 2^-P
    const unsigned int whole = scaled_power(program, precision + 1u);
    const unsigned int low = scaled_narrow(
        program,
        scaled_step(program, ENGINE_RECORD_QUOTIENT,
                    scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_step(program, ENGINE_RECORD_PRODUCT, a, acc, 0u),
                                whole, 0u),
                    scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_read_before(program, lambda_field), power, 0u),
                    0u),
        precision + 1u);
    unsigned int tail = a;
    for (unsigned int k = 0u; k < terms; k += 1u)
    {
        tail = scaled_step(program, ENGINE_RECORD_PRODUCT, tail, u, 0u);
    }
    const unsigned int rest =
        scaled_narrow(program,
                      scaled_up(program, scaled_step(program, ENGINE_RECORD_PRODUCT, tail, whole, 0u),
                                scaled_step(program, ENGINE_RECORD_PRODUCT,
                                            scaled_step(program, ENGINE_RECORD_PRODUCT,
                                                        scaled_constant(program, 2ULL * terms + 1ULL), power, 0u),
                                            scaled_step(program, ENGINE_RECORD_DIFFERENCE, v, u, 0u), 0u)),
                      precision + 2u);
    const unsigned int m = scaled_read(program, m_field);
    const unsigned int below =
        scaled_step(program, ENGINE_RECORD_SUM, low,
                    scaled_step(program, ENGINE_RECORD_PRODUCT, m, scaled_read_before(program, two_low_field), 0u), 0u);
    const unsigned int above = scaled_step(
        program, ENGINE_RECORD_SUM,
        scaled_step(program, ENGINE_RECORD_SUM, low,
                    scaled_step(program, ENGINE_RECORD_SUM, rest, scaled_constant(program, 1ULL), 0u), 0u),
        scaled_step(program, ENGINE_RECORD_PRODUCT, m, scaled_read_before(program, two_high_field), 0u), 0u);
    scaled_output(stage, "low", below, -(long long)precision);
    scaled_output(stage, "high", above, -(long long)precision);
    const unsigned int coarse = scaled_power(program, precision - read);
    scaled_output(stage, "read_low", scaled_down(program, below, coarse), -(long long)read);
    scaled_output(stage, "read_high", scaled_up(program, above, coarse), -(long long)read);
}

// half the sum of two values below and above at 2^-P, read at 2^-W outward. The one record of member 0 holds x below
// and above, and y below and above
static void scaled_half_build(ScaledStage *stage, const ScaledTable &record, unsigned int precision, unsigned int w)
{
    ScaledProgram *const program = &stage->program;
    unsigned int field[4];
    for (unsigned int k = 0u; k < 4u; k += 1u)
    {
        field[k] = scaled_table_field(program, record, k);
    }
    scaled_shared_table(stage, record);
    const unsigned int coarse = scaled_power(program, precision - w + 1u);
    scaled_output(stage, "low",
                  scaled_down(program,
                              scaled_step(program, ENGINE_RECORD_SUM, scaled_read(program, field[0]),
                                          scaled_read(program, field[2]), 0u),
                              coarse),
                  -(long long)w);
    scaled_output(stage, "high",
                  scaled_up(program,
                            scaled_step(program, ENGINE_RECORD_SUM, scaled_read(program, field[1]),
                                        scaled_read(program, field[3]), 0u),
                            coarse),
                  -(long long)w);
}

// the coefficients of cos, `k_j = pi^(2j) / (2j)!`, below and above at 2^-W. Each comes from the one before by
// `pi^2 / ((2j - 1) 2j)`, with pi below and above at 2^-P, the one record of member 0, and the reads outward.
// For each J, it also gives B_J, above at 2^-W, with [k_J 2^W < 4^J], where the rest falls below 2^-W. B_J bounds the
// rest past J terms, below `k_J 4^-J`, and each read `k_j - K_j 2^-W` to J
static void scaled_cosine_build(ScaledStage *stage, const ScaledTable &pi, unsigned int w, unsigned int precision,
                                unsigned int top)
{
    ScaledProgram *const program = &stage->program;
    const unsigned int low_field = scaled_table_field(program, pi, 0u);
    const unsigned int high_field = scaled_table_field(program, pi, 1u);
    scaled_shared_table(stage, pi);
    const unsigned int pi_low = scaled_read(program, low_field);
    const unsigned int pi_high = scaled_read(program, high_field);
    const unsigned int low_square = scaled_step(program, ENGINE_RECORD_PRODUCT, pi_low, pi_low, 0u);
    const unsigned int high_square = scaled_step(program, ENGINE_RECORD_PRODUCT, pi_high, pi_high, 0u);
    unsigned int low = scaled_power(program, w);
    unsigned int high = scaled_power(program, w);
    unsigned int reads = scaled_constant(program, 0ULL);
    const unsigned int scale = scaled_power(program, 2u * precision);
    for (unsigned int j = 0u; j <= top; j += 1u)
    {
        if (j > 0u)
        {
            const unsigned int divisor = scaled_step(
                program, ENGINE_RECORD_PRODUCT, scaled_constant(program, (2ULL * j - 1ULL) * (2ULL * j)), scale, 0u);
            reads = scaled_step(program, ENGINE_RECORD_SUM, reads,
                                scaled_step(program, ENGINE_RECORD_DIFFERENCE, high, low, 0u), 0u);
            low = scaled_narrow(program,
                                scaled_step(program, ENGINE_RECORD_QUOTIENT,
                                            scaled_step(program, ENGINE_RECORD_PRODUCT, low, low_square, 0u), divisor,
                                            0u),
                                w + 3u);
            high = scaled_narrow(
                program,
                scaled_up(program, scaled_step(program, ENGINE_RECORD_PRODUCT, high, high_square, 0u), divisor),
                w + 3u);
        }
        scaled_output(stage, "low", low, -(long long)w);
        scaled_output(stage, "high", high, -(long long)w);
        const unsigned int quarter = scaled_power(program, 2u * j);
        scaled_output(stage, "bound",
                      scaled_step(program, ENGINE_RECORD_SUM, scaled_up(program, high, quarter), reads, 0u),
                      -(long long)w);
        scaled_output(stage, "fits", scaled_above(program, quarter, high), 0);
    }
}

// theta's constants at 2^-W: 1 / (96 pi^2), 7 / (46080 pi^4) and 31 / (2580480 pi^6) below and above, the bound on
// |R_theta| / pi times u^28 from t = 10, 1 / (425216 pi^8), above, and the bound from t = 2 pi, 1 / (2 pi^8), above
static void scaled_theta_constants_build(ScaledStage *stage, const ScaledTable &pi, unsigned int w,
                                         unsigned int precision)
{
    ScaledProgram *const program = &stage->program;
    const unsigned int low_field = scaled_table_field(program, pi, 0u);
    const unsigned int high_field = scaled_table_field(program, pi, 1u);
    scaled_shared_table(stage, pi);
    const unsigned int pi_low = scaled_read(program, low_field);
    const unsigned int pi_high = scaled_read(program, high_field);
    const unsigned long long numerators[4] = {1ULL, 7ULL, 31ULL, 1ULL};
    const unsigned long long denominators[4] = {96ULL, 46080ULL, 2580480ULL, 425216ULL};
    unsigned int low_power = scaled_step(program, ENGINE_RECORD_PRODUCT, pi_low, pi_low, 0u);
    unsigned int high_power = scaled_step(program, ENGINE_RECORD_PRODUCT, pi_high, pi_high, 0u);
    const unsigned int low_square = low_power;
    const unsigned int high_square = high_power;
    for (unsigned int k = 0u; k < 4u; k += 1u)
    {
        const unsigned int top = scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_constant(program, numerators[k]),
                                             scaled_power(program, w + 2u * (k + 1u) * precision), 0u);
        const unsigned int over = scaled_constant(program, denominators[k]);
        if (k < 3u)
        {
            scaled_output(stage, "low",
                          scaled_step(program, ENGINE_RECORD_QUOTIENT, top,
                                      scaled_step(program, ENGINE_RECORD_PRODUCT, over, high_power, 0u), 0u),
                          -(long long)w);
        }
        scaled_output(stage, "high",
                      scaled_up(program, top, scaled_step(program, ENGINE_RECORD_PRODUCT, over, low_power, 0u)),
                      -(long long)w);
        low_power = scaled_step(program, ENGINE_RECORD_PRODUCT, low_power, low_square, 0u);
        high_power = scaled_step(program, ENGINE_RECORD_PRODUCT, high_power, high_square, 0u);
    }
    // from `t = 2 pi`. Below t = 10, |R_theta| is at max the bound of Brent past `1 / (48 t)`:
    // `(7/5760 + pi/960) t^-3 + exp(-pi t) / 2` (On asymptotic approximations to the log-Gamma and Riemann-Siegel theta
    // functions, Theorems 5 and 6).
    // With `7 / (5760 t^3) + 31 / (80640 t^5)` added, t^7 times that is below 58 on [2 pi, 10]. With
    // `u^28 = (t / 2 pi)^7`, |R_theta| / pi times u^28 is below 1 / (2 pi^8). Past t = 10, the bound of Gabcke is below
    // it
    const unsigned int fourth = scaled_step(program, ENGINE_RECORD_PRODUCT, low_square, low_square, 0u);
    scaled_output(stage, "brent",
                  scaled_up(program, scaled_power(program, w + 8u * precision),
                            scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_constant(program, 2ULL),
                                        scaled_step(program, ENGINE_RECORD_PRODUCT, fourth, fourth, 0u), 0u)),
                  -(long long)w);
}

// nu below 2^N: a cell's nu is a field N + 1 bits wide in every record that reads it, so that one program serves
// every cell
static const unsigned int SCALED_NU_BITS = 24u;

// the cell at 2^-b: `U_0 = floor((nu 4^b - 1)^(1/2)) + 1`, the least U with `U^2 >= nu 4^b`. Then the lanes to the
// least U with `U^2 >= (nu + 1) 4^b`, `U_0^2 - nu 4^b` and `U_0^2 + nu 4^b`, and floor(nu^(1/2)).
// The code verifies each root against its definition. The one record of member 0: nu
static void scaled_setup_build(ScaledStage *stage, const ScaledTable &record, unsigned int b)
{
    ScaledProgram *const program = &stage->program;
    const unsigned int nu_field = scaled_table_field(program, record, 0u);
    scaled_shared_table(stage, record);
    const unsigned int bits = 2u * b + SCALED_NU_BITS + 2u;
    const unsigned int four = scaled_power(program, 2u * b);
    const unsigned int one = scaled_constant(program, 1ULL);
    const unsigned int nu = scaled_read(program, nu_field);
    const unsigned int low = scaled_step(program, ENGINE_RECORD_PRODUCT, nu, four, 0u);
    const unsigned int high =
        scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_step(program, ENGINE_RECORD_SUM, nu, one, 0u), four, 0u);
    const unsigned int x0 = scaled_step(program, ENGINE_RECORD_DIFFERENCE, low, one, 0u);
    const unsigned int x1 = scaled_step(program, ENGINE_RECORD_DIFFERENCE, high, one, 0u);
    const unsigned int r0 = scaled_root(program, x0, bits);
    const unsigned int r1 = scaled_root(program, x1, bits);
    const unsigned int rnu = scaled_root(program, nu, SCALED_NU_BITS + 1u);
    const unsigned int first = scaled_step(program, ENGINE_RECORD_SUM, r0, one, 0u);
    const unsigned int square = scaled_step(program, ENGINE_RECORD_PRODUCT, first, first, 0u);
    scaled_output(stage, "first", first, 0);
    scaled_output(stage, "lanes", scaled_step(program, ENGINE_RECORD_DIFFERENCE, r1, r0, 0u), 0);
    scaled_output(stage, "a", scaled_step(program, ENGINE_RECORD_DIFFERENCE, square, low, 0u), 0);
    scaled_output(stage, "c", scaled_step(program, ENGINE_RECORD_SUM, square, low, 0u), 0);
    scaled_output(stage, "root_nu", rnu, 0);
    scaled_output(stage, "valid",
                  scaled_step(program, ENGINE_RECORD_PRODUCT,
                              scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_root_valid(program, x0, r0),
                                          scaled_root_valid(program, x1, r1), 0u),
                              scaled_root_valid(program, nu, rnu), 0u),
                  0);
}

// each pole n from 1 to `count`, one lane. For ln n: `a = n - 2^m`, `c = n + 2^m`, and m, with `2^m <= n < 2^(m + 1)`.
// Also n^(-1/2) below and above at 2^-W: `floor((4^W / n)^(1/2))` and one more, with the root verified against its
// definition
static void scaled_poles_build(ScaledStage *stage, unsigned int w, unsigned long long count)
{
    ScaledProgram *const program = &stage->program;
    scaled_no_shared(stage);
    const unsigned int bits = scaled_bits_of(count) + 1u;
    const unsigned int one = scaled_constant(program, 1ULL);
    const unsigned int n = scaled_step(program, ENGINE_RECORD_SUM, scaled_lane_below(program, bits), one, 0u);
    unsigned int two_m = one;
    unsigned int m = scaled_constant(program, 0ULL);
    for (unsigned int i = 1u; i < bits; i += 1u)
    {
        const unsigned int past = scaled_above(program, n, scaled_constant(program, (1ULL << i) - 1ULL));
        two_m = scaled_step(program, ENGINE_RECORD_PRODUCT, two_m,
                            scaled_step(program, ENGINE_RECORD_SUM, one, past, 0u), 0u);
        m = scaled_step(program, ENGINE_RECORD_SUM, m, past, 0u);
    }
    scaled_output(stage, "a", scaled_step(program, ENGINE_RECORD_DIFFERENCE, n, two_m, 0u), 0);
    scaled_output(stage, "c", scaled_step(program, ENGINE_RECORD_SUM, n, two_m, 0u), 0);
    scaled_output(stage, "m", m, 0);
    const unsigned int x = scaled_step(program, ENGINE_RECORD_QUOTIENT, scaled_power(program, 2u * w), n, 0u);
    const unsigned int root = scaled_root(program, x, 2u * w + 1u);
    scaled_output(stage, "root_low", root, -(long long)w);
    scaled_output(stage, "root_high", scaled_step(program, ENGINE_RECORD_SUM, root, one, 0u), -(long long)w);
    scaled_output(stage, "valid", scaled_root_valid(program, x, root), 0);
}

// the lattice for cell nu at `rate` points for each unit that theta / pi rises across it. The value theta / pi
// reads as `x^2 (ln x^2 - 1)` at `x^2 = u^4`, from ln nu below and ln(nu + 1) above at 2^-P.
// The exponent b is the bits of the rate rise `2 (floor((nu + 1)^(1/2)) + 1)`, whose cell holds as many lanes. It is
// a choice of lattice, and the count is valid whatever it is.
// The one record of member 0: ln nu below, ln(nu + 1) above, nu and the rate
static void scaled_rate_build(ScaledStage *stage, const ScaledTable &logs, unsigned int precision)
{
    ScaledProgram *const program = &stage->program;
    const unsigned int low_field = scaled_table_field(program, logs, 0u);
    const unsigned int high_field = scaled_table_field(program, logs, 1u);
    const unsigned int nu_field = scaled_table_field(program, logs, 2u);
    const unsigned int rate_field = scaled_table_field(program, logs, 3u);
    scaled_shared_table(stage, logs);
    const unsigned int whole = scaled_power(program, precision);
    const unsigned int nu = scaled_read(program, nu_field);
    const unsigned int next = scaled_step(program, ENGINE_RECORD_SUM, nu, scaled_constant(program, 1ULL), 0u);
    const unsigned int upper =
        scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_step(program, ENGINE_RECORD_PRODUCT, next, next, 0u),
                    scaled_step(program, ENGINE_RECORD_DIFFERENCE,
                                scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_constant(program, 2ULL),
                                            scaled_read(program, high_field), 0u),
                                whole, 0u),
                    0u);
    const unsigned int lower =
        scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_step(program, ENGINE_RECORD_PRODUCT, nu, nu, 0u),
                    scaled_step(program, ENGINE_RECORD_DIFFERENCE,
                                scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_constant(program, 2ULL),
                                            scaled_read(program, low_field), 0u),
                                whole, 0u),
                    0u);
    const unsigned int root = scaled_root(program, next, SCALED_NU_BITS + 2u);
    const unsigned int spread =
        scaled_step(program, ENGINE_RECORD_PRODUCT,
                    scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_constant(program, 2ULL),
                                scaled_read(program, rate_field), 0u),
                    scaled_step(program, ENGINE_RECORD_SUM, root, scaled_constant(program, 1ULL), 0u), 0u);
    const unsigned int need =
        scaled_up(program,
                  scaled_step(program, ENGINE_RECORD_PRODUCT,
                              scaled_step(program, ENGINE_RECORD_DIFFERENCE, upper, lower, 0u), spread, 0u),
                  whole);
    unsigned int bits = scaled_constant(program, 0ULL);
    for (unsigned int i = 0u; i < 62u; i += 1u)
    {
        bits = scaled_step(program, ENGINE_RECORD_SUM, bits,
                           scaled_above(program, need, scaled_constant(program, (1ULL << i) - 1ULL)), 0u);
    }
    scaled_output(stage, "b", bits, 0);
}

// GABCKE'S CURVES
//
// The coefficient of z^i in C_n(z) is `gamma_(n,i) = 2^(-2n) sum over k <= 3n/4 of d_k^(n) C(i + m, m) pi^(2k - 2n)`
// `phi_((i + m) / 2)`, with `m = 3n - 4k`. It is zero where i + m is odd.
// phi_j is the coefficient of z^(2j) in `F(z) = cos(pi z^2 / 2 + 3 pi / 8) / cos(pi z)`. It is the sum over m' <= j of
// `s_m' |E_(2(j - m'))| / (2^m' m'! (2(j - m'))!) pi^(2j - m')`.
// That is times sin(pi / 8) where m' is even, and cos(pi / 8) where it is odd, with s running +, -, -, + in m' mod 4.
//
// The recurrences (Gabcke's thesis, section 2):
//   - the Euler numbers, by `sum over j <= n of C(2n, 2j) E_2j = 0`.
//   - lambda, by `(l + 1) lambda_(l + 1) = sum over k <= l of 2^(4k + 1) |E_(2k + 2)| lambda_(l - k)`, with
//     `lambda_0 = 1`.
//   - `d^(n + 1)_k = (3n + 1 - 4k)(3n + 2 - 4k) d^(n)_k + d^(n)_(k - 1)`, with `d^(0) = (1)`, and
//     `lambda_((n + 1) / 4)` where `3(n + 1) = 4k`.
//
// Each gamma has a bound below and above at 2^-E.

// x! for each lane x to `top`
static void scaled_factorial_build(ScaledStage *stage, unsigned int top)
{
    ScaledProgram *const program = &stage->program;
    scaled_no_shared(stage);
    const unsigned int lane_index = scaled_lane_below(program, scaled_bits_of(top) + 1u);
    unsigned int acc = scaled_constant(program, 1ULL);
    for (unsigned long long i = 2ULL; i <= top; i += 1ULL)
    {
        acc = scaled_step(program, ENGINE_RECORD_PRODUCT, acc,
                          scaled_step(program, ENGINE_RECORD_SUM, scaled_constant(program, 1ULL),
                                      scaled_step(program, ENGINE_RECORD_PRODUCT,
                                                  scaled_above(program, lane_index, scaled_constant(program, i - 1ULL)),
                                                  scaled_constant(program, i - 1ULL), 0u),
                                      0u),
                          0u);
    }
    scaled_output(stage, "factorial", acc, 0);
}

// C(a, b) = a! / (b! (a - b)!), the factorials' records as all three members, each lane's three read through the index;
// below 2^a, and a at max `top`
static void scaled_binomial_build(ScaledStage *stage, const ScaledStage *factorials, unsigned int top)
{
    ScaledProgram *const program = &stage->program;
    const unsigned int field = scaled_output_field(program, factorials, 0u);
    program->shared_bits = 32u * factorials->layout.out_limbs;
    const unsigned int whole = scaled_step(program, ENGINE_RECORD_FIELD_SIGNED, field, 0u, 0u);
    const unsigned int part = scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_read_before(program, field),
                                          scaled_read_also(program, field), 0u);
    scaled_output(stage, "binomial",
                  scaled_narrow(program, scaled_step(program, ENGINE_RECORD_EXACT_QUOTIENT, whole, part, 0u), top + 1u),
                  0);
}

// one term of the recurrence of the Euler numbers: `-C(2n, 2j) E_2j`. Member 0 is the record of the binomial, and
// member 1 the table of E. Summed over j < n, it is E_2n
static void scaled_euler_build(ScaledStage *stage, const ScaledStage *binomials, unsigned int value_bits)
{
    ScaledProgram *const program = &stage->program;
    const unsigned int c = scaled_output_field(program, binomials, 0u);
    program->shared_bits = 32u * binomials->layout.out_limbs;
    const unsigned int e = scaled_member_field(program, value_bits, 0u);
    scaled_output(stage, "term",
                  scaled_step(program, ENGINE_RECORD_DIFFERENCE, scaled_constant(program, 0ULL),
                              scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_read(program, c),
                                          scaled_read_before(program, e), 0u),
                              0u),
                  0);
    {
        const unsigned int summed[1] = {0u};
        scaled_summed(stage, summed, 1u);
    }
}

// one term of lambda's recurrence, lane k: 2^(4k + 1) |E_(2k + 2)| lambda_(l - k), the table of E as member 0 and that
// of lambda as member 1
static void scaled_lambda_term_build(ScaledStage *stage, unsigned int value_bits, unsigned int lambda_bits,
                                     unsigned int top)
{
    ScaledProgram *const program = &stage->program;
    const unsigned int e = scaled_member_field(program, value_bits, 0u);
    program->shared_bits = 32u * ((value_bits + 31u) / 32u);
    const unsigned int lambda = scaled_member_field(program, lambda_bits, 0u);
    const unsigned int k = scaled_lane_below(program, scaled_bits_of(top) + 1u);
    const unsigned int power =
        scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_constant(program, 2ULL),
                    scaled_raise(program, scaled_constant(program, 16ULL), k, scaled_bits_of(top) + 1u), 0u);
    scaled_output(
        stage, "term",
        scaled_step(program, ENGINE_RECORD_PRODUCT,
                    scaled_step(program, ENGINE_RECORD_PRODUCT, power,
                                scaled_step(program, ENGINE_RECORD_ABSOLUTE, scaled_read(program, e), 0u, 0u), 0u),
                    scaled_read_before(program, lambda), 0u),
        0);
    {
        const unsigned int summed[1] = {0u};
        scaled_summed(stage, summed, 1u);
    }
}

// an exact quotient of the two values of member 0's one record
static void scaled_divide_build(ScaledStage *stage, const ScaledTable &pair)
{
    ScaledProgram *const program = &stage->program;
    const unsigned int top = scaled_table_field(program, pair, 0u);
    const unsigned int bottom = scaled_table_field(program, pair, 1u);
    scaled_shared_table(stage, pair);
    scaled_output(
        stage, "quotient",
        scaled_step(program, ENGINE_RECORD_EXACT_QUOTIENT, scaled_read(program, top), scaled_read(program, bottom), 0u),
        0);
}

// row n + 1 of d, lane k. The one record of member 0 holds lambda_((n + 1) / 4), 3n + 1, 3n + 2, 3(n + 1), and the
// length of row n. Members 1 and 2 are the table of row n, read at k and k - 1, each 0 past the ends of the row
static void scaled_d_build(ScaledStage *stage, const ScaledTable &row_constants, unsigned int value_bits,
                           unsigned int top)
{
    ScaledProgram *const program = &stage->program;
    unsigned int field[5];
    for (unsigned int k = 0u; k < 5u; k += 1u)
    {
        field[k] = scaled_table_field(program, row_constants, k);
    }
    scaled_shared_table(stage, row_constants);
    const unsigned int d = scaled_member_field(program, value_bits, 0u);
    const unsigned int k = scaled_lane_below(program, scaled_bits_of(top) + 1u);
    const unsigned int four_k = scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_constant(program, 4ULL), k, 0u);
    const unsigned int here =
        scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_above(program, scaled_read(program, field[4]), k),
                    scaled_read_before(program, d), 0u);
    const unsigned int before =
        scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_above(program, k, scaled_constant(program, 0ULL)),
                    scaled_read_also(program, d), 0u);
    const unsigned int grown = scaled_step(
        program, ENGINE_RECORD_SUM,
        scaled_step(
            program, ENGINE_RECORD_PRODUCT,
            scaled_step(program, ENGINE_RECORD_PRODUCT,
                        scaled_step(program, ENGINE_RECORD_DIFFERENCE, scaled_read(program, field[1]), four_k, 0u),
                        scaled_step(program, ENGINE_RECORD_DIFFERENCE, scaled_read(program, field[2]), four_k, 0u), 0u),
            here, 0u),
        before, 0u);
    const unsigned int edge = scaled_equal(program, scaled_read(program, field[3]), four_k);
    scaled_output(
        stage, "d",
        scaled_step(
            program, ENGINE_RECORD_SUM, grown,
            scaled_step(program, ENGINE_RECORD_PRODUCT, edge,
                        scaled_step(program, ENGINE_RECORD_DIFFERENCE, scaled_read(program, field[0]), grown, 0u), 0u),
            0u),
        0);
}

// pi^e below and above at 2^-P, lane l for e = l - `least`, by repeated squares with each product read outward at
// 2^-P. For e < 0, it is the reciprocal of pi^|e|, outward. The one record of member 0: pi below and above
static void scaled_pi_power_build(ScaledStage *stage, const ScaledTable &pi, unsigned int precision, unsigned int least,
                                  unsigned int max)
{
    ScaledProgram *const program = &stage->program;
    const unsigned int low_field = scaled_table_field(program, pi, 0u);
    const unsigned int high_field = scaled_table_field(program, pi, 1u);
    scaled_shared_table(stage, pi);
    const unsigned int span = (least > max) ? least : max;
    const unsigned int bits = scaled_bits_of(span);
    const unsigned int lane_index = scaled_lane_below(program, scaled_bits_of(least + max) + 1u);
    const unsigned int shift = scaled_constant(program, least);
    const unsigned int size = scaled_step(
        program, ENGINE_RECORD_ABSOLUTE, scaled_step(program, ENGINE_RECORD_DIFFERENCE, lane_index, shift, 0u), 0u, 0u);
    const unsigned int whole = scaled_power(program, precision);
    const unsigned int one = scaled_constant(program, 1ULL);
    // every power and every square computed is pi^span or less, below 2^(2 span)
    const unsigned int wide = precision + 2u * span + 8u;
    // the power below where `side` is 0 and above where it is 1, each end's chain whole before the other's begins
    auto raise = [&bits, &high_field, &low_field, &program, &size, &whole, &wide](unsigned int side) {
        unsigned int out = whole;
        unsigned int base = scaled_read(program, (side == 0u) ? low_field : high_field);
        for (unsigned int bit = 0u; bit < bits; bit += 1u)
        {
            const unsigned int set =
                scaled_step(program, ENGINE_RECORD_REMAINDER,
                            scaled_step(program, ENGINE_RECORD_QUOTIENT, size, scaled_power(program, bit), 0u),
                            scaled_constant(program, 2ULL), 0u);
            const unsigned int by =
                scaled_step(program, ENGINE_RECORD_SUM, whole,
                            scaled_step(program, ENGINE_RECORD_PRODUCT, set,
                                        scaled_step(program, ENGINE_RECORD_DIFFERENCE, base, whole, 0u), 0u),
                            0u);
            const unsigned int read = scaled_step(program, ENGINE_RECORD_QUOTIENT,
                                                  scaled_step(program, ENGINE_RECORD_PRODUCT, out, by, 0u), whole, 0u);
            out = scaled_narrow(program, (side == 0u) ? read : scaled_step(program, ENGINE_RECORD_SUM, read, set, 0u),
                                wide);
            if (bit + 1u < bits)
            {
                const unsigned int squared = scaled_step(program, ENGINE_RECORD_PRODUCT, base, base, 0u);
                base = scaled_narrow(program,
                                     (side == 0u) ? scaled_step(program, ENGINE_RECORD_QUOTIENT, squared, whole, 0u)
                                                  : scaled_up(program, squared, whole),
                                     wide);
            }
        }
        return out;
    };
    const unsigned int low = raise(0u);
    const unsigned int high = raise(1u);
    const unsigned int below = scaled_above(program, shift, lane_index);
    const unsigned int square = scaled_power(program, 2u * precision);
    const unsigned int low_back = scaled_step(program, ENGINE_RECORD_QUOTIENT, square, high, 0u);
    const unsigned int high_back =
        scaled_step(program, ENGINE_RECORD_SUM, scaled_step(program, ENGINE_RECORD_QUOTIENT, square, low, 0u), one, 0u);
    scaled_output(stage, "low",
                  scaled_step(program, ENGINE_RECORD_SUM, low,
                              scaled_step(program, ENGINE_RECORD_PRODUCT, below,
                                          scaled_step(program, ENGINE_RECORD_DIFFERENCE, low_back, low, 0u), 0u),
                              0u),
                  -(long long)precision);
    scaled_output(stage, "high",
                  scaled_step(program, ENGINE_RECORD_SUM, high,
                              scaled_step(program, ENGINE_RECORD_PRODUCT, below,
                                          scaled_step(program, ENGINE_RECORD_DIFFERENCE, high_back, high, 0u), 0u),
                              0u),
                  -(long long)precision);
}

// sin(pi / 8) and cos(pi / 8) below and above at 2^-P: `(2 -+ 2^(1/2))^(1/2) / 2`. `2^(1/2) 2^P` lies between s and
// s + 1, with `s = floor((2 4^P)^(1/2))`. The code verifies each root against its definition, and each radicand is
// 4^P / 2 or more. Lane 0 gives sin below, lane 1 sin above, lane 2 cos below and lane 3 cos above
static void scaled_eighth_build(ScaledStage *stage, unsigned int precision)
{
    ScaledProgram *const program = &stage->program;
    scaled_no_shared(stage);
    const unsigned int k = scaled_lane_below(program, 3u);
    const unsigned int one = scaled_constant(program, 1ULL);
    const unsigned int two = scaled_constant(program, 2ULL);
    const unsigned int whole = scaled_power(program, precision);
    const unsigned int doubled = scaled_power(program, precision + 1u);
    const unsigned int square =
        scaled_step(program, ENGINE_RECORD_PRODUCT, two, scaled_power(program, 2u * precision), 0u);
    const unsigned int s = scaled_root_from(program, square, 2u * precision + 3u, 2u * precision + 1u);
    const unsigned int s_valid = scaled_root_valid(program, square, s);
    // 2 2^P - s - 1, 2 2^P - s, 2 2^P + s and 2 2^P + s + 1
    const unsigned int turn =
        scaled_step(program, ENGINE_RECORD_DIFFERENCE,
                    scaled_step(program, ENGINE_RECORD_PRODUCT, two, scaled_above(program, k, one), 0u), one, 0u);
    const unsigned int nudge =
        scaled_step(program, ENGINE_RECORD_DIFFERENCE, scaled_equal(program, k, scaled_constant(program, 3ULL)),
                    scaled_equal(program, k, scaled_constant(program, 0ULL)), 0u);
    const unsigned int arg = scaled_step(
        program, ENGINE_RECORD_SUM,
        scaled_step(program, ENGINE_RECORD_SUM, doubled, scaled_step(program, ENGINE_RECORD_PRODUCT, turn, s, 0u), 0u),
        nudge, 0u);
    const unsigned int x = scaled_step(program, ENGINE_RECORD_PRODUCT, arg, whole, 0u);
    const unsigned int r = scaled_root_from(program, x, 2u * precision + 4u, 2u * precision - 1u);
    const unsigned int up =
        scaled_step(program, ENGINE_RECORD_PRODUCT, two, scaled_step(program, ENGINE_RECORD_REMAINDER, k, two, 0u), 0u);
    scaled_output(
        stage, "value",
        scaled_step(program, ENGINE_RECORD_QUOTIENT, scaled_step(program, ENGINE_RECORD_SUM, r, up, 0u), two, 0u),
        -(long long)precision);
    scaled_output(stage, "valid",
                  scaled_step(program, ENGINE_RECORD_PRODUCT, s_valid, scaled_root_valid(program, x, r), 0u), 0);
}

// pi^e sin(pi / 8) and pi^e cos(pi / 8) below and above at 2^-P, lane 2e + w, with w = 0 for sin and 1 for cos.
// Member 0 is the record of the power, through the index. The one record of member 1 holds sin below and above, and
// cos below and above. e is at max `span`, and each is below 2^(P + 2 span)
static void scaled_pi_eighth_build(ScaledStage *stage, const ScaledStage *powers, const ScaledTable &eighth,
                                   unsigned int precision, unsigned int lane_bits, unsigned int span)
{
    ScaledProgram *const program = &stage->program;
    const unsigned int power_low = scaled_output_field(program, powers, 0u);
    const unsigned int power_high = scaled_output_field(program, powers, 1u);
    program->shared_bits = 32u * powers->layout.out_limbs;
    unsigned int r[4];
    for (unsigned int k = 0u; k < 4u; k += 1u)
    {
        r[k] = scaled_table_field(program, eighth, k);
    }
    const unsigned int w = scaled_step(program, ENGINE_RECORD_REMAINDER, scaled_lane_below(program, lane_bits),
                                       scaled_constant(program, 2ULL), 0u);
    const unsigned int r_low =
        scaled_step(program, ENGINE_RECORD_SUM, scaled_read_before(program, r[0]),
                    scaled_step(program, ENGINE_RECORD_PRODUCT, w,
                                scaled_step(program, ENGINE_RECORD_DIFFERENCE, scaled_read_before(program, r[2]),
                                            scaled_read_before(program, r[0]), 0u),
                                0u),
                    0u);
    const unsigned int r_high =
        scaled_step(program, ENGINE_RECORD_SUM, scaled_read_before(program, r[1]),
                    scaled_step(program, ENGINE_RECORD_PRODUCT, w,
                                scaled_step(program, ENGINE_RECORD_DIFFERENCE, scaled_read_before(program, r[3]),
                                            scaled_read_before(program, r[1]), 0u),
                                0u),
                    0u);
    const unsigned int whole = scaled_power(program, precision);
    const unsigned int wide = precision + 2u * span + 8u;
    scaled_output(stage, "low",
                  scaled_narrow(program,
                                scaled_step(program, ENGINE_RECORD_QUOTIENT,
                                            scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_read(program, power_low),
                                                        r_low, 0u),
                                            whole, 0u),
                                wide),
                  -(long long)precision);
    scaled_output(
        stage, "high",
        scaled_narrow(
            program,
            scaled_up(program,
                      scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_read(program, power_high), r_high, 0u), whole),
            wide),
        -(long long)precision);
}

// phi_j below and above at 2^-P, lane `j (top + 1) + m'`. Member 0 is the table of |E_2x| and (2x)! at x = j - m'.
// Member 1 is the records of the factorials at m'. Member 2 is pi^(2j - m') times the eighth of w = m' mod 2.
// Each term reads outward, and is 0 where m' > j. The sum is over m'
static void scaled_phi_build(ScaledStage *stage, const ScaledTable &euler, const ScaledStage *factorials,
                             const ScaledStage *pi_eighths, unsigned int top, unsigned int precision)
{
    ScaledProgram *const program = &stage->program;
    const unsigned int e_field = scaled_table_field(program, euler, 0u);
    const unsigned int even_field = scaled_table_field(program, euler, 1u);
    scaled_shared_table(stage, euler);
    const unsigned int factorial = scaled_output_field(program, factorials, 0u);
    const unsigned int low_field = scaled_output_field(program, pi_eighths, 0u);
    const unsigned int high_field = scaled_output_field(program, pi_eighths, 1u);
    const unsigned int row = top + 1u;
    const unsigned int lane_index = scaled_lane_below(program, scaled_bits_of((unsigned long long)row * row) + 1u);
    const unsigned int j = scaled_step(program, ENGINE_RECORD_QUOTIENT, lane_index, scaled_constant(program, row), 0u);
    const unsigned int mp =
        scaled_step(program, ENGINE_RECORD_REMAINDER, lane_index, scaled_constant(program, row), 0u);
    const unsigned int one = scaled_constant(program, 1ULL);
    const unsigned int valid = scaled_above(program, scaled_step(program, ENGINE_RECORD_SUM, j, one, 0u), mp);
    const unsigned int quarter = scaled_step(program, ENGINE_RECORD_REMAINDER, mp, scaled_constant(program, 4ULL), 0u);
    const unsigned int turned =
        scaled_step(program, ENGINE_RECORD_DIFFERENCE, scaled_above(program, quarter, scaled_constant(program, 0ULL)),
                    scaled_above(program, quarter, scaled_constant(program, 2ULL)), 0u);
    const unsigned int den =
        scaled_step(program, ENGINE_RECORD_PRODUCT,
                    scaled_step(program, ENGINE_RECORD_PRODUCT,
                                scaled_raise(program, scaled_constant(program, 2ULL), mp, scaled_bits_of(top) + 1u),
                                scaled_read_before(program, factorial), 0u),
                    scaled_read(program, even_field), 0u);
    // each term at max 2 pi^(2j) at 2^-P, |E_2x| <= 2 (2x)!, below 2^(P + 4 top + 2)
    const unsigned int wide = 8u + 4u * top;
    const unsigned int e = scaled_step(program, ENGINE_RECORD_ABSOLUTE, scaled_read(program, e_field), 0u, 0u);
    const unsigned int q_low = scaled_narrow(
        program,
        scaled_step(program, ENGINE_RECORD_QUOTIENT,
                    scaled_step(program, ENGINE_RECORD_PRODUCT, e, scaled_read_also(program, low_field), 0u), den, 0u),
        precision + wide);
    const unsigned int q_high = scaled_narrow(
        program,
        scaled_up(program, scaled_step(program, ENGINE_RECORD_PRODUCT, e, scaled_read_also(program, high_field), 0u),
                  den),
        precision + wide);
    const unsigned int both = scaled_step(program, ENGINE_RECORD_SUM, q_low, q_high, 0u);
    const unsigned int low = scaled_step(program, ENGINE_RECORD_DIFFERENCE, q_low,
                                         scaled_step(program, ENGINE_RECORD_PRODUCT, turned, both, 0u), 0u);
    const unsigned int high = scaled_step(program, ENGINE_RECORD_DIFFERENCE, q_high,
                                          scaled_step(program, ENGINE_RECORD_PRODUCT, turned, both, 0u), 0u);
    scaled_output(stage, "low", scaled_step(program, ENGINE_RECORD_PRODUCT, valid, low, 0u), 0);
    scaled_output(stage, "high", scaled_step(program, ENGINE_RECORD_PRODUCT, valid, high, 0u), 0);
    stage->group = row;
    {
        const unsigned int summed[2] = {0u, 1u};
        scaled_summed(stage, summed, 2u);
    }
}

// gamma_(n,i) below and above at 2^-E, lane `(n count + i) 8 + k`:
//   - member 0, the table of d_k^(n), and pi^(2k - 2n) below and above at (n, k).
//   - member 1, the records of the binomials at (i + m, m).
//   - member 2, the table of phi below and above at (i + m) / 2.
//
// Each term reads outward, and is 0 where 4k > 3n or i + n is odd. The sum is over k
static void scaled_gamma_build(ScaledStage *stage, const ScaledTable &d, const ScaledStage *binomials,
                               const ScaledTable &phi, unsigned int top, unsigned int count, unsigned int precision,
                               unsigned int big_e)
{
    ScaledProgram *const program = &stage->program;
    const unsigned int d_field = scaled_table_field(program, d, 0u);
    const unsigned int p_low_field = scaled_table_field(program, d, 1u);
    const unsigned int p_high_field = scaled_table_field(program, d, 2u);
    scaled_shared_table(stage, d);
    const unsigned int c_field = scaled_output_field(program, binomials, 0u);
    const unsigned int f_low_field = scaled_table_field(program, phi, 0u);
    const unsigned int f_high_field = scaled_table_field(program, phi, 1u);
    const unsigned long long lanes = (unsigned long long)(top + 1u) * count * 8ULL;
    const unsigned int lane_index = scaled_lane_below(program, scaled_bits_of(lanes) + 1u);
    const unsigned int n =
        scaled_step(program, ENGINE_RECORD_QUOTIENT, lane_index, scaled_constant(program, 8ULL * count), 0u);
    const unsigned int i =
        scaled_step(program, ENGINE_RECORD_REMAINDER,
                    scaled_step(program, ENGINE_RECORD_QUOTIENT, lane_index, scaled_constant(program, 8ULL), 0u),
                    scaled_constant(program, count), 0u);
    const unsigned int k =
        scaled_step(program, ENGINE_RECORD_REMAINDER, lane_index, scaled_constant(program, 8ULL), 0u);
    const unsigned int one = scaled_constant(program, 1ULL);
    const unsigned int valid = scaled_step(
        program, ENGINE_RECORD_PRODUCT,
        scaled_step(program, ENGINE_RECORD_DIFFERENCE, one,
                    scaled_above(program,
                                 scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_constant(program, 4ULL), k, 0u),
                                 scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_constant(program, 3ULL), n, 0u)),
                    0u),
        scaled_step(program, ENGINE_RECORD_DIFFERENCE, one,
                    scaled_step(program, ENGINE_RECORD_REMAINDER, scaled_step(program, ENGINE_RECORD_SUM, i, n, 0u),
                                scaled_constant(program, 2ULL), 0u),
                    0u),
        0u);
    const unsigned int dc = scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_read(program, d_field),
                                        scaled_read_before(program, c_field), 0u);
    const unsigned int a_low = scaled_step(program, ENGINE_RECORD_PRODUCT, dc, scaled_read(program, p_low_field), 0u);
    const unsigned int a_high = scaled_step(program, ENGINE_RECORD_PRODUCT, dc, scaled_read(program, p_high_field), 0u);
    const unsigned int spread = scaled_step(program, ENGINE_RECORD_DIFFERENCE, a_high, a_low, 0u);
    const unsigned int f_low = scaled_read_also(program, f_low_field);
    const unsigned int f_high = scaled_read_also(program, f_high_field);
    const unsigned int zero = scaled_constant(program, 0ULL);
    const unsigned int low = scaled_step(
        program, ENGINE_RECORD_PRODUCT, f_low,
        scaled_step(program, ENGINE_RECORD_DIFFERENCE, a_high,
                    scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_above(program, f_low, zero), spread, 0u), 0u),
        0u);
    const unsigned int high = scaled_step(
        program, ENGINE_RECORD_PRODUCT, f_high,
        scaled_step(program, ENGINE_RECORD_SUM, a_low,
                    scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_above(program, f_high, zero), spread, 0u), 0u),
        0u);
    const unsigned int divisor =
        scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_power(program, 2u * precision - big_e),
                    scaled_raise(program, scaled_constant(program, 4ULL), n, scaled_bits_of(top) + 1u), 0u);
    scaled_output(stage, "low",
                  scaled_step(program, ENGINE_RECORD_PRODUCT, valid, scaled_down(program, low, divisor), 0u),
                  -(long long)big_e);
    scaled_output(stage, "high",
                  scaled_step(program, ENGINE_RECORD_PRODUCT, valid, scaled_up(program, high, divisor), 0u),
                  -(long long)big_e);
    stage->group = 8u;
    {
        const unsigned int summed[2] = {0u, 1u};
        scaled_summed(stage, summed, 2u);
    }
}

// the spread of each gamma, above less below, member 0's table at the lane, summed over each curve
static void scaled_spread_build(ScaledStage *stage, const ScaledTable &gammas, unsigned int count)
{
    ScaledProgram *const program = &stage->program;
    const unsigned int low = scaled_table_field(program, gammas, 0u);
    const unsigned int high = scaled_table_field(program, gammas, 1u);
    scaled_shared_table(stage, gammas);
    scaled_output(
        stage, "spread",
        scaled_step(program, ENGINE_RECORD_DIFFERENCE, scaled_read(program, high), scaled_read(program, low), 0u), 0);
    stage->group = count;
    {
        const unsigned int summed[1] = {0u};
        scaled_summed(stage, summed, 1u);
    }
}

// the bound B of the verdict at 2^-W for cell nu:
//   - the G of Gabcke, `G = d_K t^(-(2K + 3) / 4)`, at max `d_K (2 pi nu^2)^(-(2K + 3) / 4)`. Its 2^W times, above, is
//     the ceiling of the fourth root of the ceiling of `d_K^4 2^(4W) / (2 pi nu^2)^(2K + 3)`, with pi below read at
//     2^-40.
//   - E_r, from the spreads s_n of the coefficients. Each gamma is within its spread of the stored one, `|z| <= 1`, and
//     `x^(-n - 1/2) <= nu^-n / floor(nu^(1/2))`. It is the ceiling of
//     `sum over n of s_n nu^(K - n) 2^W / (nu^K floor(nu^(1/2)) 2^E)`.
//
// The one record of member 0: pi below, then s_0 to s_K, then nu
static void scaled_bound_build(ScaledStage *stage, const ScaledTable &record, unsigned int top, unsigned int w,
                               unsigned int precision, unsigned int big_e, unsigned long long gabcke_thousandths)
{
    ScaledProgram *const program = &stage->program;
    const unsigned int pi_field = scaled_table_field(program, record, 0u);
    // s_n takes the field n places after that of s_0, the field after pi's
    const unsigned int s = pi_field + 1u;
    for (unsigned int n = 0u; n <= top; n += 1u)
    {
        (void)scaled_table_field(program, record, 1u + n);
    }
    const unsigned int nu_field = scaled_table_field(program, record, 2u + top);
    scaled_shared_table(stage, record);
    const unsigned int nu = scaled_read(program, nu_field);
    const unsigned int coarse = 40u;
    const unsigned int pi_low =
        scaled_narrow(program,
                      scaled_step(program, ENGINE_RECORD_QUOTIENT, scaled_read(program, pi_field),
                                  scaled_power(program, precision - coarse), 0u),
                      coarse + 2u);
    const unsigned int base = scaled_step(program, ENGINE_RECORD_PRODUCT,
                                          scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_constant(program, 2ULL),
                                                      scaled_step(program, ENGINE_RECORD_PRODUCT, nu, nu, 0u), 0u),
                                          pi_low, 0u);
    unsigned int raised = base;
    for (unsigned int k = 1u; k < 2u * top + 3u; k += 1u)
    {
        raised = scaled_step(program, ENGINE_RECORD_PRODUCT, raised, base, 0u);
    }
    const unsigned int d = scaled_constant(program, gabcke_thousandths);
    const unsigned int d2 = scaled_step(program, ENGINE_RECORD_PRODUCT, d, d, 0u);
    const unsigned int thousand = scaled_constant(program, 1000ULL * 1000ULL);
    const unsigned int top_part =
        scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_step(program, ENGINE_RECORD_PRODUCT, d2, d2, 0u),
                    scaled_power(program, 4u * w + (2u * top + 3u) * coarse), 0u);
    const unsigned int bottom =
        scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_step(program, ENGINE_RECORD_PRODUCT, thousand, thousand, 0u),
                    raised, 0u);
    const unsigned int x = scaled_narrow(program, scaled_up(program, top_part, bottom),
                                         4u * w + 4u * scaled_bits_of(gabcke_thousandths) + 2u);
    const unsigned int r = scaled_root(program, x, 4u * w + 4u * scaled_bits_of(gabcke_thousandths) + 2u);
    const unsigned int ceiling =
        scaled_step(program, ENGINE_RECORD_SUM, r,
                    scaled_above(program, x, scaled_step(program, ENGINE_RECORD_PRODUCT, r, r, 0u)), 0u);
    const unsigned int r2 = scaled_root(program, ceiling, 2u * w + 2u * scaled_bits_of(gabcke_thousandths) + 3u);
    const unsigned int gabcke =
        scaled_step(program, ENGINE_RECORD_SUM, r2,
                    scaled_above(program, ceiling, scaled_step(program, ENGINE_RECORD_PRODUCT, r2, r2, 0u)), 0u);
    unsigned int reads = scaled_constant(program, 0ULL);
    unsigned int power = scaled_constant(program, 1ULL);
    for (unsigned int n = top + 1u; n > 0u; n -= 1u)
    {
        reads =
            scaled_step(program, ENGINE_RECORD_SUM, reads,
                        scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_read(program, s + n - 1u), power, 0u), 0u);
        power = scaled_step(program, ENGINE_RECORD_PRODUCT, power, nu, 0u);
    }
    const unsigned int root_nu = scaled_root(program, nu, SCALED_NU_BITS + 1u);
    const unsigned int over =
        scaled_step(program, ENGINE_RECORD_PRODUCT,
                    scaled_step(program, ENGINE_RECORD_PRODUCT,
                                scaled_step(program, ENGINE_RECORD_QUOTIENT, power, nu, 0u), root_nu, 0u),
                    scaled_power(program, big_e), 0u);
    const unsigned int reads_bound =
        scaled_up(program, scaled_step(program, ENGINE_RECORD_PRODUCT, reads, scaled_power(program, w), 0u), over);
    scaled_output(stage, "bound", scaled_step(program, ENGINE_RECORD_SUM, gabcke, reads_bound, 0u), -(long long)w);
    scaled_output(stage, "gabcke", gabcke, -(long long)w);
    scaled_output(stage, "reads", reads_bound, -(long long)w);
    scaled_output(stage, "valid",
                  scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_root_valid(program, x, r),
                              scaled_root_valid(program, ceiling, r2), 0u),
                  0);
}

// N at points a and e by the method of Turing. The one record of member 0 holds these:
//   - the sums of the Turing stage: below_theta, below_zeros, below_count, past_theta, past_zeros and past_count.
//   - U^4 at points 0, a, e and the last.
//   - pi below and above at 2^-P, and ln 2 above at 2^-P.
//
// Let `D = U_a^4 - U_0^4`, with t at max `2 pi U^4 / 16^b`. Then `B = 2.067 + 0.059 ln t_2` (Trudgian, Improvements
// to Turing's method, Theorem 2.2). ln t_2 is at max the bits of the ceiling of the bound of t_2, times ln 2.
//   - `N(T_a) D 2^W >= D 2^W + below_theta + (below_zeros - U_0^4 below_count) 2^W - B 16^b 2^W / (2 pi)`.
//   - `N(T_e) D' 2^W <= D' 2^W + B' 16^b 2^W / (2 pi) + past_theta - (U_l^4 past_count - past_zeros) 2^W`, with
//     `D' = U_l^4 - U_e^4`.
//
// N is whole: the least whole number at or above the first, and the greatest at or below the second
static void scaled_count_build(ScaledStage *stage, const ScaledTable &record, unsigned int b, unsigned int w,
                               unsigned int precision)
{
    ScaledProgram *const program = &stage->program;
    unsigned int field[13];
    for (unsigned int k = 0u; k < 13u; k += 1u)
    {
        field[k] = scaled_table_field(program, record, k);
    }
    scaled_shared_table(stage, record);
    unsigned int v[13];
    for (unsigned int k = 0u; k < 13u; k += 1u)
    {
        v[k] = scaled_read(program, field[k]);
    }
    const unsigned int big_w = scaled_power(program, w);
    const unsigned int sixteen = scaled_power(program, 4u * b);
    const unsigned int whole = scaled_power(program, precision);
    // B 16^b 2^W / (2 pi) above, at t = 2 pi U^4 / 16^b
    auto trudgian = [&big_w, &program, &sixteen, &v, &whole](unsigned int fourth) {
        const unsigned int t =
            scaled_up(program,
                      scaled_step(program, ENGINE_RECORD_PRODUCT,
                                  scaled_step(program, ENGINE_RECORD_SUM, v[11], v[11], 0u), fourth, 0u),
                      scaled_step(program, ENGINE_RECORD_PRODUCT, sixteen, whole, 0u));
        unsigned int bits = scaled_constant(program, 0ULL);
        for (unsigned int i = 0u; i < 62u; i += 1u)
        {
            bits = scaled_step(program, ENGINE_RECORD_SUM, bits,
                               scaled_above(program, t, scaled_constant(program, (1ULL << i) - 1ULL)), 0u);
        }
        const unsigned int top =
            scaled_step(program, ENGINE_RECORD_SUM,
                        scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_constant(program, 2067ULL), whole, 0u),
                        scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_constant(program, 59ULL),
                                    scaled_step(program, ENGINE_RECORD_PRODUCT, bits, v[12], 0u), 0u),
                        0u);
        return scaled_up(program,
                         scaled_step(program, ENGINE_RECORD_PRODUCT,
                                     scaled_step(program, ENGINE_RECORD_PRODUCT, top, sixteen, 0u), big_w, 0u),
                         scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_constant(program, 2000ULL), v[10], 0u));
    };
    const unsigned int below_d = scaled_step(program, ENGINE_RECORD_DIFFERENCE, v[7], v[6], 0u);
    const unsigned int below_scale = scaled_step(program, ENGINE_RECORD_PRODUCT, below_d, big_w, 0u);
    const unsigned int below_top = scaled_step(
        program, ENGINE_RECORD_DIFFERENCE,
        scaled_step(program, ENGINE_RECORD_SUM, scaled_step(program, ENGINE_RECORD_SUM, below_scale, v[0], 0u),
                    scaled_step(program, ENGINE_RECORD_PRODUCT,
                                scaled_step(program, ENGINE_RECORD_DIFFERENCE, v[1],
                                            scaled_step(program, ENGINE_RECORD_PRODUCT, v[6], v[2], 0u), 0u),
                                big_w, 0u),
                    0u),
        trudgian(v[7]), 0u);
    scaled_output(stage, "low",
                  scaled_step(program, ENGINE_RECORD_QUOTIENT,
                              scaled_step(program, ENGINE_RECORD_DIFFERENCE,
                                          scaled_step(program, ENGINE_RECORD_SUM, below_top, below_scale, 0u),
                                          scaled_constant(program, 1ULL), 0u),
                              below_scale, 0u),
                  0);
    const unsigned int past_d = scaled_step(program, ENGINE_RECORD_DIFFERENCE, v[9], v[8], 0u);
    const unsigned int past_scale = scaled_step(program, ENGINE_RECORD_PRODUCT, past_d, big_w, 0u);
    const unsigned int past_top =
        scaled_step(program, ENGINE_RECORD_DIFFERENCE,
                    scaled_step(program, ENGINE_RECORD_SUM,
                                scaled_step(program, ENGINE_RECORD_SUM, past_scale, trudgian(v[9]), 0u), v[3], 0u),
                    scaled_step(program, ENGINE_RECORD_PRODUCT,
                                scaled_step(program, ENGINE_RECORD_DIFFERENCE,
                                            scaled_step(program, ENGINE_RECORD_PRODUCT, v[9], v[5], 0u), v[4], 0u),
                                big_w, 0u),
                    0u);
    scaled_output(stage, "high", scaled_step(program, ENGINE_RECORD_QUOTIENT, past_top, past_scale, 0u), 0);
}

// EULER-MACLAURIN
//
// Below cell 10, neither the bound of Gabcke nor that of Trudgian is valid. The code takes zeta by Euler-Maclaurin
// to M terms (Johansson, arXiv:1309.2877, Theorem 1, at a = 1):
//   - `zeta(s) = sum over n < N of n^(-s) + N^(-s) C + R`.
//   - `C = N / (s - 1) + 1/2 + sum over k <= M of tau_k`.
//   - `tau_k = (B_2k / (2k)!) (s)_(2k - 1) N^(1 - 2k)`.
//   - `|R| <= 4 |(s)_2M| / ((2 pi)^2M (2M - 1/2) N^(2M - 1/2))`.
//
// theta~, the lower end of theta / pi times pi, is an exact value. `X = Re(exp(i theta~) zeta(1/2 + i t))` is
// `Z cos(theta~ - theta)`. Where the bracket of theta is narrower than pi / 2, X has the sign of Z.
// X is the head, plus T, plus `Re(exp(i theta~) R)`, at max |R|:
//   - the head is `sum over n < N of n^(-1/2) cos(pi phi_n)`, with `phi_n = theta~ / pi - 2 u^4 ln n`, by the
//     phase, cos and term stages.
//   - `T = Re(exp(i theta~) N^(-s) C)`.
//
// The head does not double, and the error of theta enters only through the width of its bracket.
//
// The Bernoulli numbers are whole times `D = (2M + 1)!`. The denominator of B_m is the product of the primes p for
// which p - 1 divides m (von Staudt and Clausen), each at max m + 1.
// With `I_m = D B_m`, `I_0 = D`, and `sum over j <= m of C(m + 1, j) B_j = 0`, it follows that
// `I_m = -(sum over j < m of C(m + 1, j) I_j) / (m + 1)`, an exact quotient.

// the N of the cell for Euler-Maclaurin to M terms. It is the least N with `pi^2 N^2 >= (2M - 1/2)^2 + t^2` at the top
// of the cell, `t = 2 pi (nu + 1)^2`. Then `|s + j| <= pi N` for each j < 2M across it.
// `N = floor(X^(1/2)) + 1`, with X above `((4M - 1)^2 4^P + 16 Pi_hi^2 (nu + 1)^4) / (4 Pi_lo^2)`, and pi below and
// above at 2^-P.
//
// The bound of Johansson is then at max `8 N^(1/2) / (4^M (4M - 1))`. Above at 2^-W, it is the quotient of
// `8 (floor(N^(1/2)) + 1) 2^W` by `4^M (4M - 1)`, and one more.
// The one record of member 0: pi below and above at 2^-P, and nu
static void scaled_em_n_build(ScaledStage *stage, const ScaledTable &record, unsigned int precision, unsigned int w,
                              unsigned int m)
{
    ScaledProgram *const program = &stage->program;
    const unsigned int low_field = scaled_table_field(program, record, 0u);
    const unsigned int high_field = scaled_table_field(program, record, 1u);
    const unsigned int nu_field = scaled_table_field(program, record, 2u);
    scaled_shared_table(stage, record);
    const unsigned int pi_low = scaled_read(program, low_field);
    const unsigned int pi_high = scaled_read(program, high_field);
    const unsigned int next =
        scaled_step(program, ENGINE_RECORD_SUM, scaled_read(program, nu_field), scaled_constant(program, 1ULL), 0u);
    const unsigned int next_square = scaled_step(program, ENGINE_RECORD_PRODUCT, next, next, 0u);
    const unsigned long long odd = 4ULL * m - 1ULL;
    const unsigned int top =
        scaled_step(program, ENGINE_RECORD_SUM,
                    scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_constant(program, odd * odd),
                                scaled_power(program, 2u * precision), 0u),
                    scaled_step(program, ENGINE_RECORD_PRODUCT,
                                scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_constant(program, 16ULL),
                                            scaled_step(program, ENGINE_RECORD_PRODUCT, pi_high, pi_high, 0u), 0u),
                                scaled_step(program, ENGINE_RECORD_PRODUCT, next_square, next_square, 0u), 0u),
                    0u);
    const unsigned int bottom = scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_constant(program, 4ULL),
                                            scaled_step(program, ENGINE_RECORD_PRODUCT, pi_low, pi_low, 0u), 0u);
    const unsigned int x_bits = 4u * SCALED_NU_BITS + 8u;
    const unsigned int x = scaled_narrow(program, scaled_up(program, top, bottom), x_bits);
    const unsigned int r = scaled_root(program, x, x_bits);
    const unsigned int n = scaled_step(program, ENGINE_RECORD_SUM, r, scaled_constant(program, 1ULL), 0u);
    const unsigned int root_n = scaled_root(program, n, x_bits / 2u + 1u);
    const unsigned int bound = scaled_up(
        program,
        scaled_step(program, ENGINE_RECORD_PRODUCT,
                    scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_constant(program, 8ULL),
                                scaled_step(program, ENGINE_RECORD_SUM, root_n, scaled_constant(program, 1ULL), 0u),
                                0u),
                    scaled_power(program, w), 0u),
        scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_power(program, 2u * m), scaled_constant(program, odd), 0u));
    scaled_output(stage, "n", n, 0);
    scaled_output(stage, "bound", bound, -(long long)w);
    scaled_output(stage, "valid",
                  scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_root_valid(program, x, r),
                              scaled_root_valid(program, n, root_n), 0u),
                  0);
}

// C at the point, with `s = 1/2 + i t` and `t = 2 pi U^4 / 16^b`. Its real and imaginary parts are below and above
// at 2^-X, each value a bracket [lo, hi] at 2^-X. The ends of t are `2 pi U^4 / 16^b`, read outward with pi below
// and above.
// With t >= 2 pi, past 1/2, both parts of `N / (s - 1) = -2N / (1 + 4t^2) - i 4N t / (1 + 4t^2)` rise in t. Each end
// reads at the same end of t, outward.
//
// `P_k = (s)_(2k - 1) / N^(2k - 1)`, with `P_1 = s / N` and `P_(k + 1) = P_k (s + 2k - 1) (s + 2k) / N^2`.
// Each factor is `(a + i t) / N`, with `a = j + 1/2`. The real part is `Re a - Im t`, and the imaginary part
// `Re t + Im a`.
// The products with t are at their least and greatest over the two brackets, with t positive. Each quotient by
// `N 2^X` reads outward.
//
// `|s + j| <= pi N`, and `|P_k| <= pi^(2k - 1) < 2^65` at k <= 20. `tau_k = I_2k P_k / (D (2k)!)`, with the product
// with I_2k taken by its sign.
//
// The one record of member 0: U_0, pi below and above at 2^-P, N, D, then I_2k and (2k)! for k to M
static void scaled_em_c_build(ScaledStage *stage, unsigned int b, unsigned int x, unsigned int precision,
                              unsigned int first_bits, const unsigned int *widths, unsigned int width_count)
{
    ScaledProgram *const program = &stage->program;
    program->shared_bits = 0u;
    const unsigned int first_field = scaled_field(program, first_bits);
    const unsigned int pi_low_field = scaled_field(program, widths[0]);
    const unsigned int pi_high_field = scaled_field(program, widths[1]);
    const unsigned int n_field = scaled_field(program, SCALED_NU_BITS + 1u);
    const unsigned int d_field = scaled_field(program, widths[2]);
    const unsigned int terms = (width_count - 3u) / 2u;
    // the fields of I_2k and (2k)! alternate after D's: I_2k is the field 2k + 1 after it, and (2k)! the field 2k + 2
    for (unsigned int k = 0u; k < terms; k += 1u)
    {
        (void)scaled_field(program, widths[3u + 2u * k]);
        (void)scaled_field(program, widths[4u + 2u * k]);
    }
    const unsigned int zero = scaled_constant(program, 0ULL);
    const unsigned int lane_index = scaled_lane(program, b);
    const unsigned int big_u =
        scaled_step(program, ENGINE_RECORD_SUM, lane_index, scaled_read(program, first_field), 0u);
    const unsigned int u2 = scaled_step(program, ENGINE_RECORD_PRODUCT, big_u, big_u, 0u);
    const unsigned int u4 = scaled_step(program, ENGINE_RECORD_PRODUCT, u2, u2, 0u);
    const unsigned int n = scaled_read(program, n_field);
    const unsigned int t_scale = scaled_power(program, 4u * b + precision);
    const unsigned int t_lift = scaled_step(program, ENGINE_RECORD_PRODUCT, u4, scaled_power(program, x + 1u), 0u);
    const unsigned int t_bits = x + 2u * SCALED_NU_BITS + 4u;
    const unsigned int t_low = scaled_narrow(
        program,
        scaled_down(program,
                    scaled_step(program, ENGINE_RECORD_PRODUCT, t_lift, scaled_read(program, pi_low_field), 0u),
                    t_scale),
        t_bits);
    const unsigned int t_high = scaled_narrow(
        program,
        scaled_up(program, scaled_step(program, ENGINE_RECORD_PRODUCT, t_lift, scaled_read(program, pi_high_field), 0u),
                  t_scale),
        t_bits);
    const unsigned int dt = scaled_step(program, ENGINE_RECORD_DIFFERENCE, t_high, t_low, 0u);
    const unsigned int whole = scaled_power(program, x);
    const unsigned int square = scaled_power(program, 2u * x);
    const unsigned int four = scaled_constant(program, 4ULL);
    // C's parts are below N / t + 3/2 in size, and P_k's below 2^65
    const unsigned int c_bits = x + SCALED_NU_BITS + 8u;
    const unsigned int p_bits = x + 70u;
    auto den = [&four, &program, &square](unsigned int t) {
        return scaled_step(program, ENGINE_RECORD_SUM, square,
                           scaled_step(program, ENGINE_RECORD_PRODUCT, four,
                                       scaled_step(program, ENGINE_RECORD_PRODUCT, t, t, 0u), 0u),
                           0u);
    };
    const unsigned int den_low = den(t_low);
    const unsigned int den_high = den(t_high);
    const unsigned int minus_two_n =
        scaled_step(program, ENGINE_RECORD_DIFFERENCE, zero,
                    scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_constant(program, 2ULL), n, 0u), 0u);
    const unsigned int re_top =
        scaled_step(program, ENGINE_RECORD_PRODUCT, minus_two_n, scaled_power(program, 3u * x), 0u);
    const unsigned int im_top = scaled_step(
        program, ENGINE_RECORD_PRODUCT,
        scaled_step(program, ENGINE_RECORD_PRODUCT, minus_two_n, scaled_constant(program, 2ULL), 0u), square, 0u);
    const unsigned int half = scaled_power(program, x - 1u);
    unsigned int c_re_low = scaled_wrap(
        program, scaled_step(program, ENGINE_RECORD_SUM, scaled_down(program, re_top, den_low), half, 0u), c_bits);
    unsigned int c_re_high = scaled_wrap(
        program, scaled_step(program, ENGINE_RECORD_SUM, scaled_up(program, re_top, den_high), half, 0u), c_bits);
    unsigned int c_im_low = scaled_wrap(
        program, scaled_down(program, scaled_step(program, ENGINE_RECORD_PRODUCT, im_top, t_low, 0u), den_low), c_bits);
    unsigned int c_im_high = scaled_wrap(
        program, scaled_up(program, scaled_step(program, ENGINE_RECORD_PRODUCT, im_top, t_high, 0u), den_high), c_bits);
    unsigned int p_re_low = scaled_wrap(program, scaled_down(program, half, n), p_bits);
    unsigned int p_re_high = scaled_wrap(program, scaled_up(program, half, n), p_bits);
    unsigned int p_im_low = scaled_wrap(program, scaled_down(program, t_low, n), p_bits);
    unsigned int p_im_high = scaled_wrap(program, scaled_up(program, t_high, n), p_bits);
    // the least and greatest of v t over v's bracket and t's, t positive
    auto least = [&dt, &program, &t_low, &zero](unsigned int v_low) {
        return scaled_step(program, ENGINE_RECORD_SUM, scaled_step(program, ENGINE_RECORD_PRODUCT, v_low, t_low, 0u),
                           scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_above(program, zero, v_low),
                                       scaled_step(program, ENGINE_RECORD_PRODUCT, v_low, dt, 0u), 0u),
                           0u);
    };
    auto max = [&dt, &program, &t_high, &zero](unsigned int v_high) {
        return scaled_step(program, ENGINE_RECORD_DIFFERENCE,
                           scaled_step(program, ENGINE_RECORD_PRODUCT, v_high, t_high, 0u),
                           scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_above(program, zero, v_high),
                                       scaled_step(program, ENGINE_RECORD_PRODUCT, v_high, dt, 0u), 0u),
                           0u);
    };
    const unsigned int divisor = scaled_step(program, ENGINE_RECORD_PRODUCT, n, whole, 0u);
    auto factor = [&divisor, &half, &least, &max, &p_bits, &p_im_high, &p_im_low, &p_re_high, &p_re_low,
                   &program](unsigned long long j) {
        const unsigned int a =
            scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_constant(program, 2ULL * j + 1ULL), half, 0u);
        const unsigned int re_low =
            scaled_step(program, ENGINE_RECORD_DIFFERENCE, scaled_step(program, ENGINE_RECORD_PRODUCT, p_re_low, a, 0u),
                        max(p_im_high), 0u);
        const unsigned int re_high =
            scaled_step(program, ENGINE_RECORD_DIFFERENCE,
                        scaled_step(program, ENGINE_RECORD_PRODUCT, p_re_high, a, 0u), least(p_im_low), 0u);
        const unsigned int im_low = scaled_step(program, ENGINE_RECORD_SUM, least(p_re_low),
                                                scaled_step(program, ENGINE_RECORD_PRODUCT, p_im_low, a, 0u), 0u);
        const unsigned int im_high = scaled_step(program, ENGINE_RECORD_SUM, max(p_re_high),
                                                 scaled_step(program, ENGINE_RECORD_PRODUCT, p_im_high, a, 0u), 0u);
        p_re_low = scaled_wrap(program, scaled_down(program, re_low, divisor), p_bits);
        p_re_high = scaled_wrap(program, scaled_up(program, re_high, divisor), p_bits);
        p_im_low = scaled_wrap(program, scaled_down(program, im_low, divisor), p_bits);
        p_im_high = scaled_wrap(program, scaled_up(program, im_high, divisor), p_bits);
    };
    const unsigned int d = scaled_read(program, d_field);
    for (unsigned int k = 0u; k < terms; k += 1u)
    {
        if (k > 0u)
        {
            factor(2ULL * k - 1ULL);
            factor(2ULL * k);
        }
        // I_2k times P_k's bracket: the ends as they are where I_2k is positive, swapped where it is negative
        const unsigned int i = scaled_read(program, d_field + 2u * k + 1u);
        const unsigned int turned = scaled_above(program, zero, i);
        const unsigned int over =
            scaled_step(program, ENGINE_RECORD_PRODUCT, d, scaled_read(program, d_field + 2u * k + 2u), 0u);
        auto add = [&c_bits, &i, &over, &program, &turned](unsigned int *low, unsigned int *high, unsigned int p_low,
                                                           unsigned int p_high) {
            const unsigned int at_low = scaled_step(program, ENGINE_RECORD_PRODUCT, i, p_low, 0u);
            const unsigned int at_high = scaled_step(program, ENGINE_RECORD_PRODUCT, i, p_high, 0u);
            const unsigned int swap =
                scaled_step(program, ENGINE_RECORD_PRODUCT, turned,
                            scaled_step(program, ENGINE_RECORD_DIFFERENCE, at_high, at_low, 0u), 0u);
            *low = scaled_wrap(
                program,
                scaled_step(program, ENGINE_RECORD_SUM, *low,
                            scaled_down(program, scaled_step(program, ENGINE_RECORD_SUM, at_low, swap, 0u), over), 0u),
                c_bits);
            *high = scaled_wrap(
                program,
                scaled_step(program, ENGINE_RECORD_SUM, *high,
                            scaled_up(program, scaled_step(program, ENGINE_RECORD_DIFFERENCE, at_high, swap, 0u), over),
                            0u),
                c_bits);
        };
        add(&c_re_low, &c_re_high, p_re_low, p_re_high);
        add(&c_im_low, &c_im_high, p_im_low, p_im_high);
    }
    scaled_output(stage, "re_low", c_re_low, -(long long)x);
    scaled_output(stage, "re_high", c_re_high, -(long long)x);
    scaled_output(stage, "im_low", c_im_low, -(long long)x);
    scaled_output(stage, "im_high", c_im_high, -(long long)x);
}

// `T = Re(exp(i theta~) N^(-s) C) = N^(-1/2) (cos(pi Q) Re C - sin(pi Q) Im C)`, with
// `Q = theta~ / pi - 2 u^4 ln N`, below and above at 2^-X. It reads the records of C as member 1, and those of theta
// as member 2.
// `Q 2^W` lies in [a, c], as the phase stage reads it. The cos and term stages bound cos(pi Q) as they bound
// cos(pi phi), within `(B + 4 (c - a)) 2^-W` of s v.
// `sin(pi Q) = cos(pi (Q - 1/2))`, the same from `a - 2^(W - 1)`.
// Each product of two brackets takes the least and greatest of its four corners, and the bracket of N^(-1/2) is
// positive.
//
// The outputs: T below, the denominator 1, [the bracket of theta is narrower than 1/2 at 2^-Y], and T above.
// The one record of member 0: U_0, ln N below and above and N^(-1/2) below and above at 2^-W, B, and the magnitudes
// of the k_j
static void scaled_em_tail_build(ScaledStage *stage, unsigned int b, unsigned int w, const unsigned int *widths,
                                 const unsigned int *k_bits, unsigned int terms, const ScaledStage *c_stage,
                                 const ScaledStage *theta)
{
    ScaledProgram *const program = &stage->program;
    program->shared_bits = 0u;
    unsigned int field[6];
    for (unsigned int k = 0u; k < 6u; k += 1u)
    {
        field[k] = scaled_field(program, widths[k]);
    }
    // k_j takes the field j places after that of k_0, the field after the six before it
    const unsigned int coefficient_field = field[5] + 1u;
    for (unsigned int j = 0u; j < terms; j += 1u)
    {
        (void)scaled_field(program, k_bits[j]);
    }
    unsigned int c_field[4];
    for (unsigned int k = 0u; k < 4u; k += 1u)
    {
        c_field[k] = scaled_output_field(program, c_stage, k);
    }
    const unsigned int theta_low_field = scaled_output_field(program, theta, 0u);
    const unsigned int theta_high_field = scaled_output_field(program, theta, 1u);
    const unsigned int y = (unsigned int)(-theta->exponents[0]);
    const unsigned int x = (unsigned int)(-c_stage->exponents[0]);
    const unsigned int zero = scaled_constant(program, 0ULL);
    const unsigned int one = scaled_constant(program, 1ULL);
    const unsigned int lane_index = scaled_lane(program, b);
    const unsigned int big_u = scaled_step(program, ENGINE_RECORD_SUM, lane_index, scaled_read(program, field[0]), 0u);
    const unsigned int u2 = scaled_step(program, ENGINE_RECORD_PRODUCT, big_u, big_u, 0u);
    const unsigned int sixteen = scaled_power(program, 4u * b);
    const unsigned int slope =
        scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_step(program, ENGINE_RECORD_PRODUCT, u2, u2, 0u),
                    scaled_power(program, y - w + 1u), 0u);
    const unsigned int theta_low = scaled_read_also(program, theta_low_field);
    const unsigned int base = scaled_step(program, ENGINE_RECORD_PRODUCT, theta_low, sixteen, 0u);
    const unsigned int unit = scaled_step(program, ENGINE_RECORD_PRODUCT, sixteen, scaled_power(program, y - w), 0u);
    const unsigned int a = scaled_step(
        program, ENGINE_RECORD_DIFFERENCE,
        scaled_step(program, ENGINE_RECORD_QUOTIENT,
                    scaled_step(program, ENGINE_RECORD_DIFFERENCE, base,
                                scaled_step(program, ENGINE_RECORD_PRODUCT, slope, scaled_read(program, field[2]), 0u),
                                0u),
                    unit, 0u),
        one, 0u);
    const unsigned int c = scaled_step(
        program, ENGINE_RECORD_SUM,
        scaled_step(program, ENGINE_RECORD_QUOTIENT,
                    scaled_step(program, ENGINE_RECORD_DIFFERENCE, base,
                                scaled_step(program, ENGINE_RECORD_PRODUCT, slope, scaled_read(program, field[1]), 0u),
                                0u),
                    unit, 0u),
        one, 0u);
    const unsigned int whole = scaled_power(program, w);
    const unsigned int period = scaled_step(program, ENGINE_RECORD_SUM, whole, whole, 0u);
    const unsigned int square = scaled_power(program, 2u * w);
    const unsigned int lift = scaled_power(program, 16u);
    const unsigned int cos_x = w + 16u;
    // c - a represented within W + 3 bits as the phase stage represents it, and (B + 4 (c - a)) 2^-W at 2^-(W + 16)
    const unsigned int spread = scaled_step(program, ENGINE_RECORD_DIFFERENCE, c, a, 0u);
    const unsigned int remainder = scaled_step(program, ENGINE_RECORD_REMAINDER, spread, period, 0u);
    const unsigned int bounded = scaled_wrap(
        program,
        scaled_step(program, ENGINE_RECORD_SUM, remainder,
                    scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_above(program, spread, remainder), period, 0u),
                    0u),
        w + 4u);
    const unsigned int extra = scaled_step(
        program, ENGINE_RECORD_PRODUCT,
        scaled_step(program, ENGINE_RECORD_SUM, scaled_read(program, field[5]),
                    scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_constant(program, 4ULL), bounded, 0u), 0u),
        lift, 0u);
    // `cos(pi q 2^-W)` for q in [p, p + c - a], below and above at 2^-(W + 16), as the phase, cos and term stages bound
    // it. The remainder of p by 2^(W + 1) lies within W + 2 bits
    auto cosine = [&coefficient_field, &cos_x, &extra, &lift, &one, &period, &program, &square, &terms, &w, &whole,
                   &zero](unsigned int p, unsigned int *low_out, unsigned int *high_out) {
        const unsigned int m = scaled_step(
            program, ENGINE_RECORD_ABSOLUTE,
            scaled_wrap(program, scaled_step(program, ENGINE_RECORD_REMAINDER, p, period, 0u), w + 3u), 0u, 0u);
        const unsigned int past_whole = scaled_above(program, m, whole);
        const unsigned int m1 =
            scaled_step(program, ENGINE_RECORD_SUM, m,
                        scaled_step(program, ENGINE_RECORD_PRODUCT, past_whole,
                                    scaled_step(program, ENGINE_RECORD_DIFFERENCE, period,
                                                scaled_step(program, ENGINE_RECORD_SUM, m, m, 0u), 0u),
                                    0u),
                        0u);
        const unsigned int past_half = scaled_above(program, m1, scaled_power(program, w - 1u));
        const unsigned int m2 =
            scaled_step(program, ENGINE_RECORD_SUM, m1,
                        scaled_step(program, ENGINE_RECORD_PRODUCT, past_half,
                                    scaled_step(program, ENGINE_RECORD_DIFFERENCE, whole,
                                                scaled_step(program, ENGINE_RECORD_SUM, m1, m1, 0u), 0u),
                                    0u),
                        0u);
        const unsigned int sign = scaled_step(program, ENGINE_RECORD_DIFFERENCE, one,
                                              scaled_step(program, ENGINE_RECORD_SUM, past_half, past_half, 0u), 0u);
        const unsigned int v = scaled_step(program, ENGINE_RECORD_PRODUCT, m2, m2, 0u);
        auto coefficient = [&coefficient_field, &lift, &program, &zero](unsigned int j) {
            const unsigned int positioned =
                scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_read(program, coefficient_field + j), lift, 0u);
            return (j % 2u == 0u) ? positioned : scaled_step(program, ENGINE_RECORD_DIFFERENCE, zero, positioned, 0u);
        };
        const unsigned int wide = cos_x + 4u;
        unsigned int low = coefficient(terms - 1u);
        unsigned int high = low;
        for (unsigned int j = terms - 1u; j > 0u; j -= 1u)
        {
            const unsigned int g = coefficient(j - 1u);
            low = scaled_wrap(
                program,
                scaled_step(program, ENGINE_RECORD_SUM,
                            scaled_down(program, scaled_step(program, ENGINE_RECORD_PRODUCT, low, v, 0u), square), g,
                            0u),
                wide);
            high = scaled_wrap(
                program,
                scaled_step(program, ENGINE_RECORD_SUM,
                            scaled_up(program, scaled_step(program, ENGINE_RECORD_PRODUCT, high, v, 0u), square), g,
                            0u),
                wide);
        }
        const unsigned int positive = scaled_above(program, sign, zero);
        const unsigned int first =
            scaled_step(program, ENGINE_RECORD_SUM, high,
                        scaled_step(program, ENGINE_RECORD_PRODUCT, positive,
                                    scaled_step(program, ENGINE_RECORD_DIFFERENCE, low, high, 0u), 0u),
                        0u);
        const unsigned int second =
            scaled_step(program, ENGINE_RECORD_SUM, low,
                        scaled_step(program, ENGINE_RECORD_PRODUCT, positive,
                                    scaled_step(program, ENGINE_RECORD_DIFFERENCE, high, low, 0u), 0u),
                        0u);
        *low_out = scaled_step(program, ENGINE_RECORD_DIFFERENCE,
                               scaled_step(program, ENGINE_RECORD_PRODUCT, sign, first, 0u), extra, 0u);
        *high_out = scaled_step(program, ENGINE_RECORD_SUM,
                                scaled_step(program, ENGINE_RECORD_PRODUCT, sign, second, 0u), extra, 0u);
    };
    unsigned int cos_low = 0u;
    unsigned int cos_high = 0u;
    unsigned int sin_low = 0u;
    unsigned int sin_high = 0u;
    cosine(a, &cos_low, &cos_high);
    cosine(scaled_step(program, ENGINE_RECORD_DIFFERENCE, a, scaled_power(program, w - 1u), 0u), &sin_low, &sin_high);
    // the least and greatest of l r over two brackets
    auto lesser = [&program](unsigned int p, unsigned int q) {
        return scaled_step(program, ENGINE_RECORD_DIFFERENCE, p,
                           scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_above(program, p, q),
                                       scaled_step(program, ENGINE_RECORD_DIFFERENCE, p, q, 0u), 0u),
                           0u);
    };
    auto greater = [&program](unsigned int p, unsigned int q) {
        return scaled_step(program, ENGINE_RECORD_SUM, p,
                           scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_above(program, q, p),
                                       scaled_step(program, ENGINE_RECORD_DIFFERENCE, q, p, 0u), 0u),
                           0u);
    };
    auto times = [&greater, &lesser, &program](unsigned int l_low, unsigned int l_high, unsigned int r_low,
                                               unsigned int r_high, unsigned int *low_out, unsigned int *high_out) {
        const unsigned int p1 = scaled_step(program, ENGINE_RECORD_PRODUCT, l_low, r_low, 0u);
        const unsigned int p2 = scaled_step(program, ENGINE_RECORD_PRODUCT, l_low, r_high, 0u);
        const unsigned int p3 = scaled_step(program, ENGINE_RECORD_PRODUCT, l_high, r_low, 0u);
        const unsigned int p4 = scaled_step(program, ENGINE_RECORD_PRODUCT, l_high, r_high, 0u);
        *low_out = lesser(lesser(p1, p2), lesser(p3, p4));
        *high_out = greater(greater(p1, p2), greater(p3, p4));
    };
    unsigned int re_low = 0u;
    unsigned int re_high = 0u;
    unsigned int im_low = 0u;
    unsigned int im_high = 0u;
    times(cos_low, cos_high, scaled_read_before(program, c_field[0]), scaled_read_before(program, c_field[1]), &re_low,
          &re_high);
    times(sin_low, sin_high, scaled_read_before(program, c_field[2]), scaled_read_before(program, c_field[3]), &im_low,
          &im_high);
    const unsigned int v_low = scaled_step(program, ENGINE_RECORD_DIFFERENCE, re_low, im_high, 0u);
    const unsigned int v_high = scaled_step(program, ENGINE_RECORD_DIFFERENCE, re_high, im_low, 0u);
    // times N^(-1/2), positive: the lower end at r_hi where it is below zero, and the upper end at r_lo
    const unsigned int r_low = scaled_read(program, field[3]);
    const unsigned int r_high = scaled_read(program, field[4]);
    const unsigned int span = scaled_step(program, ENGINE_RECORD_DIFFERENCE, r_high, r_low, 0u);
    const unsigned int low =
        scaled_step(program, ENGINE_RECORD_SUM, scaled_step(program, ENGINE_RECORD_PRODUCT, v_low, r_low, 0u),
                    scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_above(program, zero, v_low),
                                scaled_step(program, ENGINE_RECORD_PRODUCT, v_low, span, 0u), 0u),
                    0u);
    const unsigned int high =
        scaled_step(program, ENGINE_RECORD_DIFFERENCE, scaled_step(program, ENGINE_RECORD_PRODUCT, v_high, r_high, 0u),
                    scaled_step(program, ENGINE_RECORD_PRODUCT, scaled_above(program, zero, v_high),
                                scaled_step(program, ENGINE_RECORD_PRODUCT, v_high, span, 0u), 0u),
                    0u);
    // read at 2^-X outward. |T| is at max |C|, within the bits that store the parts of C
    const unsigned int coarse = scaled_power(program, cos_x + w);
    const unsigned int t_bits = x + SCALED_NU_BITS + 10u;
    scaled_output(stage, "low", scaled_wrap(program, scaled_down(program, low, coarse), t_bits), -(long long)x);
    scaled_output(stage, "denominator", one, 0);
    scaled_output(stage, "narrow",
                  scaled_above(program, scaled_power(program, y - 1u),
                               scaled_step(program, ENGINE_RECORD_DIFFERENCE,
                                           scaled_read_also(program, theta_high_field), theta_low, 0u)),
                  0);
    scaled_output(stage, "high", scaled_wrap(program, scaled_up(program, high, coarse), t_bits), -(long long)x);
}

// THE RANGE
//
// Every stage of a cell, from the inputs the constants' programs give, then Turing's count. And over a range of cells,
// each at the lattice its rate requires, the seams.

// the job's declaration: the device stores one stage's records and members at a time
static const unsigned long long SCALED_DECLARED = 512ULL << 20u;

// the pairs a run of the main sum's stages stores at once, on the device and the host
static const unsigned long long SCALED_RUN_PAIRS = 1ULL << 21u;

// the last round a cell runs at, its rate four times the round's before
static const unsigned int SCALED_ROUNDS = 3u;

// the curves of Gabcke to C_10, and d_10 in thousandths. Of his bounds `d_K t^(-(2K + 3) / 4)` at t = 200 (Satz 3.2.2,
// by (a) for K = 10), that of K = 10 is least. It is least at each t past 200
static const unsigned int SCALED_TOP = 10u;
static const unsigned long long SCALED_GABCKE_D = 25966000ULL;

// the cells below 10 run by Euler-Maclaurin to M terms
static const unsigned long long SCALED_EM_BELOW = 10ULL;
static const unsigned int SCALED_EM_TERMS = 20u;

// the constants of theta that the cell reads: the two of ln(U_0 / 2^b), the seven of the run, and Lambda and 2L + 1
#define SCALED_CELL_THETA 11u

// the constants of theta that the run gives each cell
#define SCALED_THETA_CONSTANTS 7u

// the I_2k and (2k)! of Euler-Maclaurin, and D before them
#define SCALED_BERNOULLI (2u * SCALED_EM_TERMS + 1u)

// the inputs of one cell, each a value that the programs of the constants gave:
//   - the lattice, the coefficients of Gabcke, the c_k of the log series, and the eleven constants of theta.
//   - the bound and coefficients of cos, and the ln n and n^(-1/2) of each pole, below and above.
//   - the bound of the verdict, and pi below and above and ln 2 above at 2^-P, for the count of Turing.
//   - by Euler-Maclaurin, the N - 1 poles of the head, N, ln N and N^(-1/2) below and above, and D, the I_2k and
//     (2k)!.
//
// The cell holds its c_k, `c_count` of them, in a cell of the temporary tier. It holds its poles in another, four
// values to a pole and `pole_count` values. scaled_inputs takes the two, and scaled_inputs_released gives them back.
// The rest it reads from the constants
typedef struct
{
    unsigned long long nu;
    int em;
    unsigned long long heads;
    ScaledWide n;
    ScaledWide tail[4];
    const ScaledWide *bernoulli;
    unsigned int bernoulli_count;
    unsigned int b;
    unsigned long long lanes;
    unsigned int big_e;
    unsigned int w;
    unsigned int precision;
    ScaledWide first;
    const ScaledWide *gammas;
    const unsigned int *gamma_first;
    const unsigned int *gamma_count;
    unsigned int curves;
    ScaledWide *c;
    unsigned int c_count;
    ScaledWide theta[SCALED_CELL_THETA];
    const ScaledWide *cos_bound;
    const ScaledWide *k_low;
    unsigned int k_count;
    ScaledWide *poles;
    unsigned long long pole_count;
    ScaledWide verdict;
    const ScaledWide *pi_low;
    const ScaledWide *pi_high;
    const ScaledWide *two_high;
} ScaledCell;

// what a cell gives the range: its checks, the signs at its ends, and N computed at points a and e. It also gives the
// sign changes before a, past e and between them. By Euler-Maclaurin, it gives each certified sign and the changes
// over the cell
typedef struct
{
    int em;
    int checked;
    unsigned long long a;
    unsigned long long e;
    long long first_sign;
    long long last_sign;
    long long low;
    long long high;
    long long before;
    long long after;
    long long between;
} ScaledCount;

// the constants that each cell reads:
//   - pi below and above, and ln 2 above, at 2^-P.
//   - Lambda, the c_k, and ln 2 below and above, for each logarithm.
//   - the seven constants of theta, and its bound from `t = 2 pi`.
//   - the bound and coefficients of cos, the coefficients of Gabcke, and the spread of each curve.
//   - where cells below 10 run, D and the I_2k and (2k)! of Euler-Maclaurin.
//
// The constants live for the run, in one cell of the persistent tier that program_main takes. The k_j, `k_count` of
// them, and the coefficients of Gabcke are in cells of the persistent tier too. The coefficients of curve n are
// `gamma_count[n]` from place `gamma_first[n]`
typedef struct
{
    unsigned int precision;
    unsigned int w;
    unsigned int big_e;
    int em;
    ScaledWide pi_low;
    ScaledWide pi_high;
    ScaledWide two_high;
    ScaledTable logs;
    unsigned int log_terms;
    ScaledWide theta[SCALED_THETA_CONSTANTS];
    ScaledWide theta_brent;
    ScaledWide cos_bound;
    ScaledWide *k_low;
    unsigned int k_count;
    ScaledWide *gammas;
    unsigned int gamma_first[SCALED_TOP + 1u];
    unsigned int gamma_count[SCALED_TOP + 1u];
    unsigned int curves;
    ScaledWide spreads[SCALED_TOP + 1u];
    unsigned int spread_count;
    ScaledWide bernoulli[SCALED_BERNOULLI];
    unsigned int bernoulli_count;
} ScaledConstants;

static void scaled_put_wide(ScaledStage *stage, unsigned int field, const ScaledWide &value)
{
    scaled_put(stage->shared, stage->program.field_offset[field], stage->program.field_bits[field], value.limbs,
               value.count, value.sign);
}

// one cell, every stage arranged and then swept, and Turing's count from the device's sums
static int scaled_cell(SimResults *job, const ScaledCell &cell, ScaledCount *count, EngineError *error)
{
    const unsigned long long lanes = cell.lanes;
    const unsigned long long checked = (lanes < 64ULL) ? lanes : 64ULL;
    const unsigned long long nu = cell.nu;
    const unsigned long long heads = cell.heads;
    const int em = cell.em;
    const unsigned int b = cell.b;
    const ScaledWide *const gammas = cell.gammas;
    const unsigned int curves = cell.curves;
    const long long big_e = (long long)cell.big_e;
    const unsigned int w = cell.w;
    const unsigned int log_terms = cell.c_count;
    const unsigned int cos_terms = cell.k_count;
    // the field of U_0 contains its value with room to spare
    const unsigned int first_bits = scaled_wide_width(cell.first) + 2u;
    // the widths of the coefficients of Gabcke, the c_k and the k_j, in cells of the temporary tier that the cell gives
    // back
    const unsigned int coefficients =
        (curves != 0u) ? cell.gamma_first[curves - 1u] + cell.gamma_count[curves - 1u] : 0u;
    unsigned int *const gamma_bits = (unsigned int *)scaled_cleared(coefficients, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const c_bits = (unsigned int *)scaled_cleared(log_terms, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const k_widths = (unsigned int *)scaled_cleared(cos_terms, EMBED_SIZEOF(unsigned int), 1);
    if ((gamma_bits == EMBED_NULL) || (c_bits == EMBED_NULL) || (k_widths == EMBED_NULL))
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line,
                          "  exact_zeta_scaled: the pool cannot meet the widths of the cell's constants\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        platform_process_ended(1);
    }
    for (unsigned int j = 0u; j < coefficients; j += 1u)
    {
        gamma_bits[j] = scaled_wide_width(gammas[j]);
    }
    for (unsigned int k = 0u; k < log_terms; k += 1u)
    {
        c_bits[k] = scaled_wide_width(cell.c[k]);
    }
    unsigned int theta_bits[SCALED_CELL_THETA];
    for (unsigned int k = 0u; k < SCALED_CELL_THETA; k += 1u)
    {
        theta_bits[k] = scaled_wide_width(cell.theta[k]);
    }
    for (unsigned int j = 0u; j < cos_terms; j += 1u)
    {
        k_widths[j] = scaled_wide_width(cell.k_low[j]);
    }
    unsigned int pole_widths[SCALED_POLE_FIELDS] = {0u, 0u, 0u, 0u, 0u, 0u};
    pole_widths[SCALED_POLE_FIRST] = first_bits;
    pole_widths[SCALED_POLE_BOUND] = scaled_wide_width(*cell.cos_bound);
    for (unsigned long long at = 0ULL; at < cell.pole_count; at += 1ULL)
    {
        const unsigned int field = SCALED_POLE_LN_LOW + (unsigned int)(at % 4ULL);
        const unsigned int bits = scaled_wide_width(cell.poles[at]);
        pole_widths[field] = (bits > pole_widths[field]) ? bits : pole_widths[field];
    }
    const unsigned int verdict_bits = scaled_wide_width(cell.verdict);

    const unsigned int one_limb[1] = {1u};
    // the remainder: the curves of Gabcke, or by Euler-Maclaurin C at each point. Its tail goes in after the code
    // computes theta
    ScaledStage curve_stage;
    ScaledStage em_c_stage;
    ScaledStage tail_stage;
    scaled_open_stage(&curve_stage, "curves");
    scaled_open_stage(&em_c_stage, "em_c");
    scaled_open_stage(&tail_stage, "em_tail");
    ScaledStage *const remainder = em ? &tail_stage : &curve_stage;
    int ok = 1;
    if (!em)
    {
        (void)scaled_built(&curve_stage, [&b, &big_e, &cell, &curve_stage, &curves, &first_bits, &gamma_bits]() {
            scaled_curves_build(&curve_stage, b, (unsigned int)big_e + 16u, (unsigned int)big_e, first_bits, gamma_bits,
                                cell.gamma_first, cell.gamma_count, curves);
        });
        scaled_open_shared(&curve_stage);
        scaled_put(curve_stage.shared, curve_stage.program.field_offset[0], curve_stage.program.field_bits[0], one_limb,
                   1u, ((nu - 1ULL) % 2ULL) ? -1 : 1);
        scaled_put_wide(&curve_stage, 1u, cell.first);
        for (unsigned int j = 0u; j < coefficients; j += 1u)
        {
            scaled_put_wide(&curve_stage, 2u + j, gammas[j]);
        }
        ok = scaled_position(job, &curve_stage, error);
    }
    else
    {
        const ScaledWide *const numbers = cell.bernoulli;
        const unsigned int number_count = cell.bernoulli_count;
        unsigned int widths[2u + SCALED_BERNOULLI];
        widths[0] = scaled_wide_width(*cell.pi_low);
        widths[1] = scaled_wide_width(*cell.pi_high);
        for (unsigned int at = 0u; at < number_count; at += 1u)
        {
            widths[2u + at] = scaled_wide_width(numbers[at]);
        }
        (void)scaled_built(&em_c_stage, [&b, &cell, &em_c_stage, &first_bits, &number_count, &w, &widths]() {
            scaled_em_c_build(&em_c_stage, b, w + 16u, cell.precision, first_bits, widths, 2u + number_count);
        });
        scaled_open_shared(&em_c_stage);
        scaled_put_wide(&em_c_stage, 0u, cell.first);
        scaled_put_wide(&em_c_stage, 1u, *cell.pi_low);
        scaled_put_wide(&em_c_stage, 2u, *cell.pi_high);
        scaled_put_wide(&em_c_stage, 3u, cell.n);
        for (unsigned int at = 0u; at < number_count; at += 1u)
        {
            scaled_put_wide(&em_c_stage, 4u + at, numbers[at]);
        }
        ok = scaled_position(job, &em_c_stage, error);
    }

    // theta / pi and A represented at 2^-Y, Y = W + 16; cell.theta's last two are Lambda and 2L + 1, the log stage's
    const unsigned int y = w + 16u;
    ScaledStage log_stage;
    scaled_open_stage(&log_stage, "log");
    if (ok)
    {
        (void)scaled_built(&log_stage, [&b, &c_bits, &first_bits, &log_stage, &log_terms, &theta_bits, &y]() {
            scaled_log_build(&log_stage, b, y, first_bits, c_bits, log_terms, theta_bits[9], theta_bits[10]);
        });
        scaled_open_shared(&log_stage);
        scaled_put_wide(&log_stage, 0u, cell.first);
        for (unsigned int k = 0u; k < log_terms; k += 1u)
        {
            scaled_put_wide(&log_stage, 1u + k, cell.c[k]);
        }
        scaled_put_wide(&log_stage, 1u + log_terms, cell.theta[9]);
        scaled_put_wide(&log_stage, 2u + log_terms, cell.theta[10]);
        ok = scaled_position(job, &log_stage, error);
    }
    ScaledStage theta_stage;
    scaled_open_stage(&theta_stage, "theta");
    if (ok)
    {
        (void)scaled_built(&theta_stage, [&b, &first_bits, &log_stage, &theta_bits, &theta_stage, &w, &y]() {
            scaled_theta_build(&theta_stage, b, w, y, first_bits, theta_bits, &log_stage);
        });
        theta_stage.before_stage = &log_stage;
        theta_stage.before_limbs = log_stage.layout.out_limbs;
        scaled_open_shared(&theta_stage);
        scaled_put_wide(&theta_stage, 0u, cell.first);
        for (unsigned int k = 0u; k < 9u; k += 1u)
        {
            scaled_put_wide(&theta_stage, 1u + k, cell.theta[k]);
        }
        ok = scaled_position(job, &theta_stage, error);
    }
    if (ok && em)
    {
        const unsigned int widths[6] = {first_bits,
                                        scaled_wide_width(cell.tail[0]),
                                        scaled_wide_width(cell.tail[1]),
                                        scaled_wide_width(cell.tail[2]),
                                        scaled_wide_width(cell.tail[3]),
                                        scaled_wide_width(*cell.cos_bound)};
        (void)scaled_built(
            &tail_stage, [&b, &cos_terms, &em_c_stage, &k_widths, &tail_stage, &theta_stage, &w, &widths]() {
                scaled_em_tail_build(&tail_stage, b, w, widths, k_widths, cos_terms, &em_c_stage, &theta_stage);
            });
        tail_stage.before_stage = &em_c_stage;
        tail_stage.before_limbs = em_c_stage.layout.out_limbs;
        tail_stage.also_stage = &theta_stage;
        tail_stage.also_limbs = theta_stage.layout.out_limbs;
        scaled_open_shared(&tail_stage);
        scaled_put_wide(&tail_stage, 0u, cell.first);
        for (unsigned int k = 0u; k < 4u; k += 1u)
        {
            scaled_put_wide(&tail_stage, 1u + k, cell.tail[k]);
        }
        scaled_put_wide(&tail_stage, 5u, *cell.cos_bound);
        for (unsigned int j = 0u; j < cos_terms; j += 1u)
        {
            scaled_put_wide(&tail_stage, 6u + j, cell.k_low[j]);
        }
        ok = scaled_position(job, &tail_stage, error);
        tail_stage.group = lanes;
        {
            const unsigned int summed[1] = {2u};
            scaled_summed(&tail_stage, summed, 1u);
        }
    }

    // the pairs, a run of points at a time: lane `point heads + n - 1`, over the points of the run and each n to heads.
    // The record of each pole is a body, with U_0 in it moved to the first point of the run
    const unsigned long long run_points = (SCALED_RUN_PAIRS / heads > 0ULL) ? SCALED_RUN_PAIRS / heads : 1ULL;
    const unsigned long long run_pairs = run_points * heads;
    const unsigned int lane_bits = scaled_bits_of(run_pairs) + 1u;
    ScaledStage phase_stage;
    scaled_open_stage(&phase_stage, "phase");
    if (ok)
    {
        (void)scaled_built(&phase_stage, [&b, &em, &heads, &lane_bits, &phase_stage, &pole_widths, &theta_stage, &w]() {
            scaled_phase_build(&phase_stage, b, w, heads, lane_bits, pole_widths, &theta_stage, em);
        });
        phase_stage.before_stage = &theta_stage;
        phase_stage.before_limbs = theta_stage.layout.out_limbs;
        phase_stage.also_stage = &theta_stage;
        phase_stage.also_limbs = theta_stage.layout.out_limbs;
        ok = scaled_position(job, &phase_stage, error);
    }
    ScaledStage cos_stage;
    scaled_open_stage(&cos_stage, "cos");
    if (ok)
    {
        (void)scaled_built(&cos_stage, [&cos_stage, &cos_terms, &k_widths, &phase_stage, &w]() {
            scaled_cos_build(&cos_stage, k_widths, cos_terms, w, &phase_stage);
        });
        cos_stage.before_stage = &phase_stage;
        cos_stage.before_limbs = phase_stage.layout.out_limbs;
        scaled_open_shared(&cos_stage);
        for (unsigned int j = 0u; j < cos_terms; j += 1u)
        {
            scaled_put_wide(&cos_stage, j, cell.k_low[j]);
        }
        ok = scaled_position(job, &cos_stage, error);
    }
    ScaledStage term_stages[2];
    const char *const term_names[2] = {"term_lower", "term_upper"};
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        ScaledStage *const stage = &term_stages[side];
        scaled_open_stage(stage, term_names[side]);
        if (!ok)
        {
            continue;
        }
        (void)scaled_built(stage, [&cos_stage, &pole_widths, &side, &stage, &w]() {
            scaled_term_build(stage, side, w, pole_widths, &cos_stage);
        });
        stage->before_stage = &cos_stage;
        stage->before_limbs = cos_stage.layout.out_limbs;
        ok = scaled_position(job, stage, error);
        if (ok)
        {
            scaled_pole_records(stage, cell.first, *cell.cos_bound, cell.poles, cell.pole_count);
        }
        stage->group = heads;
        {
            const unsigned int summed[1] = {0u};
            scaled_summed(stage, summed, 1u);
        }
    }

    // the verdict at every point, its sums record positioned by the host from the term sums, each sign-extended to the
    // wider
    unsigned int sum_limbs = 0u;
    unsigned int sum_bits = 0u;
    const unsigned int nu_bits = scaled_bits_of(heads);
    for (unsigned int side = 0u; ok && (side < 2u); side += 1u)
    {
        const unsigned int limbs = scaled_sum_limbs(&term_stages[side], 0u);
        sum_limbs = (limbs > sum_limbs) ? limbs : sum_limbs;
        const unsigned int bits = term_stages[side].layout.step_table[term_stages[side].outputs[0]].out_bits + nu_bits;
        sum_bits = (bits > sum_bits) ? bits : sum_bits;
    }
    // the value e is the least of three: the exponent of the sums (one more where they double), that of the remainder,
    // and -W. The value c is the lesser of the shifts of the remainder and of the bound to e
    const long long sum_exponent = ok ? term_stages[0].exponents[0] + (em ? 0 : 1) : 0;
    const long long least_exponent = ok ? remainder->exponents[0] : 0;
    long long lowest = (least_exponent < sum_exponent) ? least_exponent : sum_exponent;
    lowest = (-(long long)w < lowest) ? -(long long)w : lowest;
    const long long least_to = least_exponent - lowest;
    const long long bound_to = -(long long)w - lowest;
    const long long common_shift = (least_to < bound_to) ? least_to : bound_to;
    ScaledStage tolerance_stages[2];
    const char *const tolerance_names[2] = {"tolerance_lower", "tolerance_upper"};
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        ScaledStage *const stage = &tolerance_stages[side];
        scaled_open_stage(stage, tolerance_names[side]);
        if (!ok)
        {
            continue;
        }
        (void)scaled_built(stage, [&bound_to, &common_shift, &least_to, &remainder, &side, &stage, &verdict_bits]() {
            scaled_tolerance_build(stage, side, verdict_bits, remainder, least_to - common_shift,
                                   bound_to - common_shift);
        });
        stage->before_stage = remainder;
        stage->before_limbs = remainder->layout.out_limbs;
        scaled_open_shared(stage);
        scaled_put_wide(stage, 0u, cell.verdict);
        ok = scaled_position(job, stage, error);
    }
    // the verdict's sums record, a cell of the temporary tier that the cell gives back after the verdict copies it
    unsigned int *sum_records = EMBED_NULL;
    unsigned long long sum_record_count = 0ULL;
    ScaledStage verdict_stages[2];
    const char *const verdict_names[2] = {"above", "verdict"};
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        ScaledStage *const stage = &verdict_stages[side];
        scaled_open_stage(stage, verdict_names[side]);
        if (!ok)
        {
            continue;
        }
        (void)scaled_built(stage, [&common_shift, &lowest, &side, &stage, &sum_bits, &sum_exponent, &sum_limbs,
                                   &tolerance_stages, &verdict_stages]() {
            scaled_verdict_build(stage, side, sum_bits, 32u * sum_limbs, sum_exponent - lowest, common_shift,
                                 &tolerance_stages[side], &verdict_stages[0]);
        });
        stage->before_stage = &tolerance_stages[side];
        stage->before_limbs = tolerance_stages[side].layout.out_limbs;
        stage->also_stage = (side == 1u) ? &verdict_stages[0] : EMBED_NULL;
        stage->also_limbs = (side == 1u) ? verdict_stages[0].layout.out_limbs : 0u;
        ok = scaled_position(job, stage, error);
    }
    ScaledStage &verdict_stage = verdict_stages[1];
    // the sign changes between points next to each other, counted by one sum over the cell
    ScaledStage change_stage;
    scaled_open_stage(&change_stage, "change");
    const unsigned long long steps_between = lanes - 1ULL;
    if (ok)
    {
        (void)scaled_built(&change_stage,
                           [&change_stage, &verdict_stage]() { scaled_change_build(&change_stage, &verdict_stage); });
        change_stage.before_stage = &verdict_stage;
        change_stage.before_limbs = verdict_stage.layout.out_limbs;
        change_stage.also_stage = &verdict_stage;
        change_stage.also_limbs = verdict_stage.layout.out_limbs;
        scaled_open_shared(&change_stage);
        ok = scaled_position(job, &change_stage, error);
        scaled_index_taken(&change_stage, 3ULL * steps_between);
        for (unsigned long long lane_index = 0ULL; lane_index < steps_between; lane_index += 1ULL)
        {
            change_stage.index[(embed_word)(3ULL * lane_index + 1ULL)] = (unsigned int)lane_index;
            change_stage.index[(embed_word)(3ULL * lane_index + 2ULL)] = (unsigned int)(lane_index + 1ULL);
        }
        change_stage.group = steps_between;
        {
            const unsigned int summed[1] = {0u};
            scaled_summed(&change_stage, summed, 1u);
        }
    }
    // the clock at every point, and Turing's sums over the windows below point a = P / 4 and past point e = 3P / 4
    ScaledStage clock_stage;
    scaled_open_stage(&clock_stage, "clock");
    if (ok && !em)
    {
        (void)scaled_built(&clock_stage, [&b, &clock_stage, &first_bits, &theta_stage, &w]() {
            scaled_clock_build(&clock_stage, b, w, first_bits, &theta_stage);
        });
        clock_stage.before_stage = &theta_stage;
        clock_stage.before_limbs = theta_stage.layout.out_limbs;
        clock_stage.also_stage = &theta_stage;
        clock_stage.also_limbs = theta_stage.layout.out_limbs;
        scaled_open_shared(&clock_stage);
        scaled_put_wide(&clock_stage, 0u, cell.first);
        ok = scaled_position(job, &clock_stage, error);
    }
    const unsigned long long window_low = lanes / 4ULL;
    const unsigned long long window_high = 3ULL * lanes / 4ULL;
    ScaledStage turing_stage;
    scaled_open_stage(&turing_stage, "turing");
    if (ok && !em)
    {
        (void)scaled_built(&turing_stage,
                           [&change_stage, &clock_stage, &steps_between, &turing_stage, &window_high, &window_low]() {
                               scaled_turing_build(&turing_stage, scaled_bits_of(steps_between) + 1u, window_low,
                                                   window_high, &change_stage, &clock_stage);
                           });
        turing_stage.before_stage = &clock_stage;
        turing_stage.before_limbs = clock_stage.layout.out_limbs;
        turing_stage.also_stage = &clock_stage;
        turing_stage.also_limbs = clock_stage.layout.out_limbs;
        ok = scaled_position(job, &turing_stage, error);
        scaled_index_taken(&turing_stage, change_stage.index_count);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = turing_stage.index, .src = change_stage.index,
                   .bytes = change_stage.index_count * EMBED_SIZEOF(unsigned int));
        for (unsigned long long lane_index = 0ULL; lane_index < steps_between; lane_index += 1ULL)
        {
            turing_stage.index[(embed_word)(3ULL * lane_index)] = (unsigned int)lane_index;
        }
        turing_stage.group = steps_between;
        {
            const unsigned int summed[7] = {0u, 1u, 2u, 3u, 4u, 5u, 6u};
            scaled_summed(&turing_stage, summed, 7u);
        }
    }
    ok = ok && scaled_sweep(job, em ? &em_c_stage : &curve_stage, lanes, checked, error);
    ok = ok && scaled_sweep(job, &log_stage, lanes, checked, error);
    ok = ok && scaled_sweep(job, &theta_stage, lanes, checked, error);
    ok = ok && (!em || scaled_sweep(job, &tail_stage, lanes, checked, error));
    // by Euler-Maclaurin, theta's bracket narrower than 1/2 at every point
    const int narrow = !em || (ok && (scaled_wide_word(scaled_wide_sum(&tail_stage, 0u, 0ULL)) == (long long)lanes));
    sim_check(job, narrow, "theta's bracket is narrower than 1/2 at every point");
    // each run's term sums positioned into the verdict's sums record, each sign-extended to the wider
    int pairs_same = ok;
    if (ok)
    {
        scaled_words_taken(&sum_records, &sum_record_count, lanes * 2ULL * sum_limbs);
        ok = sum_record_count == lanes * 2ULL * sum_limbs;
    }
    for (unsigned long long start = 0ULL; ok && (start < lanes); start += run_points)
    {
        const unsigned long long points = (lanes - start < run_points) ? lanes - start : run_points;
        const unsigned long long pairs = points * heads;
        const unsigned long long pairs_checked = (pairs < 3ULL * checked) ? pairs : 3ULL * checked;
        scaled_pole_records(&phase_stage, scaled_wide_small(scaled_wide_word(cell.first) + (long long)start),
                            *cell.cos_bound, cell.poles, cell.pole_count);
        scaled_index_taken(&phase_stage, 3ULL * pairs);
        for (unsigned int side = 0u; side < 2u; side += 1u)
        {
            scaled_index_taken(&term_stages[side], 2ULL * pairs);
        }
        for (unsigned long long lane_index = 0ULL; lane_index < pairs; lane_index += 1ULL)
        {
            phase_stage.index[(embed_word)(3ULL * lane_index)] = (unsigned int)(lane_index % heads);
            phase_stage.index[(embed_word)(3ULL * lane_index + 1ULL)] = (unsigned int)(start + lane_index / heads);
            phase_stage.index[(embed_word)(3ULL * lane_index + 2ULL)] = (unsigned int)(start + lane_index / heads);
            for (unsigned int side = 0u; side < 2u; side += 1u)
            {
                term_stages[side].index[(embed_word)(2ULL * lane_index)] = (unsigned int)(lane_index % heads);
                term_stages[side].index[(embed_word)(2ULL * lane_index + 1ULL)] = (unsigned int)lane_index;
            }
        }
        ok = scaled_sweep(job, &phase_stage, pairs, pairs_checked, error);
        ok = ok && scaled_sweep(job, &cos_stage, pairs, pairs_checked, error);
        ok = ok && scaled_sweep(job, &term_stages[0], pairs, pairs_checked, error);
        ok = ok && scaled_sweep(job, &term_stages[1], pairs, pairs_checked, error);
        pairs_same = pairs_same && ok && phase_stage.same && cos_stage.same && term_stages[0].same &&
                     term_stages[1].same && term_stages[0].sums_same && term_stages[1].sums_same;
        for (unsigned long long point = 0ULL; ok && (point < points); point += 1ULL)
        {
            for (unsigned int side = 0u; side < 2u; side += 1u)
            {
                const unsigned int limbs = term_stages[side].sum_limbs[0];
                const unsigned int *const from = &term_stages[side].sums[0][(embed_word)(point * limbs)];
                const unsigned int fill = (from[limbs - 1u] >> 31u) ? 0xFFFFFFFFu : 0u;
                for (unsigned int limb = 0u; limb < sum_limbs; limb += 1u)
                {
                    sum_records[(embed_word)(((start + point) * 2ULL + side) * sum_limbs + limb)] =
                        (limb < limbs) ? from[limb] : fill;
                }
            }
        }
    }
    scaled_words_taken(&phase_stage.records, &phase_stage.record_count, 0ULL);
    scaled_words_taken(&cos_stage.records, &cos_stage.record_count, 0ULL);
    ok = ok && scaled_sweep(job, &tolerance_stages[0], lanes, checked, error);
    ok = ok && scaled_sweep(job, &tolerance_stages[1], lanes, checked, error);
    scaled_shared_copied(&verdict_stages[0], sum_records, sum_record_count);
    scaled_shared_copied(&verdict_stages[1], sum_records, sum_record_count);
    scaled_words_taken(&sum_records, &sum_record_count, 0ULL);
    ok = ok && scaled_sweep(job, &verdict_stages[0], lanes, checked, error);
    ok = ok && scaled_sweep(job, &verdict_stages[1], lanes, checked, error);
    const unsigned long long steps_checked = (steps_between < checked) ? steps_between : checked;
    ok = ok && scaled_sweep(job, &change_stage, steps_between, steps_checked, error);
    ok = ok && (em || scaled_sweep(job, &clock_stage, lanes, checked, error));
    scaled_shared_copied(&turing_stage, change_stage.records, change_stage.record_count);
    ok = ok && (em || scaled_sweep(job, &turing_stage, steps_between, steps_checked, error));

    // N at points a and e from the device's sums, U^4 at points 0, a, e and the last, pi and ln 2
    ScaledStage count_stage;
    scaled_open_stage(&count_stage, "count");
    if (ok && !em)
    {
        // the six sums, U^4 at the four points, pi below and above and ln 2 above, one row of a table
        ScaledWide row[13];
        for (unsigned int k = 0u; k < 6u; k += 1u)
        {
            row[k] = scaled_wide_sum(&turing_stage, k, 0ULL);
        }
        const unsigned long long points[4] = {0ULL, window_low, window_high, lanes - 1ULL};
        for (unsigned int k = 0u; k < 4u; k += 1u)
        {
            row[6u + k] = scaled_wide_out(&clock_stage, points[k], 2u);
        }
        row[10] = *cell.pi_low;
        row[11] = *cell.pi_high;
        row[12] = *cell.two_high;
        ScaledTable record = scaled_table(row, 1ULL, 13u, EMBED_NULL, 1);
        (void)scaled_built(&count_stage, [&b, &cell, &count_stage, &record, &w]() {
            scaled_count_build(&count_stage, record, b, w, cell.precision);
        });
        scaled_table_released(&record);
        ok = scaled_run(job, &count_stage, 1ULL, error);
    }

    int same = ok && log_stage.same && theta_stage.same && pairs_same;
    same = same && (em ? (em_c_stage.same && tail_stage.same && tail_stage.sums_same) : curve_stage.same);
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        same = same && tolerance_stages[side].same && verdict_stages[side].same;
    }
    same = same && change_stage.same && change_stage.sums_same &&
           (em || (clock_stage.same && turing_stage.same && turing_stage.sums_same && count_stage.same));
    unsigned long long decided = 0ULL;
    long long first_sign = 0;
    long long last_sign = 0;
    long long at_a = 0;
    long long at_e = 0;
    for (unsigned long long lane_index = 0ULL; ok && (lane_index < lanes); lane_index += 1ULL)
    {
        const long long sign = scaled_wide_word(scaled_wide_out(&verdict_stage, lane_index, 0u));
        decided += (sign != 0) ? 1ULL : 0ULL;
        first_sign = (lane_index == 0ULL) ? sign : first_sign;
        at_a = (lane_index == window_low) ? sign : at_a;
        at_e = (lane_index == window_high) ? sign : at_e;
        last_sign = sign;
    }
    const long long changes = ok ? scaled_wide_word(scaled_wide_sum(&change_stage, 0u, 0ULL)) : 0;
    count->em = em;
    count->first_sign = first_sign;
    count->last_sign = last_sign;
    if (em)
    {
        // by Euler-Maclaurin, every point's sign certified and the changes over the whole cell
        count->checked = same && narrow && (decided == lanes);
        count->a = 0ULL;
        count->e = lanes - 1ULL;
        count->low = 0;
        count->high = 0;
        count->before = 0;
        count->after = 0;
        count->between = changes;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  cell ");
            mmgr_line_decimal(output_line, nu, 1u);
            mmgr_line_put(output_line, " by Euler-Maclaurin to ");
            mmgr_line_decimal(output_line, SCALED_EM_TERMS, 1u);
            mmgr_line_put(output_line, " terms: N = ");
            mmgr_line_decimal_signed(output_line, scaled_wide_word(cell.n));
            mmgr_line_put(output_line, ", U from ");
            mmgr_line_decimal_signed(output_line, scaled_wide_word(cell.first));
            mmgr_line_put(output_line, ", ");
            mmgr_line_decimal(output_line, lanes, 1u);
            mmgr_line_put(output_line, " lanes at 2^-");
            mmgr_line_decimal(output_line, b, 1u);
            mmgr_line_put(output_line, "; the host's records ");
            mmgr_line_put(output_line, same ? "equal" : "differ from");
            mmgr_line_put(output_line, " the device's word for word");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  Z's sign decided at ");
            mmgr_line_decimal(output_line, decided, 1u);
            mmgr_line_put(output_line, " of ");
            mmgr_line_decimal(output_line, lanes, 1u);
            mmgr_line_put(output_line, " points, ");
            mmgr_line_decimal_signed(output_line, changes);
            mmgr_line_put(output_line, " sign changes between neighbors");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    else
    {
        count->checked = same && (at_a != 0) && (at_e != 0);
        count->a = window_low;
        count->e = window_high;
        count->low = ok ? scaled_wide_word(scaled_wide_out(&count_stage, 0ULL, 0u)) : 0;
        count->high = ok ? scaled_wide_word(scaled_wide_out(&count_stage, 0ULL, 1u)) : 0;
        count->before = ok ? scaled_wide_word(scaled_wide_sum(&turing_stage, 2u, 0ULL)) : 0;
        count->after = ok ? scaled_wide_word(scaled_wide_sum(&turing_stage, 5u, 0ULL)) : 0;
        count->between = ok ? scaled_wide_word(scaled_wide_sum(&turing_stage, 6u, 0ULL)) : 0;
        const int closed = count->checked && (count->between == count->high - count->low);
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  cell ");
            mmgr_line_decimal(output_line, nu, 1u);
            mmgr_line_put(output_line, ": U from ");
            mmgr_line_decimal_signed(output_line, scaled_wide_word(cell.first));
            mmgr_line_put(output_line, ", ");
            mmgr_line_decimal(output_line, lanes, 1u);
            mmgr_line_put(output_line, " lanes at 2^-");
            mmgr_line_decimal(output_line, b, 1u);
            mmgr_line_put(output_line, "; ln u by ");
            mmgr_line_decimal(output_line, log_terms, 1u);
            mmgr_line_put(output_line, " terms; the host's records ");
            mmgr_line_put(output_line, same ? "equal" : "differ from");
            mmgr_line_put(output_line, " the device's word for word");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  Z's sign decided at ");
            mmgr_line_decimal(output_line, decided, 1u);
            mmgr_line_put(output_line, " of ");
            mmgr_line_decimal(output_line, lanes, 1u);
            mmgr_line_put(output_line, " points, ");
            mmgr_line_decimal_signed(output_line, changes);
            mmgr_line_put(output_line, " sign changes between neighbors; Turing's method: N at point ");
            mmgr_line_decimal(output_line, count->a, 1u);
            mmgr_line_put(output_line, " at least ");
            mmgr_line_decimal_signed(output_line, count->low);
            mmgr_line_put(output_line, ", at point ");
            mmgr_line_decimal(output_line, count->e, 1u);
            mmgr_line_put(output_line, " at max ");
            mmgr_line_decimal_signed(output_line, count->high);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_decimal_signed(output_line, count->between);
            mmgr_line_put(output_line, " sign changes between them, ");
            mmgr_line_decimal_signed(output_line, count->high - count->low);
            mmgr_line_put(output_line, " zeros there: ");
            mmgr_line_put(output_line,
                          closed ? "every zero between is on the line and simple" : "the count does not close");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    platform_line_flushed();

    scaled_release(&curve_stage);
    scaled_release(&em_c_stage);
    scaled_release(&tail_stage);
    scaled_release(&log_stage);
    scaled_release(&theta_stage);
    scaled_release(&phase_stage);
    scaled_release(&cos_stage);
    scaled_release(&term_stages[0]);
    scaled_release(&term_stages[1]);
    scaled_release(&tolerance_stages[0]);
    scaled_release(&tolerance_stages[1]);
    scaled_release(&verdict_stages[0]);
    scaled_release(&verdict_stages[1]);
    scaled_release(&change_stage);
    scaled_release(&clock_stage);
    scaled_release(&turing_stage);
    scaled_release(&count_stage);
    scaled_released(gamma_bits);
    scaled_released(c_bits);
    scaled_released(k_widths);
    return ok;
}

// pi below and above at 2^-P by the formula of Machin, with the terms of each arctangent one lane a term. The code
// checks the 64 bits after the point at either end against those of pi
static int scaled_pi(SimResults *job, unsigned int precision, ScaledWide *low, ScaledWide *high, EngineError *error)
{
    const unsigned long long ks[2] = {5ULL, 239ULL};
    // the terms to the count, even, the last below 2^-(P + 8): 5^-2 is below 2^-4.6 and 239^-2 below 2^-15.8
    const unsigned int counts[2] = {2u * (precision / 8u + 2u), 2u * (precision / 30u + 2u)};
    ScaledStage arctan[2];
    ScaledStage pi;
    scaled_open_stage(&arctan[0], "arctan_5");
    scaled_open_stage(&arctan[1], "arctan_239");
    scaled_open_stage(&pi, "pi");
    int ok = 1;
    // the two sums of each arctangent, one row of a table
    ScaledWide row[4];
    for (unsigned int at = 0u; ok && (at < 2u); at += 1u)
    {
        (void)scaled_built(&arctan[at], [&arctan, &at, &counts, &ks, &precision]() {
            scaled_machin_build(&arctan[at], ks[at], precision, counts[at]);
        });
        ok = scaled_run(job, &arctan[at], counts[at] + 1u, error);
        if (ok)
        {
            row[2u * at] = scaled_wide_sum(&arctan[at], 0u, 0ULL);
            row[2u * at + 1u] = scaled_wide_sum(&arctan[at], 1u, 0ULL);
        }
    }
    if (ok)
    {
        ScaledTable sums = scaled_table(row, 1ULL, 4u, EMBED_NULL, 1);
        (void)scaled_built(&pi, [&pi, &precision, &sums]() { scaled_pi_build(&pi, sums, precision); });
        scaled_table_released(&sums);
        ok = scaled_run(job, &pi, 1ULL, error);
    }
    const long long lead = 0x243F6A8885A308D3LL;
    const int led = ok && (scaled_wide_word(scaled_wide_out(&pi, 0ULL, 2u)) == lead) &&
                    (scaled_wide_word(scaled_wide_out(&pi, 0ULL, 3u)) == lead);
    sim_check(job, led, "pi's 64 bits after the point are 243f6a8885a308d3 at either end");
    if (ok)
    {
        *low = scaled_wide_out(&pi, 0ULL, 0u);
        *high = scaled_wide_out(&pi, 0ULL, 1u);
    }
    scaled_release(&arctan[0]);
    scaled_release(&arctan[1]);
    scaled_release(&pi);
    return ok && led;
}

// Lambda and c_0 to c_(L - 1) for a series of L terms, into `row`, which holds L + 1 values at least
static int scaled_lambda_row(SimResults *job, unsigned int terms, ScaledWide *row, EngineError *error)
{
    ScaledStage stage;
    scaled_open_stage(&stage, "lambda");
    (void)scaled_built(&stage, [&stage, &terms]() { scaled_lambda_build(&stage, terms); });
    const int ok = scaled_run(job, &stage, 1ULL, error);
    for (unsigned int k = 0u; ok && (k <= terms); k += 1u)
    {
        row[k] = scaled_wide_out(&stage, 0ULL, k);
    }
    scaled_release(&stage);
    return ok;
}

// a cell of `count` whole numbers on the temporary tier where `ephemeral` is 1. A pool that cannot meet it stops the
// program
static ScaledWide *scaled_wides(unsigned long long count, int ephemeral)
{
    ScaledWide *const out = (ScaledWide *)scaled_cleared(count, EMBED_SIZEOF(ScaledWide), ephemeral);
    if (out == EMBED_NULL)
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "  exact_zeta_scaled: the pool cannot meet ");
            mmgr_line_decimal(&error_line, (embed_u64)(count), 1u);
            mmgr_line_put(&error_line, " whole numbers\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        platform_process_ended(1);
    }
    return out;
}

// the lane of C(a, b) among the binomials, row a of the triangle from a (a + 1) / 2
static unsigned int scaled_triangle(unsigned int a, unsigned int b)
{
    return a * (a + 1u) / 2u + b;
}

// a table whose columns match the layout of the program that reads it
static int scaled_fixed(SimResults *job, const ScaledTable &table, const unsigned int *bits, unsigned int columns,
                        const char *what)
{
    const int fits = (table.columns == columns) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = table.bits, .other = bits,
                                                               .bytes = columns * EMBED_SIZEOF(unsigned int)) == 0);
    sim_check(job, fits, what);
    return fits;
}

// `D = (2M + 1)!`, then `I_2k = D B_2k` and (2k)! for k from 1 to M, by the recurrence for the I_m on the device. For
// each I_m, the sum is one sweep of the Euler term program over j < m, and the quotient by m + 1 is exact.
// `|B_m| <= m!`, and each I_m is below D^2 in size.
// The results go to `out`: D, then I_2k and (2k)! for k from 1 to M, 2M + 1 values, which SCALED_BERNOULLI bounds
static int scaled_bernoulli(SimResults *job, unsigned int terms, ScaledWide *out, unsigned int *out_count,
                            EngineError *error)
{
    const unsigned int top = 2u * terms + 1u;
    ScaledStage factorials, binomials, sum, divide;
    scaled_open_stage(&factorials, "em_factorials");
    scaled_open_stage(&binomials, "em_binomials");
    scaled_open_stage(&sum, "bernoulli");
    scaled_open_stage(&divide, "bernoulli_divide");
    (void)scaled_built(&factorials, [&factorials, &top]() { scaled_factorial_build(&factorials, top); });
    int ok = scaled_run(job, &factorials, top + 1u, error);
    if (ok)
    {
        binomials.before_stage = &factorials;
        binomials.before_limbs = factorials.layout.out_limbs;
        binomials.also_stage = &factorials;
        binomials.also_limbs = factorials.layout.out_limbs;
        (void)scaled_built(&binomials,
                           [&binomials, &factorials, &top]() { scaled_binomial_build(&binomials, &factorials, top); });
        scaled_shared_copied(&binomials, factorials.records, factorials.record_count);
        // three words a lane, one lane to each C(a, b) with b <= a <= top
        scaled_index_taken(&binomials, 3ULL * scaled_triangle(top + 1u, 0u));
        unsigned long long filled = 0ULL;
        for (unsigned int a = 0u; a <= top; a += 1u)
        {
            for (unsigned int b = 0u; b <= a; b += 1u)
            {
                binomials.index[filled] = a;
                binomials.index[filled + 1ULL] = b;
                binomials.index[filled + 2ULL] = a - b;
                filled += 3ULL;
            }
        }
        ok = scaled_run(job, &binomials, scaled_triangle(top + 1u, 0u), error);
    }
    const unsigned int value_bits = ok ? 2u * factorials.layout.step_table[factorials.outputs[0]].out_bits + 2u : 0u;
    // D and the I_m to I_(top - 1), one a row, in a cell of the temporary tier that the call gives back
    ScaledWide *const rows = scaled_wides(top, 1);
    unsigned int row_count = 0u;
    if (ok)
    {
        rows[0] = scaled_wide_out(&factorials, top, 0u);
        row_count = 1u;
        (void)scaled_built(&sum,
                           [&binomials, &sum, &value_bits]() { scaled_euler_build(&sum, &binomials, value_bits); });
        scaled_shared_copied(&sum, binomials.records, binomials.record_count);
    }
    ScaledTable table = scaled_table_none();
    sum.before_table = &table;
    sum.before_limbs = (value_bits + 31u) / 32u;
    for (unsigned int m = 1u; ok && (m < top); m += 1u)
    {
        scaled_table_released(&table);
        table = scaled_table(rows, row_count, 1u, &value_bits, 1);
        ok = scaled_fixed(job, table, &value_bits, 1u, "every I_m fits its table");
        scaled_index_taken(&sum, 2ULL * m);
        for (unsigned int j = 0u; j < m; j += 1u)
        {
            sum.index[2u * j] = scaled_triangle(m + 1u, j);
            sum.index[2u * j + 1u] = j;
        }
        sum.group = m;
        ok = ok && scaled_run(job, &sum, m, error);
        if (ok)
        {
            const unsigned int pair_bits[2] = {value_bits + 8u, 16u};
            const ScaledWide pair_values[2] = {scaled_wide_sum(&sum, 0u, 0ULL), scaled_wide_small(m + 1u)};
            ScaledTable pair = scaled_table(pair_values, 1ULL, 2u, pair_bits, 1);
            ok = scaled_fixed(job, pair, pair_bits, 2u, "each I_m's sum fits its table");
            if (ok && (divide.layout.steps == 0u))
            {
                (void)scaled_built(&divide, [&divide, &pair]() { scaled_divide_build(&divide, pair); });
            }
            scaled_shared_copied(&divide, pair.words, pair.word_count);
            scaled_table_released(&pair);
            ok = ok && scaled_run(job, &divide, 1ULL, error);
        }
        if (ok)
        {
            rows[row_count] = scaled_wide_out(&divide, 0ULL, 0u);
            row_count += 1u;
        }
    }
    *out_count = 0u;
    if (ok)
    {
        out[0] = rows[0];
        for (unsigned int k = 1u; k <= terms; k += 1u)
        {
            out[2u * k - 1u] = rows[2u * k];
            out[2u * k] = scaled_wide_out(&factorials, 2u * k, 0u);
        }
        *out_count = 2u * terms + 1u;
    }
    scaled_table_released(&table);
    scaled_released(rows);
    scaled_release(&factorials);
    scaled_release(&binomials);
    scaled_release(&sum);
    scaled_release(&divide);
    return ok;
}

// the coefficients of Gabcke of C_0 to C_K at 2^-E, `count` a curve. The count doubles until the last eight of each
// curve hold 0 between their ends.
//   - the code stores each coefficient as its lower end, with its spread above it.
//   - the ones past the last of the curve that does not hold 0 drop, each within its spread of 0.
//   - s_n is the sum of the spreads of curve n.
//
// The work is at 2^-P_g, with `P_g = E + 4 (count + 3K) + 64`, wide enough for the reads of
// `d_k C(i + m, m) pi^(2k - 2n) phi_j`
static int scaled_curves(SimResults *job, unsigned int top, unsigned int big_e, ScaledConstants *out,
                         EngineError *error)
{
    int ok = 1;
    int done = 0;
    for (unsigned int count = 64u; ok && !done && (count <= 1024u); count *= 2u)
    {
        const unsigned int precision = big_e + 4u * (count + 3u * top) + 64u;
        const unsigned int factorial_top = count - 1u + 3u * top;
        const unsigned int jmax = factorial_top / 2u;
        const unsigned int row = jmax + 1u;
        ScaledStage factorials, binomials, euler, lambda_term, divide, d_stage, powers, eighth, pi_eighths, phi, gamma,
            spread;
        scaled_open_stage(&factorials, "factorials");
        scaled_open_stage(&binomials, "binomials");
        scaled_open_stage(&euler, "euler");
        scaled_open_stage(&lambda_term, "lambda_term");
        scaled_open_stage(&divide, "divide");
        scaled_open_stage(&d_stage, "d");
        scaled_open_stage(&powers, "pi_powers");
        scaled_open_stage(&eighth, "eighth");
        scaled_open_stage(&pi_eighths, "pi_eighths");
        scaled_open_stage(&phi, "phi");
        scaled_open_stage(&gamma, "gamma");
        scaled_open_stage(&spread, "spread");
        ScaledWide pi_low;
        ScaledWide pi_high;
        ok = scaled_pi(job, precision, &pi_low, &pi_high, error);
        if (ok)
        {
            (void)scaled_built(&factorials,
                               [&factorial_top, &factorials]() { scaled_factorial_build(&factorials, factorial_top); });
            ok = scaled_run(job, &factorials, factorial_top + 1u, error);
        }
        if (ok)
        {
            binomials.before_stage = &factorials;
            binomials.before_limbs = factorials.layout.out_limbs;
            binomials.also_stage = &factorials;
            binomials.also_limbs = factorials.layout.out_limbs;
            (void)scaled_built(&binomials, [&binomials, &factorial_top, &factorials]() {
                scaled_binomial_build(&binomials, &factorials, factorial_top);
            });
            scaled_shared_copied(&binomials, factorials.records, factorials.record_count);
            // three words a lane, one lane to each C(a, b) with b <= a <= factorial_top
            scaled_index_taken(&binomials, 3ULL * scaled_triangle(factorial_top + 1u, 0u));
            unsigned long long filled = 0ULL;
            for (unsigned int a = 0u; a <= factorial_top; a += 1u)
            {
                for (unsigned int b = 0u; b <= a; b += 1u)
                {
                    binomials.index[filled] = a;
                    binomials.index[filled + 1ULL] = b;
                    binomials.index[filled + 2ULL] = a - b;
                    filled += 3ULL;
                }
            }
            ok = scaled_run(job, &binomials, scaled_triangle(factorial_top + 1u, 0u), error);
        }
        // E_0 to E_2jmax, each |E_2n| at max 2 (2n)!, and one width serves the table
        const unsigned int value_bits = ok ? factorials.layout.step_table[factorials.outputs[0]].out_bits + 2u : 0u;
        // E_0 to E_2jmax, one a row, in a cell of the temporary tier that the round gives back
        ScaledWide *const e_rows = scaled_wides(jmax + 1u, 1);
        e_rows[0] = scaled_wide_small(1);
        unsigned int e_count = 1u;
        ScaledTable e_table = scaled_table_none();
        if (ok)
        {
            (void)scaled_built(
                &euler, [&binomials, &euler, &value_bits]() { scaled_euler_build(&euler, &binomials, value_bits); });
            scaled_shared_copied(&euler, binomials.records, binomials.record_count);
            euler.before_table = &e_table;
            euler.before_limbs = (value_bits + 31u) / 32u;
        }
        for (unsigned int n = 1u; ok && (n <= jmax); n += 1u)
        {
            scaled_table_released(&e_table);
            e_table = scaled_table(e_rows, e_count, 1u, &value_bits, 1);
            ok = scaled_fixed(job, e_table, &value_bits, 1u, "every Euler number fits its table");
            scaled_index_taken(&euler, 2ULL * n);
            for (unsigned int j = 0u; j < n; j += 1u)
            {
                euler.index[2u * j] = scaled_triangle(2u * n, 2u * j);
                euler.index[2u * j + 1u] = j;
            }
            euler.group = n;
            ok = ok && scaled_run(job, &euler, n, error);
            if (ok)
            {
                e_rows[e_count] = scaled_wide_sum(&euler, 0u, 0ULL);
                e_count += 1u;
            }
        }
        // lambda_0 to lambda_((K + 1) / 4), one a row, in a cell of the temporary tier that the round gives back
        const unsigned int lambda_top = (top + 1u) / 4u;
        const unsigned int lambda_bits = 2u + lambda_top * (4u * lambda_top + 3u + value_bits);
        ScaledWide *const lambda_rows = scaled_wides(lambda_top + 1u, 1);
        lambda_rows[0] = scaled_wide_small(1);
        unsigned int lambda_count = 1u;
        ScaledTable e_only = scaled_table(e_rows, e_count, 1u, &value_bits, 1);
        ScaledTable lambda_table = scaled_table_none();
        if (ok && (lambda_top > 0u))
        {
            (void)scaled_built(&lambda_term, [&lambda_bits, &lambda_term, &lambda_top, &value_bits]() {
                scaled_lambda_term_build(&lambda_term, value_bits, lambda_bits, lambda_top);
            });
            scaled_shared_copied(&lambda_term, e_only.words, e_only.word_count);
            lambda_term.before_table = &lambda_table;
            lambda_term.before_limbs = (lambda_bits + 31u) / 32u;
        }
        scaled_table_released(&e_only);
        for (unsigned int l = 0u; ok && (l < lambda_top); l += 1u)
        {
            scaled_table_released(&lambda_table);
            lambda_table = scaled_table(lambda_rows, lambda_count, 1u, &lambda_bits, 1);
            ok = scaled_fixed(job, lambda_table, &lambda_bits, 1u, "every lambda fits its table");
            scaled_index_taken(&lambda_term, 2ULL * (l + 1u));
            for (unsigned int k = 0u; k <= l; k += 1u)
            {
                lambda_term.index[2u * k] = k + 1u;
                lambda_term.index[2u * k + 1u] = l - k;
            }
            lambda_term.group = l + 1u;
            ok = ok && scaled_run(job, &lambda_term, l + 1u, error);
            if (ok)
            {
                const unsigned int pair_bits[2] = {lambda_bits + 8u, 16u};
                const ScaledWide pair_values[2] = {scaled_wide_sum(&lambda_term, 0u, 0ULL), scaled_wide_small(l + 1u)};
                ScaledTable pair = scaled_table(pair_values, 1ULL, 2u, pair_bits, 1);
                ok = scaled_fixed(job, pair, pair_bits, 2u, "each lambda's sum fits its table");
                if (ok && (divide.layout.steps == 0u))
                {
                    (void)scaled_built(&divide, [&divide, &pair]() { scaled_divide_build(&divide, pair); });
                }
                scaled_shared_copied(&divide, pair.words, pair.word_count);
                scaled_table_released(&pair);
                ok = ok && scaled_run(job, &divide, 1ULL, error);
            }
            if (ok)
            {
                lambda_rows[lambda_count] = scaled_wide_out(&divide, 0ULL, 0u);
                lambda_count += 1u;
            }
        }
        // the rows of d to row K, each entry at max (3n + 2)^2 + 1 times the row before's largest, or a lambda
        unsigned int d_bits = 2u + lambda_bits;
        for (unsigned int n = 0u; n < top; n += 1u)
        {
            d_bits += 2u * scaled_bits_of(3ULL * n + 2ULL) + 1u;
        }
        // Row n of d holds 3n / 4 + 1 entries at max. The rows are flat, row n from place d_first[n], with d_count[n]
        // entries, in cells of the temporary tier that the round gives back
        unsigned int *const d_first = (unsigned int *)scaled_cleared(top + 1u, EMBED_SIZEOF(unsigned int), 1);
        unsigned int *const d_count = (unsigned int *)scaled_cleared(top + 1u, EMBED_SIZEOF(unsigned int), 1);
        if ((d_first == EMBED_NULL) || (d_count == EMBED_NULL))
        {
            {
                char error_text[512];
                VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
                mmgr_line_put(&error_line, "  exact_zeta_scaled: the pool cannot meet the rows of d\n");
                platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
            }
            platform_process_ended(1);
        }
        unsigned int d_total = 0u;
        for (unsigned int n = 0u; n <= top; n += 1u)
        {
            d_first[n] = d_total;
            d_total += 3u * n / 4u + 1u;
        }
        ScaledWide *const d_rows = scaled_wides(d_total, 1);
        d_rows[0] = scaled_wide_small(1);
        d_count[0] = 1u;
        ScaledTable d_row_table = scaled_table_none();
        const unsigned int d_constant_bits[5] = {lambda_bits, 16u, 16u, 16u, 16u};
        for (unsigned int n = 0u; ok && (n < top); n += 1u)
        {
            const unsigned int length = 3u * n / 4u + 1u;
            const unsigned int next = 3u * (n + 1u) / 4u + 1u;
            scaled_table_released(&d_row_table);
            d_row_table = scaled_table(&d_rows[d_first[n]], d_count[n], 1u, &d_bits, 1);
            const ScaledWide constant_values[5] = {lambda_rows[(n + 1u) / 4u], scaled_wide_small(3LL * n + 1LL),
                                                   scaled_wide_small(3LL * n + 2LL), scaled_wide_small(3LL * n + 3LL),
                                                   scaled_wide_small(length)};
            ScaledTable constants = scaled_table(constant_values, 1ULL, 5u, d_constant_bits, 1);
            ok = scaled_fixed(job, d_row_table, &d_bits, 1u, "every d fits its table") &&
                 scaled_fixed(job, constants, d_constant_bits, 5u, "each row's constants fit their table");
            if (ok && (d_stage.layout.steps == 0u))
            {
                (void)scaled_built(&d_stage, [&constants, &d_bits, &d_stage, &top]() {
                    scaled_d_build(&d_stage, constants, d_bits, 3u * top / 4u + 1u);
                });
                d_stage.before_table = &d_row_table;
                d_stage.before_limbs = d_row_table.limbs;
                d_stage.also_table = &d_row_table;
                d_stage.also_limbs = d_row_table.limbs;
            }
            scaled_shared_copied(&d_stage, constants.words, constants.word_count);
            scaled_table_released(&constants);
            scaled_index_taken(&d_stage, 3ULL * next);
            for (unsigned int k = 0u; k < next; k += 1u)
            {
                d_stage.index[3u * k] = 0u;
                d_stage.index[3u * k + 1u] = (k < length) ? k : length - 1u;
                d_stage.index[3u * k + 2u] = (k > 0u) ? k - 1u : 0u;
            }
            ok = ok && scaled_run(job, &d_stage, next, error);
            for (unsigned int k = 0u; ok && (k < next); k += 1u)
            {
                d_rows[d_first[n + 1u] + k] = scaled_wide_out(&d_stage, k, 0u);
            }
            d_count[n + 1u] = ok ? next : 0u;
        }
        scaled_table_released(&d_row_table);
        // pi^e for e from -2K to 2 jmax, then pi^e sin(pi / 8) and pi^e cos(pi / 8) for e from 0
        if (ok)
        {
            const ScaledWide pi_values[2] = {pi_low, pi_high};
            ScaledTable pi = scaled_table(pi_values, 1ULL, 2u, EMBED_NULL, 1);
            (void)scaled_built(&powers, [&jmax, &pi, &powers, &precision, &top]() {
                scaled_pi_power_build(&powers, pi, precision, 2u * top, 2u * jmax);
            });
            scaled_table_released(&pi);
            ok = scaled_run(job, &powers, 2u * top + 2u * jmax + 1u, error);
        }
        ScaledTable eighth_table = scaled_table_none();
        if (ok)
        {
            (void)scaled_built(&eighth, [&eighth, &precision]() { scaled_eighth_build(&eighth, precision); });
            ok = scaled_run(job, &eighth, 4ULL, error);
            int roots_valid = ok;
            ScaledWide ends[4];
            for (unsigned long long lane_index = 0ULL; ok && (lane_index < 4ULL); lane_index += 1ULL)
            {
                roots_valid = roots_valid && (scaled_wide_word(scaled_wide_out(&eighth, lane_index, 1u)) == 1);
                ends[lane_index] = scaled_wide_out(&eighth, lane_index, 0u);
            }
            sim_check(job, roots_valid, "the roots of sin(pi / 8) and cos(pi / 8) satisfy their definitions");
            ok = ok && roots_valid;
            if (ok)
            {
                eighth_table = scaled_table(ends, 1ULL, 4u, EMBED_NULL, 1);
            }
        }
        const unsigned int eighths = 2u * (2u * jmax + 1u);
        if (ok)
        {
            pi_eighths.before_table = &eighth_table;
            pi_eighths.before_limbs = eighth_table.limbs;
            (void)scaled_built(&pi_eighths, [&eighth_table, &eighths, &jmax, &pi_eighths, &powers, &precision]() {
                scaled_pi_eighth_build(&pi_eighths, &powers, eighth_table, precision, scaled_bits_of(eighths) + 1u,
                                       2u * jmax);
            });
            scaled_shared_copied(&pi_eighths, powers.records, powers.record_count);
            scaled_index_taken(&pi_eighths, 2ULL * eighths);
            for (unsigned int lane_index = 0u; lane_index < eighths; lane_index += 1u)
            {
                pi_eighths.index[2u * lane_index] = lane_index / 2u + 2u * top;
                pi_eighths.index[2u * lane_index + 1u] = 0u;
            }
            ok = scaled_run(job, &pi_eighths, eighths, error);
        }
        // phi_0 to phi_jmax
        ScaledTable phi_table = scaled_table_none();
        if (ok)
        {
            // E_2x and (2x)!, a row each x, in a cell of the temporary tier that the build gives back
            ScaledWide *const rows = scaled_wides(2ULL * (jmax + 1u), 1);
            for (unsigned int x = 0u; x <= jmax; x += 1u)
            {
                rows[2u * x] = e_rows[x];
                rows[2u * x + 1u] = scaled_wide_out(&factorials, 2ULL * x, 0u);
            }
            ScaledTable phi_rows = scaled_table(rows, jmax + 1u, 2u, EMBED_NULL, 1);
            scaled_released(rows);
            phi.before_stage = &factorials;
            phi.before_limbs = factorials.layout.out_limbs;
            phi.also_stage = &pi_eighths;
            phi.also_limbs = pi_eighths.layout.out_limbs;
            (void)scaled_built(&phi, [&factorials, &jmax, &phi, &phi_rows, &pi_eighths, &precision]() {
                scaled_phi_build(&phi, phi_rows, &factorials, &pi_eighths, jmax, precision);
            });
            scaled_table_released(&phi_rows);
            scaled_index_taken(&phi, 3ULL * row * row);
            unsigned long long filled = 0ULL;
            for (unsigned int j = 0u; j < row; j += 1u)
            {
                for (unsigned int m = 0u; m < row; m += 1u)
                {
                    const int valid = (m <= j);
                    phi.index[filled] = valid ? j - m : 0u;
                    phi.index[filled + 1ULL] = m;
                    phi.index[filled + 2ULL] = valid ? 2u * (2u * j - m) + (m % 2u) : 0u;
                    filled += 3ULL;
                }
            }
            ok = scaled_run(job, &phi, (unsigned long long)row * row, error);
        }
        if (ok)
        {
            // phi_j below and above, a row each j, in a cell of the temporary tier that the table copies
            ScaledWide *const rows = scaled_wides(2ULL * row, 1);
            for (unsigned int j = 0u; j < row; j += 1u)
            {
                rows[2u * j] = scaled_wide_sum(&phi, 0u, j);
                rows[2u * j + 1u] = scaled_wide_sum(&phi, 1u, j);
            }
            phi_table = scaled_table(rows, row, 2u, EMBED_NULL, 1);
            scaled_released(rows);
        }
        // gamma_(n,i) below and above, lane (n count + i) 8 + k
        if (ok)
        {
            // d_(n,k) and pi^(2k + 2K - 2n) below and above, a row each n and k. They are in a cell of the temporary
            // tier that the table copies
            ScaledWide *const rows = scaled_wides(3ULL * (top + 1u) * 8u, 1);
            unsigned long long at = 0ULL;
            for (unsigned int n = 0u; n <= top; n += 1u)
            {
                for (unsigned int k = 0u; k < 8u; k += 1u)
                {
                    const unsigned int power = 2u * k + 2u * top - 2u * n;
                    rows[at] = (k < d_count[n]) ? d_rows[d_first[n] + k] : scaled_wide_small(0);
                    rows[at + 1ULL] = scaled_wide_out(&powers, power, 0u);
                    rows[at + 2ULL] = scaled_wide_out(&powers, power, 1u);
                    at += 3ULL;
                }
            }
            ScaledTable gamma_rows = scaled_table(rows, (top + 1ULL) * 8ULL, 3u, EMBED_NULL, 1);
            scaled_released(rows);
            gamma.before_stage = &binomials;
            gamma.before_limbs = binomials.layout.out_limbs;
            gamma.also_table = &phi_table;
            gamma.also_limbs = phi_table.limbs;
            (void)scaled_built(
                &gamma, [&big_e, &binomials, &count, &gamma, &gamma_rows, &phi_table, &precision, &top]() {
                    scaled_gamma_build(&gamma, gamma_rows, &binomials, phi_table, top, count, precision, big_e);
                });
            scaled_table_released(&gamma_rows);
            scaled_index_taken(&gamma, 3ULL * (top + 1u) * count * 8ULL);
            unsigned long long filled = 0ULL;
            for (unsigned int n = 0u; n <= top; n += 1u)
            {
                for (unsigned int i = 0u; i < count; i += 1u)
                {
                    for (unsigned int k = 0u; k < 8u; k += 1u)
                    {
                        const int valid = (4u * k <= 3u * n) && ((i + n) % 2u == 0u);
                        const unsigned int m = valid ? 3u * n - 4u * k : 0u;
                        gamma.index[filled] = n * 8u + k;
                        gamma.index[filled + 1ULL] = valid ? scaled_triangle(i + m, m) : 0u;
                        gamma.index[filled + 2ULL] = valid ? (i + m) / 2u : 0u;
                        filled += 3ULL;
                    }
                }
            }
            gamma.group = 8u;
            ok = scaled_run(job, &gamma, (unsigned long long)(top + 1u) * count * 8ULL, error);
        }
        // gamma_(n,i) below and above, a row each n and i, in a cell of the temporary tier that the round gives back.
        // The lower end of row n count + i is value 2 (n count + i), and the upper the value after it
        ScaledWide *const ends = scaled_wides(2ULL * (top + 1u) * count, 1);
        if (ok)
        {
            for (unsigned long long at = 0ULL; at < (unsigned long long)(top + 1u) * count; at += 1ULL)
            {
                ends[2ULL * at] = scaled_wide_sum(&gamma, 0u, at);
                ends[2ULL * at + 1ULL] = scaled_wide_sum(&gamma, 1u, at);
            }
            ScaledTable spread_rows = scaled_table(ends, (top + 1ULL) * count, 2u, EMBED_NULL, 1);
            (void)scaled_built(&spread,
                               [&count, &spread, &spread_rows]() { scaled_spread_build(&spread, spread_rows, count); });
            scaled_table_released(&spread_rows);
            ok = scaled_run(job, &spread, (unsigned long long)(top + 1u) * count, error);
        }
        // the last eight of each curve contain 0 between their ends, or the count doubles
        int closes = ok;
        for (unsigned int n = 0u; ok && (n <= top); n += 1u)
        {
            for (unsigned int i = count - 8u; i < count; i += 1u)
            {
                const unsigned long long at = 2ULL * ((unsigned long long)n * count + i);
                closes = closes && (ends[at].sign <= 0) && (ends[at + 1ULL].sign >= 0);
            }
        }
        // the curves fit the constants' arrays of SCALED_TOP + 1 curves
        closes = closes && (top <= SCALED_TOP);
        if (ok && closes)
        {
            // each curve to its last coefficient that does not hold 0. The curves are one after another in a cell of
            // the persistent tier, which the constants hold for the run
            unsigned int lasts[SCALED_TOP + 1u];
            unsigned int retained = 0u;
            for (unsigned int n = 0u; n <= top; n += 1u)
            {
                unsigned int last = 0u;
                for (unsigned int i = 0u; i < count; i += 1u)
                {
                    const unsigned long long at = 2ULL * ((unsigned long long)n * count + i);
                    last = ((ends[at].sign > 0) || (ends[at + 1ULL].sign < 0)) ? i : last;
                }
                lasts[n] = last;
                retained += last + 1u;
            }
            scaled_released(out->gammas);
            out->gammas = scaled_wides(retained, 0);
            out->curves = top + 1u;
            out->spread_count = top + 1u;
            unsigned int place = 0u;
            for (unsigned int n = 0u; n <= top; n += 1u)
            {
                out->gamma_first[n] = place;
                out->gamma_count[n] = lasts[n] + 1u;
                for (unsigned int i = 0u; i <= lasts[n]; i += 1u)
                {
                    out->gammas[place] = ends[2ULL * ((unsigned long long)n * count + i)];
                    place += 1u;
                }
                out->spreads[n] = scaled_wide_sum(&spread, 0u, n);
            }
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  C_0 to C_");
                mmgr_line_decimal(output_line, top, 1u);
                mmgr_line_put(output_line, ": Gabcke's coefficients from the Euler numbers at 2^-");
                mmgr_line_decimal(output_line, precision, 1u);
                mmgr_line_put(output_line, ", ");
                mmgr_line_decimal(output_line, count, 1u);
                mmgr_line_put(output_line, " a curve, stored at 2^-");
                mmgr_line_decimal(output_line, big_e, 1u);
                mmgr_line_put(output_line, ":");
                platform_line_out_ended();
            }
            for (unsigned int n = 0u; n <= top; n += 1u)
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, " ");
                mmgr_line_decimal(output_line, out->gamma_count[n], 1u);
                platform_line_out_ended();
            }
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            platform_line_flushed();
            done = 1;
        }
        scaled_table_released(&e_table);
        scaled_table_released(&lambda_table);
        scaled_table_released(&eighth_table);
        scaled_table_released(&phi_table);
        scaled_released(e_rows);
        scaled_released(lambda_rows);
        scaled_released(d_first);
        scaled_released(d_count);
        scaled_released(d_rows);
        scaled_released(ends);
        scaled_release(&factorials);
        scaled_release(&binomials);
        scaled_release(&euler);
        scaled_release(&lambda_term);
        scaled_release(&divide);
        scaled_release(&d_stage);
        scaled_release(&powers);
        scaled_release(&eighth);
        scaled_release(&pi_eighths);
        scaled_release(&phi);
        scaled_release(&gamma);
        scaled_release(&spread);
    }
    sim_check(job, done, "the last eight coefficients of every curve contain 0 within 1024 a curve");
    return ok && done;
}

// pi, the logarithms' constants, ln 2, cos's coefficients and bound, theta's constants and Gabcke's curves
static int scaled_constants(SimResults *job, ScaledConstants *k, EngineError *error)
{
    int ok = scaled_pi(job, k->precision, &k->pi_low, &k->pi_high, error);
    // Lambda and the c_k for each logarithm, a / c at max 1/3 and 9^-L below 2^-P, and ln 2 = 2 artanh(1/3)
    k->log_terms = k->precision / 3u + 4u;
    // Lambda, the c_k and ln 2 below and above, one row, in a cell of the temporary tier that the call gives back. The
    // two values of ln 2 are 0 until the ln_2 stage gives them
    const unsigned int columns = k->log_terms + 3u;
    ScaledWide *const row = scaled_wides(columns, 1);
    ok = ok && scaled_lambda_row(job, k->log_terms, row, error);
    row[k->log_terms + 1u] = scaled_wide_small(0);
    row[k->log_terms + 2u] = scaled_wide_small(0);
    ScaledStage two;
    ScaledStage cosine;
    ScaledStage theta;
    scaled_open_stage(&two, "ln_2");
    scaled_open_stage(&cosine, "cos_constants");
    scaled_open_stage(&theta, "theta_constants");
    if (ok)
    {
        ScaledTable constants = scaled_table(row, 1ULL, columns, EMBED_NULL, 1);
        const ScaledWide third[3] = {scaled_wide_small(1), scaled_wide_small(3), scaled_wide_small(0)};
        ScaledTable value = scaled_table(third, 1ULL, 3u, EMBED_NULL, 1);
        two.before_table = &constants;
        two.before_limbs = constants.limbs;
        (void)scaled_built(&two, [&constants, &k, &two, &value]() {
            scaled_ln_build(&two, k->precision, value, constants, k->log_terms, k->precision);
        });
        scaled_table_released(&value);
        ok = scaled_run(job, &two, 1ULL, error);
        two.before_table = EMBED_NULL;
        scaled_table_released(&constants);
    }
    if (ok)
    {
        row[k->log_terms + 1u] = scaled_wide_out(&two, 0ULL, 0u);
        row[k->log_terms + 2u] = scaled_wide_out(&two, 0ULL, 1u);
        k->two_high = scaled_wide_out(&two, 0ULL, 1u);
        // the logs' constants, which each cell reads, in cells of the persistent tier for the run
        k->logs = scaled_table(row, 1ULL, columns, EMBED_NULL, 0);
    }
    scaled_released(row);
    const ScaledWide pi_values[2] = {k->pi_low, k->pi_high};
    ScaledTable pi = scaled_table(pi_values, 1ULL, 2u, EMBED_NULL, 1);
    const unsigned int cos_top = k->w / 4u + 8u;
    if (ok)
    {
        (void)scaled_built(
            &cosine, [&cos_top, &cosine, &k, &pi]() { scaled_cosine_build(&cosine, pi, k->w, k->precision, cos_top); });
        ok = scaled_run(job, &cosine, 1ULL, error);
    }
    unsigned int terms = 0u;
    for (unsigned int j = 1u; ok && (terms == 0u) && (j <= cos_top); j += 1u)
    {
        terms = (scaled_wide_word(scaled_wide_out(&cosine, 0ULL, 4u * j + 3u)) == 1) ? j : 0u;
    }
    sim_check(job, !ok || (terms > 0u), "cos's rest falls below 2^-W within the terms its program contains");
    ok = ok && (terms > 0u);
    if (ok)
    {
        k->cos_bound = scaled_wide_out(&cosine, 0ULL, 4u * terms + 2u);
        // the k_j, which each cell reads, in a cell of the persistent tier for the run
        k->k_low = scaled_wides(terms, 0);
        k->k_count = terms;
        for (unsigned int j = 0u; j < terms; j += 1u)
        {
            k->k_low[j] = scaled_wide_out(&cosine, 0ULL, 4u * j);
        }
        (void)scaled_built(&theta,
                           [&k, &pi, &theta]() { scaled_theta_constants_build(&theta, pi, k->w, k->precision); });
        ok = scaled_run(job, &theta, 1ULL, error);
    }
    scaled_table_released(&pi);
    for (unsigned int at = 0u; ok && (at < SCALED_THETA_CONSTANTS); at += 1u)
    {
        k->theta[at] = scaled_wide_out(&theta, 0ULL, at);
    }
    k->theta_brent = ok ? scaled_wide_out(&theta, 0ULL, 7u) : scaled_wide_small(0);
    scaled_release(&two);
    scaled_release(&cosine);
    scaled_release(&theta);
    if (ok)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  pi at 2^-");
            mmgr_line_decimal(output_line, k->precision, 1u);
            mmgr_line_put(output_line, " by Machin's formula, ln 2 by artanh, cos by ");
            mmgr_line_decimal(output_line, terms, 1u);
            mmgr_line_put(output_line, " terms, theta's constants at 2^-");
            mmgr_line_decimal(output_line, k->w, 1u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_line_flushed();
    }
    if (ok && k->em)
    {
        ok = scaled_bernoulli(job, SCALED_EM_TERMS, k->bernoulli, &k->bernoulli_count, error);
        if (ok)
        {
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  B_2 to B_");
                mmgr_line_decimal(output_line, 2u * SCALED_EM_TERMS, 1u);
                mmgr_line_put(output_line, " by their recurrence, each whole times (");
                mmgr_line_decimal(output_line, 2u * SCALED_EM_TERMS + 1u, 1u);
                mmgr_line_put(output_line, ")!");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            platform_line_flushed();
        }
    }
    return ok && scaled_curves(job, SCALED_TOP, k->big_e, k, error);
}

// the inputs of a cell: the ln n and n^(-1/2) of each pole, and the lattice that its rate needs. Then U_0,
// ln(U_0 / 2^b), the constants of the log series, and the bound of the verdict
static int scaled_inputs(SimResults *job, const ScaledConstants &k, unsigned long long nu, unsigned long long rate,
                         ScaledCell *cell, EngineError *error)
{
    const unsigned int precision = k.precision;
    const unsigned int w = k.w;
    ScaledStage poles;
    ScaledStage logs;
    ScaledStage lattice;
    ScaledStage setup;
    ScaledStage small_log;
    ScaledStage half;
    ScaledStage bound;
    scaled_open_stage(&poles, "poles");
    scaled_open_stage(&logs, "pole_logs");
    scaled_open_stage(&lattice, "rate");
    scaled_open_stage(&setup, "setup");
    scaled_open_stage(&small_log, "first_log");
    scaled_open_stage(&half, "half");
    scaled_open_stage(&bound, "bound");
    const ScaledWide nu_wide = scaled_wide_small((long long)nu);
    sim_check(job, (nu >> SCALED_NU_BITS) == 0ULL, "the cell's nu fits its field");
    int ok = (nu >> SCALED_NU_BITS) == 0ULL;
    // by Euler-Maclaurin, N and Johansson's bound for the cell, and the poles to N; else the poles to nu + 1
    const int em = nu < SCALED_EM_BELOW;
    ScaledStage em_n;
    scaled_open_stage(&em_n, "em_n");
    unsigned long long count = nu + 1ULL;
    if (ok && em)
    {
        const ScaledWide record_values[3] = {k.pi_low, k.pi_high, nu_wide};
        const unsigned int record_floors[3] = {0u, 0u, SCALED_NU_BITS + 1u};
        ScaledTable record = scaled_table(record_values, 1ULL, 3u, record_floors, 1);
        (void)scaled_built(&em_n, [&em_n, &precision, &record, &w]() {
            scaled_em_n_build(&em_n, record, precision, w, SCALED_EM_TERMS);
        });
        scaled_table_released(&record);
        ok = scaled_run(job, &em_n, 1ULL, error);
        const int rooted = ok && (scaled_wide_word(scaled_wide_out(&em_n, 0ULL, 2u)) == 1);
        sim_check(job, rooted, "Euler-Maclaurin's N and its root satisfy their definitions");
        count = rooted ? (unsigned long long)scaled_wide_word(scaled_wide_out(&em_n, 0ULL, 0u)) : 0ULL;
        const int fits = rooted && (count > nu + 1ULL) && ((count >> SCALED_NU_BITS) == 0ULL);
        sim_check(job, fits, "Euler-Maclaurin's N lies past the cell's poles and fits its field");
        ok = ok && fits;
    }
    // each pole n to `count`: a, c and m for ln n, and n^(-1/2) below and above
    (void)scaled_built(&poles, [&count, &poles, &w]() { scaled_poles_build(&poles, w, count); });
    ok = ok && scaled_run(job, &poles, count, error);
    int roots_valid = ok;
    // a, c and m of each pole, a row each, in a cell of the temporary tier that the table copies
    ScaledWide *const rows = scaled_wides(3ULL * count, 1);
    for (unsigned long long n = 0ULL; ok && (n < count); n += 1ULL)
    {
        rows[3ULL * n] = scaled_wide_out(&poles, n, 0u);
        rows[3ULL * n + 1ULL] = scaled_wide_out(&poles, n, 1u);
        rows[3ULL * n + 2ULL] = scaled_wide_out(&poles, n, 2u);
        roots_valid = roots_valid && (scaled_wide_word(scaled_wide_out(&poles, n, 5u)) == 1);
    }
    sim_check(job, roots_valid, "each pole's root satisfies its definition");
    ok = ok && roots_valid;
    if (ok)
    {
        ScaledTable values = scaled_table(rows, count, 3u, EMBED_NULL, 1);
        logs.before_table = &k.logs;
        logs.before_limbs = k.logs.limbs;
        (void)scaled_built(&logs, [&k, &logs, &precision, &values, &w]() {
            scaled_ln_build(&logs, precision, values, k.logs, k.log_terms, w);
        });
        scaled_table_released(&values);
        ok = scaled_run(job, &logs, count, error);
    }
    scaled_released(rows);
    if (ok)
    {
        const ScaledWide rate_values[4] = {scaled_wide_out(&logs, nu - 1ULL, 0u), scaled_wide_out(&logs, nu, 1u),
                                           nu_wide, scaled_wide_small((long long)rate)};
        const unsigned int rate_floors[4] = {0u, 0u, SCALED_NU_BITS + 1u, 64u};
        ScaledTable record = scaled_table(rate_values, 1ULL, 4u, rate_floors, 1);
        (void)scaled_built(&lattice,
                           [&lattice, &precision, &record]() { scaled_rate_build(&lattice, record, precision); });
        scaled_table_released(&record);
        ok = scaled_run(job, &lattice, 1ULL, error);
    }
    const unsigned int b = ok ? (unsigned int)scaled_wide_word(scaled_wide_out(&lattice, 0ULL, 0u)) : 0u;
    sim_check(job, !ok || ((b >= 4u) && (b <= 40u)), "the rate's lattice is 2^-4 to 2^-40");
    ok = ok && (b >= 4u) && (b <= 40u);
    if (ok)
    {
        const unsigned int nu_floor = SCALED_NU_BITS + 1u;
        ScaledTable record = scaled_table(&nu_wide, 1ULL, 1u, &nu_floor, 1);
        (void)scaled_built(&setup, [&b, &record, &setup]() { scaled_setup_build(&setup, record, b); });
        scaled_table_released(&record);
        ok = scaled_run(job, &setup, 1ULL, error);
        const int rooted = ok && (scaled_wide_word(scaled_wide_out(&setup, 0ULL, 5u)) == 1);
        sim_check(job, rooted, "the cell's roots satisfy their definitions");
        ok = ok && rooted;
    }
    // ln(U_0 / 2^b) = (ln nu + 2 artanh(a / c)) / 2, a = U_0^2 - nu 4^b and c = U_0^2 + nu 4^b, a / c below 2^-(b - 1)
    const unsigned int small_terms = ok ? precision / (2u * (b - 1u)) + 2u : 2u;
    // Lambda, the c_k and two zeros, one row, in a cell of the temporary tier that the call gives back
    ScaledWide *const small_row = scaled_wides(small_terms + 3u, 1);
    ok = ok && scaled_lambda_row(job, small_terms, small_row, error);
    if (ok)
    {
        small_row[small_terms + 1u] = scaled_wide_small(0);
        small_row[small_terms + 2u] = scaled_wide_small(0);
        ScaledTable constants = scaled_table(small_row, 1ULL, small_terms + 3u, EMBED_NULL, 1);
        const ScaledWide value_values[3] = {scaled_wide_out(&setup, 0ULL, 2u), scaled_wide_out(&setup, 0ULL, 3u),
                                            scaled_wide_small(0)};
        ScaledTable value = scaled_table(value_values, 1ULL, 3u, EMBED_NULL, 1);
        small_log.before_table = &constants;
        small_log.before_limbs = constants.limbs;
        (void)scaled_built(&small_log, [&constants, &precision, &small_log, &small_terms, &value, &w]() {
            scaled_ln_build(&small_log, precision, value, constants, small_terms, w);
        });
        scaled_table_released(&value);
        ok = scaled_run(job, &small_log, 1ULL, error);
        small_log.before_table = EMBED_NULL;
        scaled_table_released(&constants);
    }
    scaled_released(small_row);
    if (ok)
    {
        const ScaledWide half_values[4] = {scaled_wide_out(&logs, nu - 1ULL, 0u), scaled_wide_out(&logs, nu - 1ULL, 1u),
                                           scaled_wide_out(&small_log, 0ULL, 0u),
                                           scaled_wide_out(&small_log, 0ULL, 1u)};
        ScaledTable record = scaled_table(half_values, 1ULL, 4u, EMBED_NULL, 1);
        (void)scaled_built(&half,
                           [&half, &precision, &record, &w]() { scaled_half_build(&half, record, precision, w); });
        scaled_table_released(&record);
        ok = scaled_run(job, &half, 1ULL, error);
    }
    cell->nu = nu;
    cell->em = em;
    cell->heads = em ? count - 1ULL : nu;
    cell->n = scaled_wide_small((long long)count);
    cell->bernoulli = k.bernoulli;
    cell->bernoulli_count = k.bernoulli_count;
    cell->b = b;
    cell->lanes = ok ? (unsigned long long)scaled_wide_word(scaled_wide_out(&setup, 0ULL, 1u)) : 0ULL;
    cell->first = ok ? scaled_wide_out(&setup, 0ULL, 0u) : scaled_wide_small(0);
    const unsigned long long first = (unsigned long long)scaled_wide_word(cell->first);
    // the series of A takes L terms, with its rest below 2^-(W + 4) at the last lane. The value l / D is below 2^-g,
    // with g the bits of `D = 2 U_0 + l` less one, less those of l. The rest is below 2^(-g (2L + 1))
    const unsigned int d_bits = ok ? scaled_bits_of(2ULL * first + cell->lanes - 1ULL) : 0u;
    const unsigned int l_bits = ok ? scaled_bits_of(cell->lanes - 1ULL) : 0u;
    sim_check(job, !ok || ((cell->lanes > 8ULL) && (d_bits > l_bits + 1u)), "the cell's lanes are fewer than U_0");
    ok = ok && (cell->lanes > 8ULL) && (d_bits > l_bits + 1u);
    const unsigned int gap = ok ? d_bits - 1u - l_bits : 1u;
    unsigned int terms = 2u;
    while (gap * (2u * terms + 1u) < w + 4u)
    {
        terms += 1u;
    }
    // Lambda and the c_k of the cell's series. The c_k stay in the cell, and the cell's caller gives them back
    ScaledWide *const row = scaled_wides(terms + 1u, 1);
    ok = ok && scaled_lambda_row(job, terms, row, error);
    cell->c = EMBED_NULL;
    cell->c_count = 0u;
    cell->poles = EMBED_NULL;
    cell->pole_count = 0ULL;
    for (unsigned int at = 0u; at < SCALED_CELL_THETA; at += 1u)
    {
        cell->theta[at] = scaled_wide_small(0);
    }
    if (ok)
    {
        cell->c = scaled_wides(terms, 1);
        cell->c_count = terms;
        for (unsigned int at = 0u; at < terms; at += 1u)
        {
            cell->c[at] = row[1u + at];
        }
        cell->theta[0] = scaled_wide_out(&half, 0ULL, 0u);
        cell->theta[1] = scaled_wide_out(&half, 0ULL, 1u);
        for (unsigned int at = 0u; at < SCALED_THETA_CONSTANTS; at += 1u)
        {
            cell->theta[2u + at] = k.theta[at];
        }
        cell->theta[9] = row[0];
        cell->theta[10] = scaled_wide_small(2LL * terms + 1LL);
        // four values a pole, ln n and n^(-1/2) each below and above, and the cell's caller gives them back
        cell->pole_count = 4ULL * cell->heads;
        cell->poles = scaled_wides(cell->pole_count, 1);
        for (unsigned long long n = 0ULL; n < cell->heads; n += 1ULL)
        {
            cell->poles[4ULL * n] = scaled_wide_out(&logs, n, 2u);
            cell->poles[4ULL * n + 1ULL] = scaled_wide_out(&logs, n, 3u);
            cell->poles[4ULL * n + 2ULL] = scaled_wide_out(&poles, n, 3u);
            cell->poles[4ULL * n + 3ULL] = scaled_wide_out(&poles, n, 4u);
        }
    }
    scaled_released(row);
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        cell->tail[at] = scaled_wide_small(0);
    }
    if (ok && em)
    {
        // theta's bound from t = 2 pi, and the tail's pole N
        cell->theta[8] = k.theta_brent;
        cell->tail[0] = scaled_wide_out(&logs, count - 1ULL, 2u);
        cell->tail[1] = scaled_wide_out(&logs, count - 1ULL, 3u);
        cell->tail[2] = scaled_wide_out(&poles, count - 1ULL, 3u);
        cell->tail[3] = scaled_wide_out(&poles, count - 1ULL, 4u);
        cell->verdict = scaled_wide_out(&em_n, 0ULL, 1u);
    }
    if (ok && !em)
    {
        // pi below, then s_0 to s_K, then nu, one row, in a cell of the temporary tier that the table copies
        const unsigned int columns = k.spread_count + 2u;
        ScaledWide *const record_values = scaled_wides(columns, 1);
        unsigned int *const floors = (unsigned int *)scaled_cleared(columns, EMBED_SIZEOF(unsigned int), 1);
        if (floors == EMBED_NULL)
        {
            {
                char error_text[512];
                VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
                mmgr_line_put(&error_line,
                              "  exact_zeta_scaled: the pool cannot meet the widths of the verdict's record\n");
                platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
            }
            platform_process_ended(1);
        }
        record_values[0] = k.pi_low;
        for (unsigned int at = 0u; at < k.spread_count; at += 1u)
        {
            record_values[1u + at] = k.spreads[at];
        }
        record_values[columns - 1u] = nu_wide;
        floors[columns - 1u] = SCALED_NU_BITS + 1u;
        ScaledTable record = scaled_table(record_values, 1ULL, columns, floors, 1);
        scaled_released(record_values);
        scaled_released(floors);
        (void)scaled_built(&bound, [&bound, &k, &precision, &record, &w]() {
            scaled_bound_build(&bound, record, k.spread_count - 1u, w, precision, k.big_e, SCALED_GABCKE_D);
        });
        scaled_table_released(&record);
        ok = scaled_run(job, &bound, 1ULL, error);
        const int bounded = ok && (scaled_wide_word(scaled_wide_out(&bound, 0ULL, 3u)) == 1);
        sim_check(job, bounded, "the verdict's roots satisfy their definitions");
        ok = ok && bounded;
        cell->verdict = ok ? scaled_wide_out(&bound, 0ULL, 0u) : scaled_wide_small(0);
    }
    cell->verdict = ok ? cell->verdict : scaled_wide_small(0);
    cell->big_e = k.big_e;
    cell->w = w;
    cell->precision = precision;
    cell->gammas = k.gammas;
    cell->gamma_first = k.gamma_first;
    cell->gamma_count = k.gamma_count;
    cell->curves = k.curves;
    cell->cos_bound = &k.cos_bound;
    cell->k_low = k.k_low;
    cell->k_count = k.k_count;
    cell->pi_low = &k.pi_low;
    cell->pi_high = &k.pi_high;
    cell->two_high = &k.two_high;
    scaled_release(&em_n);
    scaled_release(&poles);
    scaled_release(&logs);
    scaled_release(&lattice);
    scaled_release(&setup);
    scaled_release(&small_log);
    scaled_release(&half);
    scaled_release(&bound);
    return ok;
}

// the cell's c_k and poles given back, which scaled_inputs took
static void scaled_inputs_released(ScaledCell *cell)
{
    scaled_released(cell->c);
    scaled_released(cell->poles);
    cell->c = EMBED_NULL;
    cell->c_count = 0u;
    cell->poles = EMBED_NULL;
    cell->pole_count = 0ULL;
}

// The pool of the program, in banks of MMgr. It holds the steps and fields of each stage's program on the persistent
// tier. It also holds the temporary cells of the record compiler, past 64 MB for a cell. Each cell is at max 2^31 bytes
extern "C" unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 32u;
}

// The pool of the device. The record programs, the code generator of the device and the parts of each sweep take
// their cells from it
extern "C" unsigned long long device_pool_bytes(void)
{
    return 2ULL << 30u;
}

int program_main(int count, char **arguments)
{
    SimResults job;
    char job_capacity[SIM_LINE_CAPACITY];
    sim_open(&job, job_capacity);
    if (count != 6)
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "  usage: exact_zeta_scaled <first> <last> <E> <W> <rate>\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        return 2;
    }
    unsigned long long given[5] = {0ULL, 0ULL, 0ULL, 0ULL, 0ULL};
    int read = 1;
    for (int at = 0; at < 5; at += 1)
    {
        const char *end = EMBED_NULL;
        given[at] = EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = arguments[1 + at], .end = &end, .base = 10u);
        read = read && (end != arguments[1 + at]) && (*end == '\0');
    }
    // the bound of Trudgian is valid past `t = 168 pi`, from cell 10. Below it, the cells run by Euler-Maclaurin from
    // cell 1, and the N of cell 10 closes their count. E and W are widths that the record uses
    const int from_one = (given[0] == 1ULL) && (given[1] >= SCALED_EM_BELOW);
    read = read && (from_one || (given[0] >= SCALED_EM_BELOW)) && (given[1] >= given[0]) &&
           (given[1] < (1ULL << 16u)) && (given[2] >= 16ULL) && (given[2] <= 1024ULL) && (given[3] >= 16ULL) &&
           (given[3] <= 1024ULL) && (given[4] > 0ULL) && (given[4] < (1ULL << 16u));
    if (!read)
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "  exact_zeta_scaled: the cells run from 1 to 10 or past, or from 10 on, E and "
                                       "W from 16 to 1024, the rate from 1\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        return 2;
    }
    const unsigned long long first_cell = given[0];
    const unsigned long long last_cell = given[1];
    const unsigned long long rate = given[4];
    // the constants, which every cell reads, in one cell of the persistent tier for the run, zeros at rest
    ScaledConstants *const held = (ScaledConstants *)scaled_cleared(1ULL, EMBED_SIZEOF(ScaledConstants), 0);
    if (held == EMBED_NULL)
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "  exact_zeta_scaled: the pool cannot meet the constants of the run\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        return 2;
    }
    ScaledConstants &constants = *held;
    constants.big_e = (unsigned int)given[2];
    constants.w = (unsigned int)given[3];
    constants.precision = ((constants.w > constants.big_e) ? constants.w : constants.big_e) + 64u;
    constants.em = from_one;
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    int ok = sim_job_submit(&job, "exact_zeta_scaled", count, arguments, SCALED_DECLARED);
    ok = ok && scaled_constants(&job, &constants, &error);
    // a cell whose count does not close runs again at four times the rate, to round 3 at max. The count and the round
    // of each cell, `cell_count` of them, are in cells of the persistent tier for the run
    const unsigned long long cell_room = last_cell - first_cell + 1ULL;
    ScaledCount *const cells = (ScaledCount *)scaled_cleared(cell_room, EMBED_SIZEOF(ScaledCount), 0);
    unsigned int *const rounds = (unsigned int *)scaled_cleared(cell_room, EMBED_SIZEOF(unsigned int), 0);
    if ((cells == EMBED_NULL) || (rounds == EMBED_NULL))
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "  exact_zeta_scaled: the pool cannot meet the counts of ");
            mmgr_line_decimal(&error_line, (embed_u64)(cell_room), 1u);
            mmgr_line_put(&error_line, " cells\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        return 2;
    }
    embed_word cell_count = 0u;
    unsigned long long refined = 0ULL;
    auto run_cell = [&cell_count, &cells, &constants, &error, &first_cell, &job, &ok, &rate, &refined,
                     &rounds](unsigned long long nu, unsigned int from) {
        ScaledCount got = {};
        int closes = 0;
        unsigned int round = from;
        for (; ok && !closes && (round <= SCALED_ROUNDS); round += 1u)
        {
            ScaledCell cell;
            ok = scaled_inputs(&job, constants, nu, rate << (2u * round), &cell, &error);
            got = ScaledCount();
            ok = ok && scaled_cell(&job, cell, &got, &error);
            scaled_inputs_released(&cell);
            closes = got.checked && (got.em || (got.between == got.high - got.low));
            refined += (round > 0u) ? 1ULL : 0ULL;
        }
        const embed_word at = (embed_word)(nu - first_cell);
        cells[at] = got;
        rounds[at] = round - 1u;
        cell_count = (at + 1u > cell_count) ? at + 1u : cell_count;
        return round - 1u;
    };
    for (unsigned long long nu = first_cell; ok && (nu <= last_cell); nu += 1ULL)
    {
        run_cell(nu, 0u);
    }
    // the changes across seam `at`, and whether they number N's rise: from cell 1, the changes from t = 2 pi to the
    // first cell Turing's method is valid
    auto across_of = [&cells](embed_word at) {
        const ScaledCount &got = cells[at];
        const ScaledCount &ahead = cells[at + 1u];
        return got.after + ((got.last_sign * ahead.first_sign < 0) ? 1 : 0) + ahead.before;
    };
    auto meets_at = [&across_of, &cells](embed_word at, long long before) -> int {
        const ScaledCount &got = cells[at];
        const ScaledCount &ahead = cells[at + 1u];
        if (ahead.em)
        {
            return 1;
        }
        return got.em ? (before + across_of(at) == ahead.low) : (across_of(at) == ahead.low - got.high);
    };
    // a seam whose changes fall short holds a close pair past the point e of one cell, or before the point a of the
    // next. Both cells run again a round finer, to round 3 at max.
    //
    // the cells to run again, both cells of each short seam, in a cell of the temporary tier that each pass gives back
    for (unsigned int pass = 0u; ok && (pass < SCALED_ROUNDS); pass += 1u)
    {
        int *const again = (int *)scaled_cleared(cell_count, EMBED_SIZEOF(int), 1);
        if (again == EMBED_NULL)
        {
            {
                char error_text[512];
                VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
                mmgr_line_put(&error_line, "  exact_zeta_scaled: the pool cannot meet the marks of ");
                mmgr_line_decimal(&error_line, (embed_u64)(cell_count), 1u);
                mmgr_line_put(&error_line, " cells\n");
                platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
            }
            return 2;
        }
        embed_word short_seams = 0u;
        long long before = 0;
        for (embed_word at = 0u; at + 1u < cell_count; at += 1u)
        {
            before += cells[at].between + ((cells[at].em && cells[at + 1u].em) ? across_of(at) : 0);
            if (!meets_at(at, before))
            {
                again[at] = 1;
                again[at + 1u] = 1;
                short_seams += 1u;
            }
        }
        for (embed_word at = 0u; ok && (at < cell_count); at += 1u)
        {
            if (again[at] && (rounds[at] < SCALED_ROUNDS))
            {
                run_cell(first_cell + at, rounds[at] + 1u);
            }
        }
        scaled_released(again);
        if (short_seams == 0u)
        {
            break;
        }
    }
    // each seam: N at the point e of cell nu and the point a of cell nu + 1, against the changes. These are the changes
    // after e, across the seam where the last sign and the first of the next cell differ, and before a.
    // From cell 1, the count starts at `t = 2 pi` with no N computed. Each change to the point a of cell 10 must number
    // N there. Then no zero lies below 2 pi, and each one to point a is on the line and simple
    int closed = ok;
    long long total = 0;
    for (embed_word at = 0u; ok && (at < cell_count); at += 1u)
    {
        const ScaledCount &got = cells[at];
        closed = closed && got.checked && (got.em || (got.between == got.high - got.low));
        total += got.between;
        if (at + 1u < cell_count)
        {
            const ScaledCount &ahead = cells[at + 1u];
            const long long flip = (got.last_sign * ahead.first_sign < 0) ? 1 : 0;
            if (got.em && ahead.em)
            {
                total += flip;
                continue;
            }
            const long long across = got.after + flip + ahead.before;
            const int meets = got.em ? (total + across == ahead.low) : (across == ahead.low - got.high);
            if (got.em)
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  cells ");
                mmgr_line_decimal(output_line, first_cell, 1u);
                mmgr_line_put(output_line, " to ");
                mmgr_line_decimal(output_line, first_cell + at, 1u);
                mmgr_line_put(output_line, " by Euler-Maclaurin and the seam to cell ");
                mmgr_line_decimal(output_line, first_cell + at + 1u, 1u);
                mmgr_line_put(output_line, ": ");
                mmgr_line_decimal_signed(output_line, total + across);
                mmgr_line_put(output_line, " sign changes from t = 2 pi to point ");
                mmgr_line_decimal(output_line, ahead.a, 1u);
                mmgr_line_put(output_line, ", N there ");
                mmgr_line_decimal_signed(output_line, ahead.low);
                mmgr_line_put(output_line, ": ");
                mmgr_line_put(output_line, meets ? "they meet" : "they do not meet");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            else
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  seam ");
                mmgr_line_decimal(output_line, first_cell + at, 1u);
                mmgr_line_put(output_line, " to ");
                mmgr_line_decimal(output_line, first_cell + at + 1u, 1u);
                mmgr_line_put(output_line, ": ");
                mmgr_line_decimal_signed(output_line, across);
                mmgr_line_put(output_line, " sign changes from point ");
                mmgr_line_decimal(output_line, got.e, 1u);
                mmgr_line_put(output_line, " to point ");
                mmgr_line_decimal(output_line, ahead.a, 1u);
                mmgr_line_put(output_line, ", N from ");
                mmgr_line_decimal_signed(output_line, got.high);
                mmgr_line_put(output_line, " to ");
                mmgr_line_decimal_signed(output_line, ahead.low);
                mmgr_line_put(output_line, ": ");
                mmgr_line_put(output_line, meets ? "they meet" : "they do not meet");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            closed = closed && meets;
            total += across;
        }
    }
    if (ok)
    {
        const long long low = cells[0].em ? 0 : cells[0].low;
        const long long high = cells[cell_count - 1u].high;
        closed = closed && (total == high - low);
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  cells ");
            mmgr_line_decimal(output_line, first_cell, 1u);
            mmgr_line_put(output_line, " to ");
            mmgr_line_decimal(output_line, last_cell, 1u);
            mmgr_line_put(output_line, ", ");
            mmgr_line_decimal(output_line, refined, 1u);
            mmgr_line_put(output_line, " runs again on a finer lattice: ");
            mmgr_line_decimal_signed(output_line, total);
            mmgr_line_put(output_line, " sign changes from N = ");
            mmgr_line_decimal_signed(output_line, low);
            mmgr_line_put(output_line, cells[0].em ? " at t = 2 pi" : "");
            mmgr_line_put(output_line, " to N = ");
            mmgr_line_decimal_signed(output_line, high);
            mmgr_line_put(output_line, ": ");
            mmgr_line_put(output_line,
                          closed ? "every zero between is on the line and simple" : "the count does not close");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    sim_check(&job, ok && closed, "every cell closes, every seam meets, and the sign changes number N's rise");
    scaled_table_released(&constants.logs);
    scaled_released(constants.k_low);
    scaled_released(constants.gammas);
    scaled_released(held);
    scaled_released(cells);
    scaled_released(rounds);
    return sim_close(&job, "exact_zeta_scaled");
}

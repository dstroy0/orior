// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: EXP-x-028
//
// The automata of the method of Turing over one cell of the Riemann-Siegel formula. They are programs of the record
// machine on the device, one job on the tessera daemon of the device. The machine one level up,
// exact_zeta/exact_zeta_turing.c, runs a cell at a time and joins the cells.
//
//   Usage:  exact_zeta_turing <input> <output>
//           exact_zeta_turing serve
//
// With `serve`, the program reads two lines a run from its input: the input path of the run, and its output path. It
// answers each with the line "done" and the code of the run, once it writes the output.
// The program imprints, positions and loads each program onto the device once for the process. It keys each under its
// steps, fields, members and outputs. Each later stage whose program matches runs on the loaded one.
//
// Point j of cell nu is at `t = 2 pi s`, with `s = x^2 = S / 2^p` and `S = nu^2 2^p + j (2 nu + 1)`, for j below
// `P = 2^p`. The lattice is even in t, and in theta to within 1 / nu across the cell.
// Each value is an integer at the scale 2^62. A step that takes a product back to that scale divides by 2^31 twice,
// toward zero, with an error below one unit. The machine enforces the bound on the error of each value, from the own
// steps of the program.
//
// The logarithm folds: `ln(V / 2^b) = f ln 2 + 2 artanh((V - 2^(b + f)) / (V + 2^(b + f)))`. 2^f is the product over i
// of `1 + [V > 2^(b + i)]`. The argument of artanh lies in [0, 1/3].
// w^(-1/2) is the rule of Newton, `y (3 - w y^2) / 2`, from 2^(-g - 1), where 2^g is the product over i of
// `1 + [w > 4^i]`. It starts within a factor 2 of the root and below it. Each lane works out its own.
//
// The pole stage, one lane a k <= nu: ln k and k^(-1/2). For the multiple evaluation, it also gives the place, weight
// and charge of each pole.
//
// The point stage, one lane a point:
//   - `theta / pi = s ln s - s - 1/8 + 1 / (96 pi^2 s) + 7 / (46080 pi^4 s^3) + 31 / (2580480 pi^6 s^5)`.
//   - `x = s s^(-1/2)`.
//   - each C_n(z), with `z = 1 - 2 (x - nu)`, by the rule of Horner over its Taylor coefficients.
//   - x^(-1/2).
//   - `R = (-1)^(nu - 1) x^(-1/2)` times the sum over n below the curve count of `C_n(z) x^(-n)`, by the rule of Horner
//     in 1 / x.
//
// The pair stage, one lane a pair (j, k), lane `(j - start) nu + k - 1`. It reads the record of its pole and the record
// of its point through the index:
//   - the phase over pi, `theta / pi - 2 s ln k`, taken modulo 2 into [-1, 1) by a wrap, which leaves `cos(pi Q)` as
//     it is.
//   - `cos(pi s)` by the rule of Horner in s^2 over `(-1)^k pi^(2k) / (2k)!`.
//   - the term `k^(-1/2) cos(pi s)`.
//
// It runs in pieces of points from `start` up. The sum over the nu lanes of each point is the half of the main sum.
//
// The verdict stage, one lane a point, reads the sums, the point records and the shared record as its three members:
//   - `Z = 2 sum + R`, and its sign where |Z| exceeds the bound, else 0.
//   - theta / pi less and more its bound, and each times the step of S, 2 nu + 1. That step is the same at each point,
//     and from the last point of the cell to point 0 of the next cell.
//   - `w = exp(i theta) F`. Its real part is the half of the main sum. Its imaginary part is that of the multiple
//     evaluation, and 0 by pairs.
//
// The count stage, one lane a point q, reads the verdict records at q, q - 1 and q - 2 as its three members. A zero
// ends at q where the sign of q has a certificate. The last certified sign before it, one or two points back, must be
// the other sign.
// It gives that, S at q and at the other end of the zero, and a mark where q follows two uncertified points.
//
// Over the first certified point F of the cell, the device sums:
//   - the less-steps over [0, F) and [F, P), and the more-steps over [1, F] and (F, P).
//   - the zeros and their S at each end, over [0, F] and (F, P).
//   - the marks over (F, P).
//
// The half of the main sum comes from the pair stage, or from the multiple evaluation below, or from both. That is the
// method word 0, 1 or 2. It can also come from the pair stage at listed points, 4. With both, the verdict is that of
// the multiple evaluation, and the code writes the max difference of the two Z.
//
// Method 3 is Euler-Maclaurin, which is valid at each t: `zeta = sum over n < N of n^(-s) + N^(-s) C`.
//   - the pole stage takes k <= N, and the pair stage the N - 1 terms of each point.
//   - the Euler-Maclaurin stage gives C, and the term `Re(exp(i theta) N^(-s) C)`.
//   - the verdict takes `Z = sum + that term`, with no double, and the machine gives its bound.
//
// Method 4 is the listed points: the pairs at the points j of the lattice of 2^p that the input lists. There are as
// many as its points word. They take the place of each point of the cell.
// The point stage reads j from the list, and gives S last. The pair and verdict stages read S from it, and the count
// runs over the points in the order of the list. It certifies the signs at those points alone, for the steps of a
// coarser run that can hide a pair.
//
// The multiple evaluation runs each of its programs many times a cell. The host checks the first run of a stage over
// `checked` lanes, and each later run over its first lane.
// A check copies back only the records that its lanes read. It runs in parts of 8 lanes or more on host threads,
// beside the next runs of the device, at max half the cores at once. Each check settles before the code writes the
// output.
//
// The input, little-endian 64-bit words:
//   - points (2^p), checked, nu, p, L, K, J, Newton steps, piece, method, the order of the expansions, beta, E and R.
//   - for method 3, N and M of Euler-Maclaurin, else 0 and 0.
//   - the listing word:
//       - 1 to list each point.
//       - 2 to list each point with Z' and the flag of each step, by the multiple evaluation or at the listed points.
//       - 3 to list each point with theta / pi less and more its bound.
//       - else 0.
//   - the curve count C.
//   - the constants. Each is a 64-bit word count w, w 32-bit limbs of its magnitude least significant first, and a
//     64-bit sign word.
//
// The constants, each at 2^62, in order:
//   - ln 2, and the J coefficients of each of C_0 to C_(C - 1) in turn.
//   - the L constants 1 / (2k + 1) of artanh, and the K constants of cos.
//   - 1 / (96 pi^2), 7 / (46080 pi^4) and 31 / (2580480 pi^6).
//   - the bound on Z, the bound on theta / pi, and pi.
//   - the E constants 1 / (n + 1)! of E1, and the R constants of S.
//   - for method 3, the M - 1 ratios r_k for k from 2 to M.
//   - with the listing word 2, h / 3 and the margin.
//   - for method 4, the listed points j, one 64-bit word each.
//
// The output is lines "key value" and "key value value ...", with values in signed hexadecimal:
//   - the cell, its first and last certified points, and point 0. Each has its sign, S, and theta / pi less and more
//     its bound.
//   - the sums. With the listing word 2, the steps past F that are clean, and those flagged.
//   - Z at two points for the positive control.
//   - the checks of the host of each stage and sum, each 1 where they equal the word of the device word for word.
//   - the steps of each program.
//   - with both methods, the max difference of the two Z, and the point where it falls.
//   - where the input asks, the sign, S, Z and w of each point. With the twist, the shift and the
//     `exp(i theta) F' / 2^shift` of each point. With the listing word 2, the flag of the step that ends at the point.
//     With the listing word 3, theta / pi less and more its bound.
//
// The twist: the pole stage again, with a and each charge times `-i ln k / 2^shift`, and 2^shift at least ln nu. The
// multiple evaluation over those poles gives `F' / 2^shift` at each point, with `F' = dF/dt`.
//
// The poles and the weighted poles are at the same places, and run as two sets of one evaluation, one run a stage over
// both. The near field has one a set, and its lanes find their points from their own numbers.
// The twist stage turns it by exp(i theta) beside w. `(exp(i theta) F') / w = F'/F`: the twist `(arg F)'` is its
// imaginary part, and the swell `(ln |F|)'` its real part. It places no point and certifies no sign.
//
// The slope stage gives Z' at each point, the slope of the main sum. That comes from the twist, or at the listed
// points from the sums of the pairs of `k^(-1/2) sin(phi)` and `k^(-1/2) ln k sin(phi)`, with `theta' = ln s / 2`.
//
// The margin stage, one lane a step, bounds the cubic through Z and Z' at the ends of the step. The bound is the hull
// of its four Bezier points.
// It calls the step clean where all four carry the certified sign of the ends past the margin. The margin is the bound
// of the machine on the distance of the cubic from Z over the step.
// A clean step holds no zero. The code flags a step where it is not clean, and its ends do not carry certified signs
// that change.

#include "platform/platform.h"
#include "../../src/cu/engine/analysis/cycle/cycle.h"
#include "../../src/cu/engine/analysis/key_schedule/key_schedule.h"
#include "../../src/cu/engine/analysis/keymath/keymath.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_ticket_ring.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "sim.h"
#include "verba_scribo/verba_linea.h"

#include "platform/platform_device.h"
// the seconds that the run spends on the imprint, layout and load of programs. Then the seconds on the checks of the
// host with the copies back that they read. Each is a sum over each stage
static double turing_load_seconds = 0.0;
static double turing_check_seconds = 0.0;
// of the load, the seconds of the imprint of keymath and of the layout of the scheduler, and the rest the load of the
// device
static double turing_imprint_seconds = 0.0;
static double turing_layout_seconds = 0.0;

static double turing_now(void)
{
    return (double)platform_clock_ns() / 1.0e9;
}

// the scale of each stored value, 2^62, and the half of it that one division takes
#define TURING_SCALE_BITS 62u
#define TURING_HALF_BITS 31u
// the code sets the widths below from the input before it builds any program. Each is at least its floor, and as
// wide as the input asks. The code turns no input away for its size.
//
// A width reached is the signal for the engine to fold the arithmetic, or schedule the run again. That happens at the
// layout and the allocation of the device, and never here.
// The values nu and each k and x are below 2^turing_nu_bits, and s below 2^(2 turing_nu_bits). The lanes of a pair run
// below 2^turing_lane_bits
#define TURING_NU_FLOOR 16u
#define TURING_LANE_FLOOR 24u
static unsigned int turing_nu_bits = TURING_NU_FLOOR;
static unsigned int turing_lane_bits = TURING_LANE_FLOOR;
// a quotient keeps the width of its dividend at imprint. The wrap to turing_scaled_bits gives it the width of its
// value. Each value taken back is below 2^(turing_scaled_bits - 1) in size, by the bounds that
// exact_zeta/exact_zeta_turing.c verifies. A value inside the range of the wrap passes it unchanged.
// The code sets the width from the input before it builds any program: 80 bits, or wider where the 1 / D of the
// multiple evaluation needs it. That is at its top level `l = p - beta`, with `|1 / D| <= 2^l / (6 pi) < 2^(l - 4)`,
// stored at the scale in 63 + l - 4 bits, which 60 + l covers
#define TURING_SCALED_FLOOR 80u
static unsigned int turing_scaled_bits = TURING_SCALED_FLOOR;
// every coefficient of an expansion, and every value the transform carries, wrapped to one width, which positions every
// expansion record out alike
#define TURING_EXP_BITS 72u
// the verdict records positioned before the first, read as uncertified points by the count stage
#define TURING_PADS 2u
// the width of S, nu^2 2^p + j (2 nu + 1), below (nu + 1)^2 2^p, with two bits more
#define TURING_S_FLOOR 58u
static unsigned int turing_s_bits = TURING_S_FLOOR;
// the lanes of an indexed run of the multiple evaluation: below 8 P. They are also below the count of the leaves and
// of the near field, each at max `((2 nu + 1) turing_nu_bits + 9 W) nu`
#define TURING_OS_LANE_FLOOR 26u
static unsigned int turing_os_lane_bits = TURING_OS_LANE_FLOOR;

// the bits of v, 0 for 0
static unsigned int turing_bits_of(unsigned long long v)
{
    unsigned int bits = 0u;
    while (v != 0ULL)
    {
        bits += 1u;
        v >>= 1u;
    }
    return bits;
}
// an array that a stage keeps live across its steps, each value below 2 in size, wrapped to two limbs a register. The
// register file stores the array beside the steps that read it
#define TURING_LIVE_BITS 64u

// the bytes of the text of a check at max
#define TURING_CHECK_BYTES 128u

// the parts of the device's memory that a run takes at max, each freed at the run's end
#define TURING_OWNED_MAX 4096u

// the parts of the device's memory that a run owns, `count` of them
typedef struct
{
    unsigned int *device[TURING_OWNED_MAX];
    unsigned int count;
} TuringOwned;

// The limbs of one value of a record at max. The bound is the record's own, and four more for the sign and the carries
// of a sum
#define TURING_VALUE_LIMBS (ENGINE_RECORD_LIMBS_MAX + 4u)

// one value of a record, sign-extended, `count` limbs of it
typedef struct
{
    unsigned int limbs[TURING_VALUE_LIMBS];
    unsigned int count;
} TuringValue;

// `count` words in a cell of the temporary tier, or no cell where `count` is 0. Its owner gives the cell back
typedef struct
{
    unsigned int *at;
    unsigned long long count;
} TuringWords;

// `count` lane numbers in a cell of the temporary tier, or no cell where `count` is 0. Its owner gives the cell back
typedef struct
{
    unsigned long long *at;
    unsigned long long count;
} TuringLanes;

// `count` signed values in a cell of the temporary tier, or no cell where `count` is 0. Its owner gives the cell back
typedef struct
{
    long long *at;
    unsigned long long count;
} TuringSigned;

// the bytes of a line of the input of serve at max, its terminator with it. A path and the name of the job take as many
#define TURING_LINE_BYTES 4096u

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
} TuringProgram;

struct TuringConstantTag;

// A stage. Its outputs, its parameter fields and its constant fields are in cells of the persistent tier. The second
// build fills them, as it fills the program's steps, and turing_release gives them back
typedef struct
{
    const char *name;
    TuringProgram program;
    unsigned int *outputs;
    unsigned int output_count;
    unsigned int output_room;
    // the shared record, `shared_count` words in a cell of the temporary tier that the stage owns
    unsigned int *shared;
    unsigned long long shared_count;
    unsigned int members;
    unsigned int in_limbs[ENGINE_RECORD_MEMBERS_MAX];
    EngineRecordKey key;
    EngineRecordLayout layout;
    CycleRecord *record;
    // the shared fields of the run's parameters, in the order the build positions them, filled before each run
    unsigned int *params;
    unsigned int param_count;
    unsigned int param_room;
    // the shared fields still to fill, each with its constant, which the job holds past the stage [BORROWS]
    unsigned int *put_field;
    const struct TuringConstantTag **put_constant;
    unsigned int put_count;
    unsigned int put_room;
    // a shared field TURING_EXP_BITS wide that holds 0, added to each expansion value before its wrap. A field is as
    // wide as its place. That gives the outputs of each expansion one width, whatever bound the imprint finds
    int anchored;
    unsigned int anchor_field;
    unsigned int anchor_member;
    // the sweeps of the stage so far. The first has its check over `checked` lanes, and each later one over its first
    // lane
    unsigned int swept;
    // 1 where its key, layout and device record are the process's, cached for every stage whose program matches
    int cached;
} TuringStage;

// a program imprinted, arranged and loaded once for the process, under its steps, fields, members and outputs. Those
// are all that the imprint and the layout read. Its content, `content_bytes` of them, is in a cell of the persistent
// tier, which the process holds to its end
typedef struct
{
    unsigned char *content;
    unsigned long long content_bytes;
    EngineRecordKey key;
    EngineRecordLayout layout;
    CycleRecord *record;
} TuringLoaded;

// The programs the process holds at max. A program past them stops the process with the count
#define TURING_PROGRAMS_MAX 4096u

// The programs the process holds, `turing_loaded_count` of them, in the order of their loads. `turing_loaded_order`
// holds their places in the order of their content, which a search reads by halves. A load puts its place last, and
// memor.sort orders the places again
static TuringLoaded turing_loaded[TURING_PROGRAMS_MAX];
static unsigned int turing_loaded_order[TURING_PROGRAMS_MAX];
static unsigned int turing_loaded_scratch[TURING_PROGRAMS_MAX];
static unsigned int turing_loaded_count = 0u;
// the programs a run loads onto the device, and those it finds loaded
static unsigned int turing_loads = 0u;
static unsigned int turing_reuses = 0u;

// a constant of the input: its magnitude's `limbs` limbs, least significant first, in the input's cell [BORROWS], its
// sign, and its signed width
typedef struct TuringConstantTag
{
    const unsigned int *magnitude;
    unsigned int limbs;
    long long sign;
    unsigned int bits;
} TuringConstant;

// the input of a job, `count` bytes in one cell of the temporary tier, and the cursor of its reads. The job takes the
// cell and gives it back
typedef struct
{
    const unsigned char *bytes;
    unsigned long long count;
    unsigned long long at;
} TuringInput;

typedef struct
{
    unsigned int re;
    unsigned int im;
} TuringComplex;

// a run of fields one after another: the first field and the count. Field `first + k` is the run's field k
typedef struct
{
    unsigned int first;
    unsigned int count;
} TuringFieldRun;

// constants one after another in the job's cell of constants: the first and the count [BORROWS]
typedef struct
{
    const TuringConstant *at;
    unsigned int count;
} TuringConstants;

// the shared fields of the logarithm, by number
typedef struct
{
    unsigned int ln2;
    TuringFieldRun artanh;
} TuringLogFields;

static unsigned int turing_step(TuringProgram *program, EngineRecordOperation operation, unsigned int left,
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

static unsigned int turing_op(TuringProgram *program, EngineRecordOperation operation, unsigned int left,
                              unsigned int right)
{
    return turing_step(program, operation, left, right, 0u);
}

static unsigned int turing_constant(TuringProgram *program, unsigned long long value)
{
    return turing_step(program, ENGINE_RECORD_CONSTANT, (unsigned int)(value & 0xFFFFFFFFULL),
                       (unsigned int)(value >> 32u), 0u);
}

// 2^bits, as one constant below 2^64, and past that as a product of such constants
static unsigned int turing_power(TuringProgram *program, unsigned int bits)
{
    if (bits < 64u)
    {
        return turing_constant(program, 1ULL << bits);
    }
    return turing_op(program, ENGINE_RECORD_PRODUCT, turing_constant(program, 1ULL << 63u),
                     turing_power(program, bits - 63u));
}

// a field at a given place in another member's records
static unsigned int turing_member_field(TuringProgram *program, unsigned int bits, unsigned int offset)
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

// a field positioned at the shared record's next bit
static unsigned int turing_field(TuringProgram *program, unsigned int bits)
{
    const unsigned int field = turing_member_field(program, bits, program->shared_bits);
    program->shared_bits += bits;
    return field;
}

static unsigned int turing_read(TuringProgram *program, unsigned int field, unsigned int member)
{
    return turing_step(program, ENGINE_RECORD_FIELD_SIGNED, field, 0u, member);
}

// a product taken back to the scale: divided by 2^31 twice, toward zero, one division by 2^62, then wrapped to the
// width its value has
static unsigned int turing_scaled(TuringProgram *program, unsigned int left, unsigned int right)
{
    const unsigned int product = turing_op(program, ENGINE_RECORD_PRODUCT, left, right);
    const unsigned int half =
        turing_op(program, ENGINE_RECORD_QUOTIENT, product, turing_constant(program, 1ULL << TURING_HALF_BITS));
    const unsigned int whole =
        turing_op(program, ENGINE_RECORD_QUOTIENT, half, turing_constant(program, 1ULL << TURING_HALF_BITS));
    return turing_op(program, ENGINE_RECORD_WRAP, whole, turing_scaled_bits);
}

// the lane, below 2^bits, and the and with 2^bits - 1 gives its register that width
static unsigned int turing_lane(TuringProgram *program, unsigned int bits)
{
    const unsigned int counted = turing_step(program, ENGINE_RECORD_LANE, 0u, 0u, 0u);
    return turing_op(program, ENGINE_RECORD_AND, counted, turing_constant(program, (1ULL << bits) - 1ULL));
}

// [a > b], 0 or 1: (c + |c|) / 2 with c = COMPARE(a, b)
static unsigned int turing_above(TuringProgram *program, unsigned int a, unsigned int b)
{
    const unsigned int c = turing_op(program, ENGINE_RECORD_COMPARE, a, b);
    return turing_op(program, ENGINE_RECORD_EXACT_QUOTIENT,
                     turing_op(program, ENGINE_RECORD_SUM, c, turing_op(program, ENGINE_RECORD_ABSOLUTE, c, 0u)),
                     turing_constant(program, 2ULL));
}

// 1 where a equals b, else 0: 1 - |COMPARE(a, b)|
static unsigned int turing_equal(TuringProgram *program, unsigned int a, unsigned int b)
{
    const unsigned int c = turing_op(program, ENGINE_RECORD_COMPARE, a, b);
    return turing_op(program, ENGINE_RECORD_DIFFERENCE, turing_constant(program, 1ULL),
                     turing_op(program, ENGINE_RECORD_ABSOLUTE, c, 0u));
}

static unsigned int turing_negate(TuringProgram *program, unsigned int value)
{
    return turing_op(program, ENGINE_RECORD_DIFFERENCE, turing_constant(program, 0ULL), value);
}

static unsigned int turing_wrap(TuringProgram *program, unsigned int value, unsigned int bits)
{
    return turing_op(program, ENGINE_RECORD_WRAP, value, bits);
}

// an output of the stage, the step that gives it
static void turing_output_added(TuringStage *stage, unsigned int step)
{
    if (stage->outputs != EMBED_NULL)
    {
        if (stage->output_count >= stage->output_room)
        {
            stage->program.full = 1;
            return;
        }
        stage->outputs[stage->output_count] = step;
    }
    stage->output_count += 1u;
}

// the outputs of the stage set to the `count` steps at `listed`, in place of any before them
static void turing_outputs_set(TuringStage *stage, const unsigned int *listed, unsigned int count)
{
    stage->output_count = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        turing_output_added(stage, listed[at]);
    }
}

// a shared field that holds a constant, filled when the stage seals. The job holds the constant past the seal
static unsigned int turing_const_field(TuringStage *stage, const TuringConstant &constant)
{
    const unsigned int field = turing_field(&stage->program, constant.bits);
    if (stage->put_field != EMBED_NULL)
    {
        if (stage->put_count >= stage->put_room)
        {
            stage->program.full = 1;
            return field;
        }
        stage->put_field[stage->put_count] = field;
        stage->put_constant[stage->put_count] = &constant;
    }
    stage->put_count += 1u;
    return field;
}

// a parameter field `bits` wide, signed, set before each run
static unsigned int turing_param_field(TuringStage *stage, unsigned int bits)
{
    const unsigned int field = turing_field(&stage->program, bits);
    if (stage->params != EMBED_NULL)
    {
        if (stage->param_count >= stage->param_room)
        {
            stage->program.full = 1;
            return field;
        }
        stage->params[stage->param_count] = field;
    }
    stage->param_count += 1u;
    return field;
}

// a cell of `count` elements of `size` bytes, cleared, on the temporary tier where `ephemeral` is 1. EMBED_NULL where
// the pool cannot meet it
static void *turing_cleared(unsigned long long count, unsigned long long size, int ephemeral)
{
    return platform_cell_cleared((count != 0ULL) ? count : 1ULL, size, platform_place_g_program_owner, ephemeral);
}

// a cell given back, where there is one
static void turing_released(void *cell)
{
    if (cell != EMBED_NULL)
    {
        platform_cell_released(cell, platform_place_g_program_owner);
    }
}

// `count` words, cleared, in a cell of the temporary tier. A pool that cannot meet them stops the process
static TuringWords turing_words_taken(unsigned long long count)
{
    TuringWords words = {EMBED_NULL, count};
    if (count != 0ULL)
    {
        words.at = (unsigned int *)turing_cleared(count, EMBED_SIZEOF(unsigned int), 1);
        if (words.at == EMBED_NULL)
        {
            {
                char error_text[512];
                VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
                mmgr_line_put(&error_line, "  exact_zeta_turing: the pool cannot meet ");
                mmgr_line_decimal(&error_line, (embed_u64)(count), 1u);
                mmgr_line_put(&error_line, " words\n");
                platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
            }
            platform_process_ended(1);
        }
    }
    return words;
}

static void turing_words_released(TuringWords *words)
{
    turing_released(words->at);
    words->at = EMBED_NULL;
    words->count = 0ULL;
}

// `count` lane numbers, cleared, in a cell of the temporary tier. A pool that cannot meet them stops the process
static TuringLanes turing_lanes_taken(unsigned long long count)
{
    TuringLanes lanes = {EMBED_NULL, count};
    if (count != 0ULL)
    {
        lanes.at = (unsigned long long *)turing_cleared(count, EMBED_SIZEOF(unsigned long long), 1);
        if (lanes.at == EMBED_NULL)
        {
            {
                char error_text[512];
                VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
                mmgr_line_put(&error_line, "  exact_zeta_turing: the pool cannot meet ");
                mmgr_line_decimal(&error_line, (embed_u64)(count), 1u);
                mmgr_line_put(&error_line, " lane numbers\n");
                platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
            }
            platform_process_ended(1);
        }
    }
    return lanes;
}

static void turing_lanes_released(TuringLanes *lanes)
{
    turing_released(lanes->at);
    lanes->at = EMBED_NULL;
    lanes->count = 0ULL;
}

// `count` signed values, each `value`, in a cell of the temporary tier. A pool that cannot meet them stops the process
static TuringSigned turing_signed_taken(unsigned long long count, long long value)
{
    TuringSigned values = {EMBED_NULL, count};
    if (count != 0ULL)
    {
        values.at = (long long *)turing_cleared(count, EMBED_SIZEOF(long long), 1);
        if (values.at == EMBED_NULL)
        {
            {
                char error_text[512];
                VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
                mmgr_line_put(&error_line, "  exact_zeta_turing: the pool cannot meet ");
                mmgr_line_decimal(&error_line, (embed_u64)(count), 1u);
                mmgr_line_put(&error_line, " signed values\n");
                platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
            }
            platform_process_ended(1);
        }
    }
    for (unsigned long long at = 0ULL; (value != 0) && (at < count); at += 1ULL)
    {
        values.at[at] = value;
    }
    return values;
}

static void turing_signed_released(TuringSigned *values)
{
    turing_released(values->at);
    values->at = EMBED_NULL;
    values->count = 0ULL;
}

// The stage's shared record a cell of `count` words of the temporary tier, cleared, in place of the one before. A pool
// that cannot meet it stops the process
static void turing_shared_taken(TuringStage *stage, unsigned long long count)
{
    turing_released(stage->shared);
    stage->shared = (unsigned int *)turing_cleared(count, EMBED_SIZEOF(unsigned int), 1);
    stage->shared_count = count;
    if (stage->shared == EMBED_NULL)
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "  exact_zeta_turing: the pool cannot meet the shared record of the ");
            mmgr_line_put(&error_line, stage->name);
            mmgr_line_put(&error_line, " stage\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        platform_process_ended(1);
    }
}

// a check whose text is `front`, the stage's name and `back`, in a line of a fixed bound
static void turing_check(SimResults *job, int passed, const char *front, const char *name, const char *back)
{
    char text[TURING_CHECK_BYTES];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, front);
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, back);
    sim_check(job, passed, text);
}

// the program of a stage, its outputs, its parameters and its constant fields given back, and each at rest
static void turing_program_released(TuringStage *stage)
{
    TuringProgram *const program = &stage->program;
    turing_released(program->steps);
    turing_released(program->field_bits);
    turing_released(program->field_offset);
    turing_released(stage->outputs);
    turing_released(stage->params);
    turing_released(stage->put_field);
    turing_released((void *)stage->put_constant);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = program, .bytes = EMBED_SIZEOF(*program), .val = 0);
    stage->outputs = EMBED_NULL;
    stage->output_count = 0u;
    stage->output_room = 0u;
    stage->params = EMBED_NULL;
    stage->param_count = 0u;
    stage->param_room = 0u;
    stage->put_field = EMBED_NULL;
    stage->put_constant = EMBED_NULL;
    stage->put_count = 0u;
    stage->put_room = 0u;
    // the anchor is a field of the program. Each build sets it again
    stage->anchored = 0;
}

// A stage's program built by `build`, twice. The first build counts the steps, the fields, the outputs, the
// parameters and the constant fields. This call takes the cells at those counts on the persistent tier, and the second
// build fills them. The result is 1 where the second build fits the counts of the first. The cells live with the stage
// to turing_release
template <typename Build> static int turing_built(TuringStage *stage, Build build)
{
    TuringProgram *const program = &stage->program;
    turing_program_released(stage);
    build();
    program->room = program->count;
    program->field_room = program->field_count;
    stage->output_room = stage->output_count;
    stage->param_room = stage->param_count;
    stage->put_room = stage->put_count;
    program->steps = (EngineRecordStep *)turing_cleared(program->room, EMBED_SIZEOF(EngineRecordStep), 0);
    program->field_bits = (unsigned int *)turing_cleared(program->field_room, EMBED_SIZEOF(unsigned int), 0);
    program->field_offset = (unsigned int *)turing_cleared(program->field_room, EMBED_SIZEOF(unsigned int), 0);
    stage->outputs = (unsigned int *)turing_cleared(stage->output_room, EMBED_SIZEOF(unsigned int), 0);
    stage->params = (unsigned int *)turing_cleared(stage->param_room, EMBED_SIZEOF(unsigned int), 0);
    stage->put_field = (unsigned int *)turing_cleared(stage->put_room, EMBED_SIZEOF(unsigned int), 0);
    stage->put_constant =
        (const struct TuringConstantTag **)turing_cleared(stage->put_room, EMBED_SIZEOF(const TuringConstant *), 0);
    const int taken = (program->steps != EMBED_NULL) && (program->field_bits != EMBED_NULL) &&
                      (program->field_offset != EMBED_NULL) && (stage->outputs != EMBED_NULL) &&
                      (stage->params != EMBED_NULL) && (stage->put_field != EMBED_NULL) &&
                      (stage->put_constant != EMBED_NULL);
    program->count = 0u;
    program->field_count = 0u;
    program->shared_bits = 0u;
    stage->output_count = 0u;
    stage->param_count = 0u;
    stage->put_count = 0u;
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

// a field that holds each constant, one after another, and their run
static TuringFieldRun turing_const_fields(TuringStage *stage, TuringConstants constants)
{
    TuringFieldRun fields = {stage->program.field_count, constants.count};
    for (unsigned int k = 0u; k < constants.count; k += 1u)
    {
        (void)turing_const_field(stage, constants.at[k]);
    }
    return fields;
}

// the constants of the multiple evaluation, read from member `member`'s shared record
typedef struct
{
    unsigned int member;
    unsigned int pi;
    TuringFieldRun cosine;
    TuringFieldRun fact;
    TuringFieldRun sinc;
} TuringOsFields;

typedef struct
{
    TuringConstant pi;
    TuringConstants cosine;
    TuringConstants fact;
    TuringConstants sinc;
} TuringOsConstants;

static void turing_os_fields(TuringStage *stage, TuringOsFields *fields, unsigned int member,
                             const TuringOsConstants &os)
{
    fields->member = member;
    fields->pi = turing_const_field(stage, os.pi);
    fields->cosine = turing_const_fields(stage, os.cosine);
    fields->fact = turing_const_fields(stage, os.fact);
    fields->sinc = turing_const_fields(stage, os.sinc);
}

static unsigned int turing_horner(TuringProgram *program, unsigned int u, TuringFieldRun fields, unsigned int member)
{
    unsigned int acc = turing_read(program, fields.first + fields.count - 1u, member);
    for (unsigned int k = fields.count - 1u; k > 0u; k -= 1u)
    {
        acc = turing_op(program, ENGINE_RECORD_SUM, turing_scaled(program, acc, u),
                        turing_read(program, fields.first + k - 1u, member));
    }
    return acc;
}

// cos(pi s) and sin(pi s) for s in [-1, 1) at the scale, sin(pi s) = cos(pi (s - 1/2))
static TuringComplex turing_cis(TuringProgram *program, unsigned int s, const TuringOsFields *fields)
{
    TuringComplex out;
    out.re = turing_horner(program, turing_scaled(program, s, s), fields->cosine, fields->member);
    const unsigned int shifted = turing_wrap(
        program,
        turing_op(program, ENGINE_RECORD_DIFFERENCE, s, turing_constant(program, 1ULL << (TURING_SCALE_BITS - 1u))),
        TURING_SCALE_BITS + 1u);
    out.im = turing_horner(program, turing_scaled(program, shifted, shifted), fields->cosine, fields->member);
    return out;
}

// E1(i x) = (exp(i x) - 1) / (i x), the sum of (i x)^n / (n + 1)!, by Horner's rule in i x
static TuringComplex turing_e1i(TuringProgram *program, unsigned int x, const TuringOsFields *fields)
{
    const unsigned int terms = fields->fact.count;
    TuringComplex acc;
    acc.re = turing_read(program, fields->fact.first + terms - 1u, fields->member);
    acc.im = turing_constant(program, 0ULL);
    for (unsigned int n = terms - 1u; n > 0u; n -= 1u)
    {
        const unsigned int re =
            turing_op(program, ENGINE_RECORD_SUM, turing_negate(program, turing_scaled(program, acc.im, x)),
                      turing_read(program, fields->fact.first + n - 1u, fields->member));
        acc.im = turing_scaled(program, acc.re, x);
        acc.re = re;
    }
    return acc;
}

// S(u) = sin(pi r) / (pi r) at u = r^2, by Horner's rule over (-1)^n pi^(2n) / (2n + 1)!
static unsigned int turing_sinc(TuringProgram *program, unsigned int u, const TuringOsFields *fields)
{
    return turing_horner(program, u, fields->sinc, fields->member);
}

static TuringComplex turing_cmul(TuringProgram *program, TuringComplex a, TuringComplex b)
{
    TuringComplex out;
    out.re = turing_op(program, ENGINE_RECORD_DIFFERENCE, turing_scaled(program, a.re, b.re),
                       turing_scaled(program, a.im, b.im));
    out.im =
        turing_op(program, ENGINE_RECORD_SUM, turing_scaled(program, a.re, b.im), turing_scaled(program, a.im, b.re));
    out.re = turing_wrap(program, out.re, turing_scaled_bits);
    out.im = turing_wrap(program, out.im, turing_scaled_bits);
    return out;
}

static TuringComplex turing_cadd(TuringProgram *program, TuringComplex a, TuringComplex b)
{
    TuringComplex out = {turing_op(program, ENGINE_RECORD_SUM, a.re, b.re),
                         turing_op(program, ENGINE_RECORD_SUM, a.im, b.im)};
    return out;
}

// a times the real r at the scale
static TuringComplex turing_cscale(TuringProgram *program, TuringComplex a, unsigned int r)
{
    TuringComplex out = {turing_scaled(program, a.re, r), turing_scaled(program, a.im, r)};
    return out;
}

// i a
static TuringComplex turing_ctimes_i(TuringProgram *program, TuringComplex a)
{
    TuringComplex out = {turing_negate(program, a.im), a.re};
    return out;
}

static TuringComplex turing_chalf(TuringProgram *program, TuringComplex a)
{
    TuringComplex out = {turing_op(program, ENGINE_RECORD_QUOTIENT, a.re, turing_constant(program, 2ULL)),
                         turing_op(program, ENGINE_RECORD_QUOTIENT, a.im, turing_constant(program, 2ULL))};
    return out;
}

// 1 / a at the scale: conj(a) 2^124 / |a|^2, the norm stored at 2^124 whole, which preserves a small a's relative
// precision
static TuringComplex turing_crecip(TuringProgram *program, TuringComplex a)
{
    const unsigned int norm =
        turing_op(program, ENGINE_RECORD_SUM, turing_op(program, ENGINE_RECORD_PRODUCT, a.re, a.re),
                  turing_op(program, ENGINE_RECORD_PRODUCT, a.im, a.im));
    const unsigned int unit = turing_power(program, 2u * TURING_SCALE_BITS);
    TuringComplex out;
    out.re = turing_wrap(
        program,
        turing_op(program, ENGINE_RECORD_QUOTIENT, turing_op(program, ENGINE_RECORD_PRODUCT, a.re, unit), norm),
        turing_scaled_bits);
    out.im = turing_wrap(program,
                         turing_op(program, ENGINE_RECORD_QUOTIENT,
                                   turing_op(program, ENGINE_RECORD_PRODUCT, turing_negate(program, a.im), unit), norm),
                         turing_scaled_bits);
    return out;
}

static TuringComplex turing_cone(TuringProgram *program)
{
    TuringComplex out = {turing_constant(program, 1ULL << TURING_SCALE_BITS), turing_constant(program, 0ULL)};
    return out;
}

static TuringComplex turing_cwrap(TuringProgram *program, TuringComplex a, unsigned int bits)
{
    TuringComplex out = {turing_wrap(program, a.re, bits), turing_wrap(program, a.im, bits)};
    return out;
}

// ln(V / 2^b) at the scale, for V in [2^b, 2^(b + folds + 1)), folded to f ln 2 + 2 artanh(y) with y in [0, 1/3]
static unsigned int turing_log(TuringProgram *program, unsigned int value, unsigned int b, unsigned int folds,
                               const TuringLogFields *fields)
{
    unsigned int count = turing_constant(program, 0ULL);
    unsigned int power = turing_constant(program, 1ULL);
    for (unsigned int i = 1u; i <= folds; i += 1u)
    {
        const unsigned int past = turing_above(program, value, turing_power(program, b + i));
        count = turing_op(program, ENGINE_RECORD_SUM, count, past);
        power = turing_op(program, ENGINE_RECORD_PRODUCT, power,
                          turing_op(program, ENGINE_RECORD_SUM, turing_constant(program, 1ULL), past));
    }
    // 2^(b + f) lies in [V / 2, V], below 2^(b + folds + 1), and y in [0, 1/3]
    const unsigned int base =
        turing_op(program, ENGINE_RECORD_WRAP,
                  turing_op(program, ENGINE_RECORD_PRODUCT, power, turing_power(program, b)), b + folds + 3u);
    const unsigned int over =
        turing_op(program, ENGINE_RECORD_PRODUCT, turing_op(program, ENGINE_RECORD_DIFFERENCE, value, base),
                  turing_constant(program, 1ULL << TURING_SCALE_BITS));
    const unsigned int y =
        turing_op(program, ENGINE_RECORD_WRAP,
                  turing_op(program, ENGINE_RECORD_QUOTIENT, over, turing_op(program, ENGINE_RECORD_SUM, value, base)),
                  TURING_SCALE_BITS + 1u);
    const unsigned int y2 = turing_scaled(program, y, y);
    const unsigned int terms = fields->artanh.count;
    unsigned int acc = turing_read(program, fields->artanh.first + terms - 1u, 0u);
    for (unsigned int k = terms - 1u; k > 0u; k -= 1u)
    {
        acc = turing_op(program, ENGINE_RECORD_SUM, turing_scaled(program, acc, y2),
                        turing_read(program, fields->artanh.first + k - 1u, 0u));
    }
    const unsigned int half = turing_scaled(program, acc, y);
    const unsigned int twice = turing_op(program, ENGINE_RECORD_SUM, half, half);
    return turing_op(program, ENGINE_RECORD_SUM,
                     turing_op(program, ENGINE_RECORD_PRODUCT, count, turing_read(program, fields->ln2, 0u)), twice);
}

// w^(-1/2) at the scale, w = `times` / 2^`per`, for w in [1, 4^(folds + 1)), by Newton's rule from 2^(-g - 1) below it
static unsigned int turing_root(TuringProgram *program, unsigned int times, unsigned int per, unsigned int folds,
                                unsigned int steps)
{
    unsigned int power = turing_constant(program, 2ULL);
    for (unsigned int i = 1u; i <= folds; i += 1u)
    {
        const unsigned int past = turing_above(program, times, turing_power(program, per + 2u * i));
        power = turing_op(program, ENGINE_RECORD_PRODUCT, power,
                          turing_op(program, ENGINE_RECORD_SUM, turing_constant(program, 1ULL), past));
    }
    unsigned int y = turing_op(program, ENGINE_RECORD_QUOTIENT, turing_constant(program, 1ULL << TURING_SCALE_BITS),
                               turing_op(program, ENGINE_RECORD_WRAP, power, folds + 4u));
    for (unsigned int step = 0u; step < steps; step += 1u)
    {
        const unsigned int squared = turing_scaled(program, y, y);
        unsigned int wy2 = turing_op(program, ENGINE_RECORD_PRODUCT, times, squared);
        if (per != 0u)
        {
            wy2 = turing_op(program, ENGINE_RECORD_QUOTIENT, wy2, turing_power(program, per));
        }
        const unsigned int three =
            turing_op(program, ENGINE_RECORD_DIFFERENCE, turing_constant(program, 3ULL << TURING_SCALE_BITS), wy2);
        y = turing_op(program, ENGINE_RECORD_QUOTIENT, turing_scaled(program, y, three),
                      turing_constant(program, 2ULL));
    }
    return y;
}

static void turing_log_fields(TuringProgram *program, TuringLogFields *fields, const TuringConstant &ln2,
                              TuringConstants artanh)
{
    fields->ln2 = turing_field(program, ln2.bits);
    fields->artanh.first = program->field_count;
    fields->artanh.count = artanh.count;
    for (unsigned int k = 0u; k < artanh.count; k += 1u)
    {
        (void)turing_field(program, artanh.at[k].bits);
    }
}

// the pole stage: shared fields of the logarithm, then, for the multiple evaluation, its constants. With them, it gives
// ln k and k^(-1/2), and also:
//   - `pos = (2 nu + 1) ln k`, where the pole sits among the frequencies h.
//   - `a = k^(-1/2) exp(-2 pi i nu^2 ln k)`.
//   - `q = -a (1 - exp(-2 pi i pos)) exp(2 pi i pos / P) / P`, its charge.
//
// Where `weighted`, a and q are each times `-i ln k / 2^shift`: `d/dt k^(-it) = -i ln k k^(-it)`. The multiple
// evaluation over these poles then gives `F' / 2^shift`. With 2^shift at least ln nu, each charge is at max that of
// F, and each width that holds F holds it
static void turing_pole_build(TuringStage *stage, unsigned int newton, const TuringConstant &ln2,
                              TuringConstants artanh, unsigned int p, const TuringOsConstants *os, int weighted,
                              unsigned int shift)
{
    TuringProgram *const program = &stage->program;
    TuringLogFields fields;
    turing_log_fields(program, &fields, ln2, artanh);
    const unsigned int k = turing_op(program, ENGINE_RECORD_SUM, turing_lane(program, turing_nu_bits + 1u),
                                     turing_constant(program, 1ULL));
    const unsigned int log = turing_log(program, k, 0u, turing_nu_bits, &fields);
    const unsigned int root = turing_root(program, k, 0u, turing_nu_bits / 2u, newton);
    turing_output_added(stage, log);
    turing_output_added(stage, root);
    if (os == EMBED_NULL)
    {
        return;
    }
    TuringOsFields of;
    turing_os_fields(stage, &of, 0u, *os);
    // 2 nu + 1 and 2 nu^2 are the stage's parameters, which leaves one program for every cell at P points
    const unsigned int step_field = turing_param_field(stage, turing_nu_bits + 3u);
    const unsigned int twice_square_field = turing_param_field(stage, 2u * turing_nu_bits + 3u);
    const unsigned int pos = turing_op(program, ENGINE_RECORD_PRODUCT, log, turing_read(program, step_field, 0u));
    const unsigned int alpha = turing_wrap(
        program, turing_op(program, ENGINE_RECORD_PRODUCT, log, turing_read(program, twice_square_field, 0u)),
        TURING_SCALE_BITS + 1u);
    const TuringComplex turn = turing_cis(program, alpha, &of);
    const TuringComplex a = {turing_scaled(program, root, turn.re),
                             turing_negate(program, turing_scaled(program, root, turn.im))};
    const unsigned int whole =
        turing_wrap(program, turing_op(program, ENGINE_RECORD_SUM, pos, pos), TURING_SCALE_BITS + 1u);
    const TuringComplex back = turing_cis(program, whole, &of);
    const TuringComplex less = {
        turing_op(program, ENGINE_RECORD_DIFFERENCE, turing_constant(program, 1ULL << TURING_SCALE_BITS), back.re),
        back.im};
    const TuringComplex c = turing_cmul(program, a, less);
    const TuringComplex omega =
        turing_cis(program, turing_op(program, ENGINE_RECORD_QUOTIENT, pos, turing_power(program, p - 1u)), &of);
    TuringComplex charge = turing_cmul(program, c, omega);
    TuringComplex accumulated = a;
    if (weighted)
    {
        // -i g z = (Im(g z), -Re(g z)), g = ln k / 2^shift
        const unsigned int g = turing_op(program, ENGINE_RECORD_QUOTIENT, log, turing_power(program, shift));
        const TuringComplex ga = turing_cscale(program, a, g);
        const TuringComplex gq = turing_cscale(program, charge, g);
        accumulated.re = ga.im;
        accumulated.im = turing_negate(program, ga.re);
        charge.re = gq.im;
        charge.im = turing_negate(program, gq.re);
    }
    const unsigned int big_p = turing_power(program, p);
    turing_output_added(stage, pos);
    turing_output_added(stage, accumulated.re);
    turing_output_added(stage, accumulated.im);
    turing_output_added(stage, turing_op(program, ENGINE_RECORD_QUOTIENT, turing_negate(program, charge.re), big_p));
    turing_output_added(stage, turing_op(program, ENGINE_RECORD_QUOTIENT, turing_negate(program, charge.im), big_p));
}

// the point stage: shared fields sign, `nu^2 2^p`, `2 nu + 1` and nu. Then those of the logarithm, `1 / (96 pi^2)`,
// and the two constants of theta of s^-3 and s^-5. Then the coefficients of the curves, `curves` runs of
// `gamma.count / curves`, those of C_0 first.
// Where `listed`, the stage reads point j from member 1, a record a point, in place of the lane, and gives S last.
// With the multiple evaluation or where `sloped`, ln s comes after theta / pi, and after cos theta and sin theta where
// the stage gives them
static void turing_point_build(TuringStage *stage, unsigned int p, unsigned int newton, const TuringConstant &ln2,
                               TuringConstants artanh, const TuringConstant &c96, const TuringConstant &c3,
                               const TuringConstant &c5, TuringConstants gamma, unsigned int curves,
                               const TuringOsConstants *os, int listed, int sloped)
{
    TuringProgram *const program = &stage->program;
    const unsigned int sign_field = turing_field(program, 2u);
    const unsigned int floor_field = turing_field(program, turing_s_bits);
    const unsigned int step_field = turing_field(program, turing_nu_bits + 3u);
    const unsigned int nu_field = turing_field(program, turing_nu_bits + 2u);
    TuringLogFields fields;
    turing_log_fields(program, &fields, ln2, artanh);
    const unsigned int c96_field = turing_field(program, c96.bits);
    const unsigned int c3_field = turing_field(program, c3.bits);
    const unsigned int c5_field = turing_field(program, c5.bits);
    // gamma k takes the field k places after that of gamma 0
    const unsigned int gamma_field = program->field_count;
    for (unsigned int k = 0u; k < gamma.count; k += 1u)
    {
        (void)turing_field(program, gamma.at[k].bits);
    }
    const unsigned int lane_index =
        listed ? turing_read(program, turing_member_field(program, p + 2u, 0u), 1u) : turing_lane(program, p + 1u);
    const unsigned int big_s =
        turing_op(program, ENGINE_RECORD_SUM, turing_read(program, floor_field, 0u),
                  turing_op(program, ENGINE_RECORD_PRODUCT, lane_index, turing_read(program, step_field, 0u)));

    // theta / pi = S ln(S / 2^p) / 2^p - S / 2^p - 1/8 + 2^p / (96 pi^2 S) + c3 / s^3 + c5 / s^5
    const unsigned int log = turing_log(program, big_s, p, 2u * turing_nu_bits + 1u, &fields);
    const unsigned int leading =
        turing_op(program, ENGINE_RECORD_QUOTIENT, turing_op(program, ENGINE_RECORD_PRODUCT, big_s, log),
                  turing_power(program, p));
    const unsigned int square =
        turing_op(program, ENGINE_RECORD_PRODUCT, big_s, turing_power(program, TURING_SCALE_BITS - p));
    const unsigned int small = turing_op(
        program, ENGINE_RECORD_QUOTIENT,
        turing_op(program, ENGINE_RECORD_PRODUCT, turing_read(program, c96_field, 0u), turing_power(program, p)),
        big_s);
    const unsigned int less = turing_op(program, ENGINE_RECORD_DIFFERENCE, leading, square);
    const unsigned int eighth =
        turing_op(program, ENGINE_RECORD_DIFFERENCE, less, turing_constant(program, 1ULL << (TURING_SCALE_BITS - 3u)));
    const unsigned int reciprocal =
        turing_op(program, ENGINE_RECORD_QUOTIENT, turing_power(program, TURING_SCALE_BITS + p), big_s);
    const unsigned int reciprocal2 = turing_scaled(program, reciprocal, reciprocal);
    const unsigned int odd =
        turing_op(program, ENGINE_RECORD_SUM, turing_scaled(program, turing_read(program, c5_field, 0u), reciprocal2),
                  turing_read(program, c3_field, 0u));
    const unsigned int further = turing_scaled(program, turing_scaled(program, odd, reciprocal2), reciprocal);
    const unsigned int theta =
        turing_op(program, ENGINE_RECORD_SUM, turing_op(program, ENGINE_RECORD_SUM, eighth, small), further);

    // x = S s^(-1/2) / 2^p, below 2^(62 + 16), and z = 1 - 2 (x - nu) in [-1, 1]
    const unsigned int inverse = turing_root(program, big_s, p, turing_nu_bits, newton);
    const unsigned int x =
        turing_op(program, ENGINE_RECORD_QUOTIENT, turing_op(program, ENGINE_RECORD_PRODUCT, big_s, inverse),
                  turing_power(program, p));
    const unsigned int lifted =
        turing_op(program, ENGINE_RECORD_PRODUCT,
                  turing_op(program, ENGINE_RECORD_SUM,
                            turing_op(program, ENGINE_RECORD_SUM, turing_read(program, nu_field, 0u),
                                      turing_read(program, nu_field, 0u)),
                            turing_constant(program, 1ULL)),
                  turing_constant(program, 1ULL << TURING_SCALE_BITS));
    const unsigned int z =
        turing_op(program, ENGINE_RECORD_WRAP,
                  turing_op(program, ENGINE_RECORD_DIFFERENCE, lifted, turing_op(program, ENGINE_RECORD_SUM, x, x)),
                  TURING_SCALE_BITS + 2u);
    // each C_n(z) by Horner's rule over its coefficients, and their sum over x^n by Horner's rule in 1 / x, from C_K
    const unsigned int root = turing_root(program, x, TURING_SCALE_BITS, turing_nu_bits / 2u, newton);
    const unsigned int over_x = turing_scaled(program, root, root);
    const unsigned int per = gamma.count / curves;
    unsigned int total = 0u;
    for (embed_word n = curves; n > 0u; n -= 1u)
    {
        const unsigned int base = (unsigned int)(n - 1u) * per;
        unsigned int acc = turing_read(program, gamma_field + base + per - 1u, 0u);
        for (unsigned int k = per - 1u; k > 0u; k -= 1u)
        {
            acc = turing_op(program, ENGINE_RECORD_SUM, turing_scaled(program, acc, z),
                            turing_read(program, gamma_field + base + k - 1u, 0u));
        }
        total = (n == curves) ? acc : turing_op(program, ENGINE_RECORD_SUM, turing_scaled(program, total, over_x), acc);
    }
    const unsigned int scaled_total = turing_scaled(program, total, root);
    turing_output_added(stage,
                        turing_op(program, ENGINE_RECORD_PRODUCT, scaled_total, turing_read(program, sign_field, 0u)));
    turing_output_added(stage, theta);
    if (os != EMBED_NULL)
    {
        // cos theta and sin theta, for Z = 2 Re(exp(i theta) F) + R
        TuringOsFields of;
        turing_os_fields(stage, &of, 0u, *os);
        const TuringComplex turn = turing_cis(program, turing_wrap(program, theta, TURING_SCALE_BITS + 1u), &of);
        turing_output_added(stage, turn.re);
        turing_output_added(stage, turn.im);
    }
    // ln s, twice theta' to within 1 / (24 t^2), for the slope of Z
    if ((os != EMBED_NULL) || sloped)
    {
        turing_output_added(stage, log);
    }
    if (listed)
    {
        turing_output_added(stage, big_s);
    }
}

// a step's output place in a positioned-out stage
static const DeviceRecordStep *turing_place(const TuringStage *stage, unsigned int output)
{
    return &stage->layout.step_table[stage->outputs[output]];
}

// the pair stage: member 0 the pole records, member 1 the point records, and member 2 the shared record of nu,
// `nu^2 2^p`, `2 nu + 1` and start, then the constants of cos. Where the caller gives `s_place`, the stage reads S from
// the point record. Where `sloped`, it also gives, besides `k^(-1/2) cos(phi)`, the terms of the sums of Z':
// `k^(-1/2) sin(phi)` and `k^(-1/2) ln k sin(phi)`, with `sin(phi) = cos(phi - pi / 2)`
static void turing_pair_build(TuringStage *stage, unsigned int p, const TuringStage *pole, const TuringStage *point,
                              TuringConstants cosine, const DeviceRecordStep *s_place, int sloped)
{
    TuringProgram *const program = &stage->program;
    const DeviceRecordStep *const log_place = turing_place(pole, 0u);
    const DeviceRecordStep *const root_place = turing_place(pole, 1u);
    const DeviceRecordStep *const theta_place = turing_place(point, 1u);
    const unsigned int log_field = turing_member_field(program, log_place->out_bits, log_place->out_offset);
    const unsigned int root_field = turing_member_field(program, root_place->out_bits, root_place->out_offset);
    const unsigned int theta_field = turing_member_field(program, theta_place->out_bits, theta_place->out_offset);
    program->shared_bits = 0u;
    const unsigned int nu_field = turing_field(program, turing_nu_bits + 2u);
    const unsigned int floor_field = turing_field(program, turing_s_bits);
    const unsigned int step_field = turing_field(program, turing_nu_bits + 3u);
    const unsigned int start_field = turing_field(program, turing_lane_bits + 2u);
    // cos's coefficient k takes the field k places after that of coefficient 0
    TuringFieldRun cos_field = {program->field_count, cosine.count};
    for (unsigned int k = 0u; k < cosine.count; k += 1u)
    {
        (void)turing_field(program, cosine.at[k].bits);
    }
    const unsigned int lane_index = turing_lane(program, turing_lane_bits + 1u);
    const unsigned int j =
        turing_op(program, ENGINE_RECORD_SUM,
                  turing_op(program, ENGINE_RECORD_QUOTIENT, lane_index, turing_read(program, nu_field, 2u)),
                  turing_read(program, start_field, 2u));
    const unsigned int big_s =
        (s_place != EMBED_NULL)
            ? turing_read(program, turing_member_field(program, s_place->out_bits, s_place->out_offset), 1u)
            : turing_op(program, ENGINE_RECORD_SUM, turing_read(program, floor_field, 2u),
                        turing_op(program, ENGINE_RECORD_PRODUCT, j, turing_read(program, step_field, 2u)));
    // 2 s ln k = S ln k / 2^(p - 1)
    const unsigned int twice =
        turing_op(program, ENGINE_RECORD_QUOTIENT,
                  turing_op(program, ENGINE_RECORD_PRODUCT, big_s, turing_read(program, log_field, 0u)),
                  turing_power(program, p - 1u));
    const unsigned int q = turing_op(program, ENGINE_RECORD_DIFFERENCE, turing_read(program, theta_field, 1u), twice);
    const unsigned int s = turing_op(program, ENGINE_RECORD_WRAP, q, TURING_SCALE_BITS + 1u);
    const unsigned int u = turing_scaled(program, s, s);
    unsigned int c = turing_read(program, cos_field.first + cos_field.count - 1u, 2u);
    for (unsigned int k = cos_field.count - 1u; k > 0u; k -= 1u)
    {
        c = turing_op(program, ENGINE_RECORD_SUM, turing_scaled(program, c, u),
                      turing_read(program, cos_field.first + k - 1u, 2u));
    }
    turing_output_added(stage, turing_scaled(program, c, turing_read(program, root_field, 0u)));
    if (sloped)
    {
        const unsigned int shifted = turing_wrap(
            program,
            turing_op(program, ENGINE_RECORD_DIFFERENCE, s, turing_constant(program, 1ULL << (TURING_SCALE_BITS - 1u))),
            TURING_SCALE_BITS + 1u);
        const unsigned int v = turing_scaled(program, shifted, shifted);
        unsigned int sine = turing_read(program, cos_field.first + cos_field.count - 1u, 2u);
        for (unsigned int k = cos_field.count - 1u; k > 0u; k -= 1u)
        {
            sine = turing_op(program, ENGINE_RECORD_SUM, turing_scaled(program, sine, v),
                             turing_read(program, cos_field.first + k - 1u, 2u));
        }
        const unsigned int term = turing_scaled(program, sine, turing_read(program, root_field, 0u));
        turing_output_added(stage, term);
        turing_output_added(stage, turing_scaled(program, term, turing_read(program, log_field, 0u)));
    }
    turing_shared_taken(stage, (program->shared_bits + 31u) / 32u);
}

// the Euler-Maclaurin stage, one lane a point. Member 0 is the record of the pole N, and member 1 the point records.
// Member 2 is the shared record of `nu^2 2^p`, `2 nu + 1` and N, then pi, the constants of cos and the M - 1 ratios
// r_k. With `s = 1/2 + i t`:
//   - `zeta = sum over n < N of n^(-s) + N^(-s) C`.
//   - `C = N / (s - 1) + 1/2 + sum over k <= M of tau_k`, with `tau_1 = s / (12 N)`.
//   - `tau_k = tau_(k-1) r_k (s + 2k - 3) (s + 2k - 2) / N^2`.
//   - `r_k = (B_2k / (2k)!) / (B_(2k-2) / (2k - 2)!)`.
//
// It gives `Re(exp(i theta) N^(-s) C) = N^(-1/2) (cos(pi Q) Re C - sin(pi Q) Im C)`, with
// `Q = theta / pi - 2 s ln N`, and theta / pi
static void turing_em_build(TuringStage *stage, unsigned int p, const TuringStage *pole, const TuringStage *point,
                            const TuringOsConstants &os, TuringConstants ratio)
{
    TuringProgram *const program = &stage->program;
    const DeviceRecordStep *const log_place = turing_place(pole, 0u);
    const DeviceRecordStep *const root_place = turing_place(pole, 1u);
    const DeviceRecordStep *const theta_place = turing_place(point, 1u);
    const unsigned int log_field = turing_member_field(program, log_place->out_bits, log_place->out_offset);
    const unsigned int root_field = turing_member_field(program, root_place->out_bits, root_place->out_offset);
    const unsigned int theta_field = turing_member_field(program, theta_place->out_bits, theta_place->out_offset);
    program->shared_bits = 0u;
    const unsigned int floor_field = turing_param_field(stage, turing_s_bits);
    const unsigned int step_field = turing_param_field(stage, turing_nu_bits + 3u);
    const unsigned int heads_field = turing_param_field(stage, turing_nu_bits + 2u);
    TuringOsFields of;
    of.member = 2u;
    of.pi = turing_const_field(stage, os.pi);
    of.cosine = turing_const_fields(stage, os.cosine);
    const TuringFieldRun ratio_field = turing_const_fields(stage, ratio);

    const unsigned int lane_index = turing_lane(program, p + 1u);
    const unsigned int big_s =
        turing_op(program, ENGINE_RECORD_SUM, turing_read(program, floor_field, 2u),
                  turing_op(program, ENGINE_RECORD_PRODUCT, lane_index, turing_read(program, step_field, 2u)));
    // Q = theta / pi - S ln N / 2^(p - 1), taken modulo 2 into [-1, 1), and t = 2 pi S / 2^p
    const unsigned int twice =
        turing_op(program, ENGINE_RECORD_QUOTIENT,
                  turing_op(program, ENGINE_RECORD_PRODUCT, big_s, turing_read(program, log_field, 0u)),
                  turing_power(program, p - 1u));
    const unsigned int q =
        turing_wrap(program, turing_op(program, ENGINE_RECORD_DIFFERENCE, turing_read(program, theta_field, 1u), twice),
                    TURING_SCALE_BITS + 1u);
    const TuringComplex turn = turing_cis(program, q, &of);
    const unsigned int t =
        turing_wrap(program,
                    turing_op(program, ENGINE_RECORD_QUOTIENT,
                              turing_op(program, ENGINE_RECORD_PRODUCT, turing_read(program, of.pi, 2u), big_s),
                              turing_power(program, p - 1u)),
                    turing_scaled_bits);
    const unsigned int heads = turing_read(program, heads_field, 2u);
    const unsigned int half = turing_constant(program, 1ULL << (TURING_SCALE_BITS - 1u));

    // N / (s - 1) + 1/2 + tau_1
    const TuringComplex less = {turing_negate(program, half), t};
    const TuringComplex inverse = turing_crecip(program, less);
    const unsigned int twelve = turing_op(program, ENGINE_RECORD_PRODUCT, turing_constant(program, 12ULL), heads);
    TuringComplex tau = {turing_op(program, ENGINE_RECORD_QUOTIENT, half, twelve),
                         turing_op(program, ENGINE_RECORD_QUOTIENT, t, twelve)};
    TuringComplex c = {
        turing_op(
            program, ENGINE_RECORD_SUM,
            turing_op(program, ENGINE_RECORD_SUM, turing_op(program, ENGINE_RECORD_PRODUCT, inverse.re, heads), half),
            tau.re),
        turing_op(program, ENGINE_RECORD_SUM, turing_op(program, ENGINE_RECORD_PRODUCT, inverse.im, heads), tau.im)};
    c = turing_cwrap(program, c, turing_scaled_bits);
    // tau_k from tau_(k-1): r_k, then 1 / N, s + 2k - 3, 1 / N, s + 2k - 2, which maintains every value below |tau|
    for (unsigned int at = 0u; at < ratio_field.count; at += 1u)
    {
        const unsigned long long low = 2ULL * (at + 2u) - 3ULL;
        TuringComplex a = turing_cscale(program, tau, turing_read(program, ratio_field.first + at, 2u));
        a.re = turing_op(program, ENGINE_RECORD_QUOTIENT, a.re, heads);
        a.im = turing_op(program, ENGINE_RECORD_QUOTIENT, a.im, heads);
        const TuringComplex w = {
            turing_op(program, ENGINE_RECORD_PRODUCT, turing_constant(program, 2ULL * low + 1ULL), half), t};
        a = turing_cmul(program, a, w);
        a.re = turing_op(program, ENGINE_RECORD_QUOTIENT, a.re, heads);
        a.im = turing_op(program, ENGINE_RECORD_QUOTIENT, a.im, heads);
        const TuringComplex v = {
            turing_op(program, ENGINE_RECORD_PRODUCT, turing_constant(program, 2ULL * low + 3ULL), half), t};
        tau = turing_cmul(program, a, v);
        c = turing_cwrap(program, turing_cadd(program, c, tau), turing_scaled_bits);
    }
    const unsigned int rotated = turing_op(program, ENGINE_RECORD_DIFFERENCE, turing_scaled(program, turn.re, c.re),
                                           turing_scaled(program, turn.im, c.im));
    turing_output_added(stage, turing_scaled(program, rotated, turing_read(program, root_field, 0u)));
    turing_output_added(stage, turing_read(program, theta_field, 1u));
}

// THE MULTIPLE EVALUATION
//
// `F_j = sum over k of a_k exp(-2 pi i j pos_k / P)` at each point j is the transform of
// `u_h = sum over k of c_k / (1 - exp(2 pi i (h - pos_k) / P))`, with `c_k = a_k (1 - exp(-2 pi i pos_k))` and h in
// [-P/2, P/2). Then `F_j = sum over h of (u_h / P) exp(-2 pi i j h / P)`.
// With `z = exp(2 pi i h / P)` and `w_k = exp(2 pi i pos_k / P)`, `u_h / P = sum over k of q_k / (z - w_k)`. Here
// `q_k = -c_k w_k / P` are the charges of the poles on the unit circle.
//
// The leaves are runs of `W = 2^beta` frequencies, and the tree over them halves at each level. A box of width V has
// center `sigma = exp(2 pi i c / P)` and radius `rho = pi V / P`.
// Each pole in it has `eta = (w / sigma - 1) / rho` with `|eta| <= 1`, and each point `zeta = (z / sigma - 1) / rho`
// likewise.
//
// The multipole of a box is `M_m = sum over its poles of (q / sigma) eta^m`, with m < N. The local expansion of a box
// is the L_n with `u_h / P = sum of L_n zeta^n` over the poles outside its near field.
// Each is one record of 2N values, the real and imaginary parts, each wrapped to TURING_EXP_BITS.
//
// Between a target box T and a source box S of the same level, `Delta = T - S` and `D = exp(2 pi i Delta V / P) - 1`.
// Then `1 / (z - w) = (1 / (sigma_S D)) sum of binom(m + n, n) (-(1 + D) rho zeta / D)^n (rho eta / D)^m`.
// Both ratios are at max rho / |D|, a third or less where |Delta| >= 3. The terms past N are the error that the machine
// bounds.

// The order of an expansion at max, and the values an expansion holds at max: two of each coefficient. An expansion
// past them stops the process with its bound
#define TURING_ORDER_MAX 128u
#define TURING_EXPANSION_MAX (2u * TURING_ORDER_MAX)

// an expansion record's layout: each value's offset and width, `count` of them
typedef struct
{
    unsigned int offset[TURING_EXPANSION_MAX];
    unsigned int bits[TURING_EXPANSION_MAX];
    unsigned int count;
    unsigned int out_limbs;
} TuringExpansion;

static TuringExpansion turing_expansion_of(const TuringStage *stage)
{
    TuringExpansion layout;
    if (stage->output_count > TURING_EXPANSION_MAX)
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "  exact_zeta_turing: the ");
            mmgr_line_put(&error_line, stage->name);
            mmgr_line_put(&error_line, " expansion holds ");
            mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(stage->output_count), 1u);
            mmgr_line_put(&error_line, " values, past the ");
            mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(TURING_EXPANSION_MAX), 1u);
            mmgr_line_put(&error_line, " it holds at max\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        platform_process_ended(1);
    }
    layout.count = stage->output_count;
    for (unsigned int at = 0u; at < stage->output_count; at += 1u)
    {
        layout.offset[at] = turing_place(stage, at)->out_offset;
        layout.bits[at] = turing_place(stage, at)->out_bits;
    }
    layout.out_limbs = stage->layout.out_limbs;
    return layout;
}

static int turing_same_expansion(const TuringExpansion &a, const TuringExpansion &b)
{
    const int same = (a.count == b.count) && (a.out_limbs == b.out_limbs) &&
                     (EMBED_CALL(memor.cmp, MemoriaCfg, .src = a.offset, .other = b.offset,
                                 .bytes = a.count * EMBED_SIZEOF(unsigned int)) == 0) &&
                     (EMBED_CALL(memor.cmp, MemoriaCfg, .src = a.bits, .other = b.bits,
                                 .bytes = a.count * EMBED_SIZEOF(unsigned int)) == 0);
    if (!same)
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "  layouts differ: ");
            mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(a.count), 1u);
            mmgr_line_put(&error_line, " ");
            mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(b.count), 1u);
            mmgr_line_put(&error_line, " values, ");
            mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(a.out_limbs), 1u);
            mmgr_line_put(&error_line, " ");
            mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(b.out_limbs), 1u);
            mmgr_line_put(&error_line, " limbs\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        for (unsigned int at = 0u; at < a.count && at < b.count; at += 1u)
        {
            if ((a.bits[at] != b.bits[at]) || (a.offset[at] != b.offset[at]))
            {
                {
                    char error_text[512];
                    VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
                    mmgr_line_put(&error_line, "  value ");
                    mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(at), 1u);
                    mmgr_line_put(&error_line, ": ");
                    mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(a.bits[at]), 1u);
                    mmgr_line_put(&error_line, " at ");
                    mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(a.offset[at]), 1u);
                    mmgr_line_put(&error_line, ", ");
                    mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(b.bits[at]), 1u);
                    mmgr_line_put(&error_line, " at ");
                    mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(b.offset[at]), 1u);
                    mmgr_line_put(&error_line, "\n");
                    platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
                }
                break;
            }
        }
    }
    return same;
}

// The fields of an expansion in member `member`, positioned once. The code reads each value at the step that wants it.
// That leaves it out of the register file until then. The fields of value `at` are `first + 2 at`, the real part, and
// the one after it, the imaginary part. `count` is the count of values
typedef struct
{
    unsigned int first;
    unsigned int count;
    unsigned int member;
} TuringExpansionFields;

static TuringExpansionFields turing_expansion_fields(TuringProgram *program, const TuringExpansion &layout,
                                                     unsigned int member)
{
    TuringExpansionFields fields;
    fields.member = member;
    fields.first = program->field_count;
    fields.count = 0u;
    for (unsigned int at = 0u; at + 1u < layout.count; at += 2u)
    {
        (void)turing_member_field(program, layout.bits[at], layout.offset[at]);
        (void)turing_member_field(program, layout.bits[at + 1u], layout.offset[at + 1u]);
        fields.count += 1u;
    }
    return fields;
}

static TuringComplex turing_read_at(TuringProgram *program, const TuringExpansionFields &fields, embed_word at)
{
    // Explicit cast takes the value's place as a field number, below fields.count
    const unsigned int place = fields.first + 2u * (unsigned int)at;
    TuringComplex value = {turing_read(program, place, fields.member), turing_read(program, place + 1u, fields.member)};
    return value;
}

// the stage's anchor, a field of its shared record in member `member`
static void turing_anchor(TuringStage *stage, unsigned int member)
{
    stage->anchor_field = turing_field(&stage->program, TURING_EXP_BITS);
    stage->anchor_member = member;
    stage->anchored = 1;
}

// the stage's next value of an expansion, its two outputs written at the step that makes them
static void turing_put_value(TuringStage *stage, TuringComplex value)
{
    if (stage->anchored)
    {
        TuringProgram *const program = &stage->program;
        value.re = turing_op(program, ENGINE_RECORD_SUM, value.re,
                             turing_read(program, stage->anchor_field, stage->anchor_member));
        value.im = turing_op(program, ENGINE_RECORD_SUM, value.im,
                             turing_read(program, stage->anchor_field, stage->anchor_member));
    }
    const TuringComplex wrapped = turing_cwrap(&stage->program, value, TURING_EXP_BITS);
    turing_output_added(stage, wrapped.re);
    turing_output_added(stage, wrapped.im);
}

// binom(n, k), below 2^63 for the orders the stages run
static unsigned long long turing_binomial(unsigned int n, unsigned int k)
{
    unsigned long long value = 1ULL;
    for (unsigned int i = 1u; i <= k; i += 1u)
    {
        value = value * (n - k + i) / i;
    }
    return value;
}

// the integer c 2^e as a register, one constant where it fits 64 bits and a product of two where it does not
static unsigned int turing_weight(TuringProgram *program, unsigned long long c, unsigned int e)
{
    unsigned int width = 0u;
    while ((width < 64u) && ((c >> width) != 0ULL))
    {
        width += 1u;
    }
    if (width + e < 64u)
    {
        return turing_constant(program, c << e);
    }
    return turing_op(program, ENGINE_RECORD_PRODUCT, turing_constant(program, c), turing_power(program, e));
}

// a + w b for an integer weight w, exact
static TuringComplex turing_cweigh(TuringProgram *program, TuringComplex a, unsigned int w, TuringComplex b)
{
    TuringComplex out = {
        turing_op(program, ENGINE_RECORD_SUM, a.re, turing_op(program, ENGINE_RECORD_PRODUCT, w, b.re)),
        turing_op(program, ENGINE_RECORD_SUM, a.im, turing_op(program, ENGINE_RECORD_PRODUCT, w, b.im))};
    return out;
}

// a / 2^e toward zero, within a unit
static TuringComplex turing_cshift_down(TuringProgram *program, TuringComplex a, unsigned int e)
{
    if (e == 0u)
    {
        return a;
    }
    TuringComplex out = {turing_op(program, ENGINE_RECORD_QUOTIENT, a.re, turing_power(program, e)),
                         turing_op(program, ENGINE_RECORD_QUOTIENT, a.im, turing_power(program, e))};
    return out;
}

// the count stage of the leaves: lane b nu + k - 1 reads pole k through the index and gives [b W > pos_k]. The sum
// over each run of nu is the poles below the leaf boundary b W
static void turing_below_build(TuringStage *stage, unsigned int beta, const TuringStage *pole)
{
    TuringProgram *const program = &stage->program;
    const DeviceRecordStep *const pos_place = turing_place(pole, 2u);
    const unsigned int pos =
        turing_read(program, turing_member_field(program, pos_place->out_bits, pos_place->out_offset), 0u);
    // member 1 the shared record of nu, the stage's parameter
    const unsigned int nu_field = turing_param_field(stage, turing_nu_bits + 2u);
    const unsigned int lane_index = turing_lane(program, turing_os_lane_bits);
    const unsigned int boundary =
        turing_op(program, ENGINE_RECORD_PRODUCT,
                  turing_op(program, ENGINE_RECORD_QUOTIENT, lane_index, turing_read(program, nu_field, 1u)),
                  turing_power(program, beta + TURING_SCALE_BITS));
    turing_output_added(stage, turing_above(program, boundary, pos));
}

// the terms of the leaf multipoles. Lane (leaf, position) reads its pole through the index, and finds its leaf from
// pos. It gives `(q / sigma) eta^m` for each m < N. The sum over the positions of a leaf is its multipole
static void turing_p2m_build(TuringStage *stage, unsigned int p, unsigned int beta, unsigned int order,
                             const TuringStage *pole, const TuringOsConstants &os)
{
    TuringProgram *const program = &stage->program;
    const DeviceRecordStep *const pos_place = turing_place(pole, 2u);
    const DeviceRecordStep *const qre_place = turing_place(pole, 5u);
    const DeviceRecordStep *const qim_place = turing_place(pole, 6u);
    const unsigned int pos =
        turing_read(program, turing_member_field(program, pos_place->out_bits, pos_place->out_offset), 0u);
    TuringComplex q;
    q.re = turing_read(program, turing_member_field(program, qre_place->out_bits, qre_place->out_offset), 0u);
    q.im = turing_read(program, turing_member_field(program, qim_place->out_bits, qim_place->out_offset), 0u);
    TuringOsFields of;
    turing_os_fields(stage, &of, 1u, os);
    turing_anchor(stage, 1u);
    const unsigned int half = turing_power(program, p - 1u + TURING_SCALE_BITS);
    const unsigned int width = turing_power(program, beta + TURING_SCALE_BITS);
    const unsigned int leaf =
        turing_op(program, ENGINE_RECORD_QUOTIENT, turing_op(program, ENGINE_RECORD_SUM, pos, half), width);
    const unsigned int center = turing_op(
        program, ENGINE_RECORD_SUM,
        turing_op(program, ENGINE_RECORD_DIFFERENCE, turing_op(program, ENGINE_RECORD_PRODUCT, leaf, width), half),
        turing_power(program, beta - 1u + TURING_SCALE_BITS));
    // u = 2 (pos - c) / W in [-1, 1], psi = 2 pi (pos - c) / P = u pi W / P, eta = u i E1(i psi)
    const unsigned int u =
        turing_op(program, ENGINE_RECORD_QUOTIENT, turing_op(program, ENGINE_RECORD_DIFFERENCE, pos, center),
                  turing_power(program, beta - 1u));
    const unsigned int psi =
        turing_op(program, ENGINE_RECORD_QUOTIENT, turing_scaled(program, u, turing_read(program, of.pi, 1u)),
                  turing_power(program, p - beta));
    const TuringComplex eta = turing_cscale(program, turing_ctimes_i(program, turing_e1i(program, psi, &of)), u);
    const unsigned int angle =
        turing_wrap(program, turing_op(program, ENGINE_RECORD_QUOTIENT, center, turing_power(program, p - 1u)),
                    TURING_SCALE_BITS + 1u);
    const TuringComplex sigma = turing_cis(program, angle, &of);
    const TuringComplex conj = {sigma.re, turing_negate(program, sigma.im)};
    TuringComplex term = turing_cmul(program, q, conj);
    for (unsigned int m = 0u; m < order; m += 1u)
    {
        turing_put_value(stage, term);
        if (m + 1u < order)
        {
            term = turing_cmul(program, term, eta);
        }
    }
}

// three expansions' sum, the fold that gathers a box's terms
static void turing_fold_build(TuringStage *stage, const TuringExpansion &layout)
{
    TuringProgram *const program = &stage->program;
    const TuringExpansionFields a = turing_expansion_fields(program, layout, 0u);
    const TuringExpansionFields b = turing_expansion_fields(program, layout, 1u);
    const TuringExpansionFields c = turing_expansion_fields(program, layout, 2u);
    for (embed_word at = 0u; at < a.count; at += 1u)
    {
        turing_put_value(
            stage,
            turing_cadd(program, turing_cadd(program, turing_read_at(program, a, at), turing_read_at(program, b, at)),
                        turing_read_at(program, c, at)));
    }
}

// the center of the child over that of the parent, `kappa = exp(i phi)`, with `phi = -/+ pi V_c / P` for the lower and
// the upper child. `s = (kappa - 1) / rho_p` and `r = kappa rho_c / rho_p = kappa / 2`. From these,
// `eta_p = s + r eta_c` and `zeta_p = s + r zeta_c`
typedef struct
{
    TuringComplex kappa;
    TuringComplex s;
    TuringComplex r_over_s;
} TuringShift;

// `turn` = phi / pi, `phi` = phi, `sign` = +1 or -1 the side, each a register
static TuringShift turing_shift(TuringProgram *program, unsigned int turn, unsigned int phi, unsigned int sign,
                                const TuringOsFields *of)
{
    TuringShift shift;
    shift.kappa = turing_cis(program, turn, of);
    const TuringComplex e1 = turing_e1i(program, phi, of);
    const TuringComplex ie1 = turing_ctimes_i(program, e1);
    // s = i phi E1(i phi) / (2 |phi|) = sign i E1 / 2
    TuringComplex signed_ie1;
    signed_ie1.re = turing_op(program, ENGINE_RECORD_PRODUCT, ie1.re, sign);
    signed_ie1.im = turing_op(program, ENGINE_RECORD_PRODUCT, ie1.im, sign);
    shift.s = turing_chalf(program, signed_ie1);
    const TuringComplex r = turing_chalf(program, shift.kappa);
    shift.r_over_s = turing_cmul(program, r, turing_crecip(program, shift.s));
    return shift;
}

// the multipole of a child, carried to the center of its parent. Member 0 is the multipole of the child. Member 1 is
// the shared record of 2^(l + 1) at parent level l, the side, -1 for the lower child and +1 for the upper, and the
// constants. The sum of the two children of a parent is its multipole.
//
// `M_p,m = kappa (2 s)^m 2^(-m) sum over j <= m of binom(m, j) z_j`, with `z_j = (r/s)^j M_c,j`.
// `|r/s| = 1 / |E1(i phi)|` keeps each z_j within 1.2 |M_c|, stored live in two limbs, and the binomial sum is exact.
// Its one division by 2^m leaves the error of each z_j where it was
static void turing_m2m_build(TuringStage *stage, const TuringExpansion &layout, const TuringOsConstants &os)
{
    TuringProgram *const program = &stage->program;
    const TuringExpansionFields child = turing_expansion_fields(program, layout, 0u);
    const unsigned int order = (unsigned int)child.count;
    const unsigned int level_field = turing_param_field(stage, 48u);
    const unsigned int side_field = turing_param_field(stage, 3u);
    TuringOsFields of;
    turing_os_fields(stage, &of, 1u, os);
    turing_anchor(stage, 1u);
    const unsigned int level = turing_read(program, level_field, 1u);
    const unsigned int side = turing_read(program, side_field, 1u);
    const unsigned int phi =
        turing_op(program, ENGINE_RECORD_PRODUCT,
                  turing_op(program, ENGINE_RECORD_QUOTIENT, turing_read(program, of.pi, 1u), level), side);
    const unsigned int turn = turing_op(
        program, ENGINE_RECORD_PRODUCT,
        turing_op(program, ENGINE_RECORD_QUOTIENT, turing_constant(program, 1ULL << TURING_SCALE_BITS), level), side);
    const TuringShift shift = turing_shift(program, turn, phi, side, &of);
    TuringComplex z[TURING_ORDER_MAX];
    TuringComplex power = turing_cone(program);
    for (unsigned int j = 0u; j < order; j += 1u)
    {
        z[j] = turing_cwrap(program, turing_cmul(program, power, turing_read_at(program, child, j)), TURING_LIVE_BITS);
        if (j + 1u < order)
        {
            power = turing_cmul(program, power, shift.r_over_s);
        }
    }
    const TuringComplex two_s = turing_cadd(program, shift.s, shift.s);
    TuringComplex scale = shift.kappa;
    for (unsigned int m = 0u; m < order; m += 1u)
    {
        TuringComplex sum = {turing_constant(program, 0ULL), turing_constant(program, 0ULL)};
        for (unsigned int j = 0u; j <= m; j += 1u)
        {
            sum = turing_cweigh(program, sum, turing_weight(program, turing_binomial(m, j), 0u), z[j]);
        }
        turing_put_value(stage, turing_cmul(program, scale, turing_cshift_down(program, sum, m)));
        if (m + 1u < order)
        {
            scale = turing_cmul(program, scale, two_s);
        }
    }
}

// the multipole of a source box, carried to the local expansion of a target box. Member 0 is the multipole of the
// source. Member 1 is the shared record of Delta and 2^l at level l, and the constants.
//
// `L_n = (1 / D) (-(1 + D) rho / D)^n sum over m of binom(m + n, n) (rho / D)^m M_m`. Both ratios are at max
// `rho / |D| <= 0.22`. With `y_m = (4 rho / D)^m M_m`, stored live in two limbs:
// `L_n = (1 / D) (4 c)^n 4^(-2(N - 1)) sum over m of binom(m + n, n) 4^(2(N - 1) - m - n) y_m`, with
// `c = -(1 + D) rho / D`.
//
// The binomial sum is exact. Its one division leaves the error of each y_m weighed by `binom(m + n, n) 4^(-m - n)`
static void turing_m2l_build(TuringStage *stage, const TuringExpansion &layout, const TuringOsConstants &os)
{
    TuringProgram *const program = &stage->program;
    const TuringExpansionFields source = turing_expansion_fields(program, layout, 0u);
    const unsigned int order = (unsigned int)source.count;
    const unsigned int delta_field = turing_param_field(stage, 8u);
    const unsigned int level_field = turing_param_field(stage, 48u);
    TuringOsFields of;
    turing_os_fields(stage, &of, 1u, os);
    turing_anchor(stage, 1u);
    const unsigned int delta = turing_read(program, delta_field, 1u);
    const unsigned int level = turing_read(program, level_field, 1u);
    const unsigned int phi = turing_op(program, ENGINE_RECORD_QUOTIENT, turing_read(program, of.pi, 1u), level);
    // `D = exp(i theta) - 1`, with `theta / pi = 2 Delta / 2^l` exactly, from cos and sin. Their rule of Horner runs in
    // an argument of at max 1. `rho / D = phi / D`, and `-(1 + D) rho / D = -(rho / D + phi)`
    const unsigned int turn = turing_wrap(
        program,
        turing_op(program, ENGINE_RECORD_QUOTIENT,
                  turing_op(program, ENGINE_RECORD_PRODUCT, turing_op(program, ENGINE_RECORD_SUM, delta, delta),
                            turing_constant(program, 1ULL << TURING_SCALE_BITS)),
                  level),
        TURING_SCALE_BITS + 1u);
    const TuringComplex around = turing_cis(program, turn, &of);
    const TuringComplex d = {
        turing_op(program, ENGINE_RECORD_DIFFERENCE, around.re, turing_constant(program, 1ULL << TURING_SCALE_BITS)),
        around.im};
    const TuringComplex inverse_d = turing_crecip(program, d);
    const TuringComplex rd = turing_cscale(program, inverse_d, phi);
    const TuringComplex ce = {turing_negate(program, turing_op(program, ENGINE_RECORD_SUM, rd.re, phi)),
                              turing_negate(program, rd.im)};
    const unsigned int four = turing_constant(program, 4ULL);
    const TuringComplex four_rd = {turing_op(program, ENGINE_RECORD_PRODUCT, rd.re, four),
                                   turing_op(program, ENGINE_RECORD_PRODUCT, rd.im, four)};
    const TuringComplex four_ce = {turing_op(program, ENGINE_RECORD_PRODUCT, ce.re, four),
                                   turing_op(program, ENGINE_RECORD_PRODUCT, ce.im, four)};
    TuringComplex y[TURING_ORDER_MAX];
    TuringComplex power = turing_cone(program);
    for (unsigned int m = 0u; m < order; m += 1u)
    {
        y[m] = turing_cwrap(program, turing_cmul(program, power, turing_read_at(program, source, m)), TURING_LIVE_BITS);
        if (m + 1u < order)
        {
            power = turing_cmul(program, power, four_rd);
        }
    }
    const unsigned int top = 2u * (order - 1u);
    TuringComplex scale = inverse_d;
    for (unsigned int n = 0u; n < order; n += 1u)
    {
        TuringComplex sum = {turing_constant(program, 0ULL), turing_constant(program, 0ULL)};
        for (unsigned int m = 0u; m < order; m += 1u)
        {
            sum = turing_cweigh(program, sum, turing_weight(program, turing_binomial(m + n, n), 2u * (top - m - n)),
                                y[m]);
        }
        turing_put_value(stage, turing_cmul(program, scale, turing_cshift_down(program, sum, 2u * top)));
        if (n + 1u < order)
        {
            scale = turing_cmul(program, scale, four_ce);
        }
    }
}

// the local expansion of a parent, carried to a child, with the own multipole-to-local sum of the child added.
// Member 0 is the local expansion of the parent, and member 1 the sum of the child. Member 2 is the shared record of
// 2^l at child level l, and the constants. Lane T is box T, the lower child where T is even.
//
// `L_c,j = (r/s)^j 2^(-(N - 1)) sum over n >= j of binom(n, j) 2^(N - 1 - n) (2 s)^n L_p,n`.
// `|2 s| = |E1(i phi)| <= 1`, and the powers (2 s)^n stay live in two limbs. The code takes each `(2 s)^n L_p,n`
// again where it wants it. The binomial sum is exact. Its one division leaves the error of each term weighed by
// `binom(n, j) 2^(-n)`
static void turing_l2l_build(TuringStage *stage, const TuringExpansion &layout, const TuringOsConstants &os)
{
    TuringProgram *const program = &stage->program;
    const TuringExpansionFields parent = turing_expansion_fields(program, layout, 0u);
    const TuringExpansionFields own = turing_expansion_fields(program, layout, 1u);
    const unsigned int order = (unsigned int)parent.count;
    const unsigned int level_field = turing_param_field(stage, 48u);
    TuringOsFields of;
    turing_os_fields(stage, &of, 2u, os);
    turing_anchor(stage, 2u);
    const unsigned int level = turing_read(program, level_field, 2u);
    const unsigned int parity =
        turing_op(program, ENGINE_RECORD_AND, turing_step(program, ENGINE_RECORD_LANE, 0u, 0u, 0u),
                  turing_constant(program, 1ULL));
    const unsigned int sign =
        turing_op(program, ENGINE_RECORD_DIFFERENCE, turing_op(program, ENGINE_RECORD_SUM, parity, parity),
                  turing_constant(program, 1ULL));
    const unsigned int phi =
        turing_op(program, ENGINE_RECORD_PRODUCT,
                  turing_op(program, ENGINE_RECORD_QUOTIENT, turing_read(program, of.pi, 2u), level), sign);
    const unsigned int turn = turing_op(
        program, ENGINE_RECORD_PRODUCT,
        turing_op(program, ENGINE_RECORD_QUOTIENT, turing_constant(program, 1ULL << TURING_SCALE_BITS), level), sign);
    const TuringShift shift = turing_shift(program, turn, phi, sign, &of);
    const TuringComplex two_s = turing_cadd(program, shift.s, shift.s);
    TuringComplex powers[TURING_ORDER_MAX];
    powers[0] = turing_cone(program);
    for (unsigned int n = 1u; n < order; n += 1u)
    {
        powers[n] = turing_cwrap(program, turing_cmul(program, powers[n - 1u], two_s), TURING_LIVE_BITS);
    }
    TuringComplex scale = turing_cone(program);
    for (unsigned int j = 0u; j < order; j += 1u)
    {
        TuringComplex sum = {turing_constant(program, 0ULL), turing_constant(program, 0ULL)};
        for (unsigned int n = j; n < order; n += 1u)
        {
            const TuringComplex x = turing_cmul(program, powers[n], turing_read_at(program, parent, n));
            sum = turing_cweigh(program, sum, turing_weight(program, turing_binomial(n, j), order - 1u - n), x);
        }
        const TuringComplex carried = turing_cmul(program, scale, turing_cshift_down(program, sum, order - 1u));
        turing_put_value(stage, turing_cadd(program, carried, turing_read_at(program, own, j)));
        if (j + 1u < order)
        {
            scale = turing_cmul(program, scale, shift.r_over_s);
        }
    }
}

// the near field. Lane `(h - h_lo) S + position` reads its pole through the index and gives `a D_P(h - pos) / P`, with
// `D_P(d) / P = exp(i pi d (P - 1) / P) sin(pi d) / (P sin(pi d / P)) = exp(...) (-1)^m (r / d) S(r^2) / S((d / P)^2)`.
// Here `d = m + r`, with r in [-1/2, 1/2), which keeps its precision where d is near 0. Member 1 is the shared record
// of h_lo, S and the constants
static void turing_near_build(TuringStage *stage, unsigned int p, const TuringStage *pole, const TuringOsConstants &os)
{
    TuringProgram *const program = &stage->program;
    const DeviceRecordStep *const pos_place = turing_place(pole, 2u);
    const DeviceRecordStep *const are_place = turing_place(pole, 3u);
    const DeviceRecordStep *const aim_place = turing_place(pole, 4u);
    const unsigned int pos =
        turing_read(program, turing_member_field(program, pos_place->out_bits, pos_place->out_offset), 0u);
    TuringComplex a;
    a.re = turing_read(program, turing_member_field(program, are_place->out_bits, are_place->out_offset), 0u);
    a.im = turing_read(program, turing_member_field(program, aim_place->out_bits, aim_place->out_offset), 0u);
    const unsigned int low_field = turing_param_field(stage, 48u);
    const unsigned int poles_field = turing_param_field(stage, 48u);
    TuringOsFields of;
    turing_os_fields(stage, &of, 1u, os);
    const unsigned int unit = turing_constant(program, 1ULL << TURING_SCALE_BITS);
    const unsigned int h =
        turing_op(program, ENGINE_RECORD_SUM, turing_read(program, low_field, 1u),
                  turing_op(program, ENGINE_RECORD_QUOTIENT, turing_lane(program, turing_os_lane_bits),
                            turing_read(program, poles_field, 1u)));
    const unsigned int d =
        turing_op(program, ENGINE_RECORD_DIFFERENCE, turing_op(program, ENGINE_RECORD_PRODUCT, h, unit), pos);
    const unsigned int r = turing_wrap(program, d, TURING_SCALE_BITS);
    const unsigned int whole =
        turing_op(program, ENGINE_RECORD_EXACT_QUOTIENT, turing_op(program, ENGINE_RECORD_DIFFERENCE, d, r), unit);
    const unsigned int parity = turing_op(program, ENGINE_RECORD_AND, whole, turing_constant(program, 1ULL));
    const unsigned int sign = turing_op(program, ENGINE_RECORD_DIFFERENCE, turing_constant(program, 1ULL),
                                        turing_op(program, ENGINE_RECORD_SUM, parity, parity));
    const unsigned int zero = turing_equal(program, d, turing_constant(program, 0ULL));
    const unsigned int r_over_d =
        turing_op(program, ENGINE_RECORD_QUOTIENT,
                  turing_op(program, ENGINE_RECORD_PRODUCT, turing_op(program, ENGINE_RECORD_SUM, r, zero), unit),
                  turing_op(program, ENGINE_RECORD_SUM, d, zero));
    const unsigned int top = turing_sinc(program, turing_scaled(program, r, r), &of);
    const unsigned int small = turing_op(program, ENGINE_RECORD_QUOTIENT, d, turing_power(program, p));
    const unsigned int bottom = turing_sinc(program, turing_scaled(program, small, small), &of);
    const unsigned int ratio =
        turing_op(program, ENGINE_RECORD_PRODUCT,
                  turing_scaled(program,
                                turing_wrap(program,
                                            turing_op(program, ENGINE_RECORD_QUOTIENT,
                                                      turing_op(program, ENGINE_RECORD_PRODUCT, top, unit), bottom),
                                            turing_scaled_bits),
                                r_over_d),
                  sign);
    const unsigned int phase =
        turing_wrap(program, turing_op(program, ENGINE_RECORD_DIFFERENCE, d, small), TURING_SCALE_BITS + 1u);
    const TuringComplex turn = turing_cis(program, phase, &of);
    const TuringComplex value = turing_cmul(program, a, turing_cscale(program, turn, ratio));
    turing_output_added(stage, value.re);
    turing_output_added(stage, value.im);
}

// u_h / P at each point. Lane o, with `h = o - P/2`, reads the local expansion of its leaf and its near sum through the
// index. The value is `sum of L_n zeta^n + near`, with `zeta = (z / sigma - 1) / rho = u i E1(i psi)`,
// `u = 2 (h - c) / W` and `psi = u pi W / P`. Member 2 is the shared record of the constants
static void turing_eval_build(TuringStage *stage, unsigned int p, unsigned int beta, const TuringExpansion &layout,
                              unsigned int near_bits, const TuringOsConstants &os)
{
    TuringProgram *const program = &stage->program;
    const TuringExpansionFields local = turing_expansion_fields(program, layout, 0u);
    TuringComplex near;
    near.re = turing_read(program, turing_member_field(program, near_bits, 0u), 1u);
    near.im = turing_read(program, turing_member_field(program, near_bits, near_bits), 1u);
    TuringOsFields of;
    turing_os_fields(stage, &of, 2u, os);
    const unsigned int lane_index = turing_lane(program, turing_os_lane_bits);
    const unsigned int offset =
        turing_op(program, ENGINE_RECORD_DIFFERENCE,
                  turing_op(program, ENGINE_RECORD_AND, lane_index, turing_constant(program, (1ULL << beta) - 1ULL)),
                  turing_constant(program, 1ULL << (beta - 1u)));
    const unsigned int u =
        turing_op(program, ENGINE_RECORD_PRODUCT, offset, turing_power(program, TURING_SCALE_BITS + 1u - beta));
    const unsigned int psi =
        turing_op(program, ENGINE_RECORD_QUOTIENT, turing_scaled(program, u, turing_read(program, of.pi, 2u)),
                  turing_power(program, p - beta));
    const TuringComplex zeta = turing_cscale(program, turing_ctimes_i(program, turing_e1i(program, psi, &of)), u);
    TuringComplex acc = turing_read_at(program, local, local.count - 1u);
    for (embed_word n = local.count - 1u; n > 0u; n -= 1u)
    {
        acc = turing_cadd(program, turing_cmul(program, acc, zeta), turing_read_at(program, local, n - 1u));
    }
    const TuringComplex value = turing_cwrap(program, turing_cadd(program, acc, near), TURING_EXP_BITS);
    turing_output_added(stage, value.re);
    turing_output_added(stage, value.im);
}

// the transform's twiddles exp(-2 pi i t / P), lane t
static void turing_twiddle_build(TuringStage *stage, unsigned int p, const TuringOsConstants &os)
{
    TuringProgram *const program = &stage->program;
    TuringOsFields of;
    turing_os_fields(stage, &of, 0u, os);
    const unsigned int angle = turing_wrap(
        program,
        turing_negate(program, turing_op(program, ENGINE_RECORD_PRODUCT, turing_lane(program, turing_os_lane_bits),
                                         turing_power(program, TURING_SCALE_BITS + 1u - p))),
        TURING_SCALE_BITS + 1u);
    const TuringComplex turn = turing_cis(program, angle, &of);
    turing_output_added(stage, turn.re);
    turing_output_added(stage, turn.im);
}

// one stage of the transform of Stockham. Lane o reads x[j], x[j + P/2] and the twiddle t through the index, and gives
// `x[j] + w_t x[j + P/2]`. The index carries the stage, with `w_(t + P/2) = -w_t` for the lower half
static void turing_fft_build(TuringStage *stage, const TuringExpansion &values, const TuringStage *twiddle)
{
    TuringProgram *const program = &stage->program;
    const TuringComplex v0 = turing_read_at(program, turing_expansion_fields(program, values, 0u), 0u);
    const TuringComplex v1 = turing_read_at(program, turing_expansion_fields(program, values, 1u), 0u);
    const DeviceRecordStep *const re_place = turing_place(twiddle, 0u);
    const DeviceRecordStep *const im_place = turing_place(twiddle, 1u);
    TuringComplex w;
    w.re = turing_read(program, turing_member_field(program, re_place->out_bits, re_place->out_offset), 2u);
    w.im = turing_read(program, turing_member_field(program, im_place->out_bits, im_place->out_offset), 2u);
    const TuringComplex value =
        turing_cwrap(program, turing_cadd(program, v0, turing_cmul(program, w, v1)), TURING_EXP_BITS);
    turing_output_added(stage, value.re);
    turing_output_added(stage, value.im);
}

// the verdict stage over the transform. Member 0 is F at each point, member 1 the point records, and member 2 the
// shared record. `w = exp(i theta) F`. Its real part, `cos theta Re F - sin theta Im F`, is the half of the main sum.
// Its imaginary part is `sin theta Re F + cos theta Im F`
static TuringComplex turing_main_from_transform(TuringProgram *program, const TuringExpansion &values,
                                                const TuringStage *point)
{
    const TuringComplex f = turing_read_at(program, turing_expansion_fields(program, values, 0u), 0u);
    const DeviceRecordStep *const cos_place = turing_place(point, 2u);
    const DeviceRecordStep *const sin_place = turing_place(point, 3u);
    const unsigned int c =
        turing_read(program, turing_member_field(program, cos_place->out_bits, cos_place->out_offset), 1u);
    const unsigned int s =
        turing_read(program, turing_member_field(program, sin_place->out_bits, sin_place->out_offset), 1u);
    const TuringComplex w = {
        turing_op(program, ENGINE_RECORD_DIFFERENCE, turing_scaled(program, c, f.re), turing_scaled(program, s, f.im)),
        turing_op(program, ENGINE_RECORD_SUM, turing_scaled(program, s, f.re), turing_scaled(program, c, f.im))};
    return w;
}

// the twist stage. Member 0 is `F' / 2^shift` at each point, the multiple evaluation over the weighted poles, and
// member 1 the point records. The stage gives `exp(i theta) F' / 2^shift`, read beside `w = exp(i theta) F`. Their
// ratio is F'/F. Its imaginary part is the twist `(arg F)'`, and its real part the swell `(ln |F|)'`
static void turing_twist_build(TuringStage *stage, const TuringExpansion &values, const TuringStage *point)
{
    TuringProgram *const program = &stage->program;
    const TuringComplex turned = turing_main_from_transform(program, values, point);
    turing_output_added(stage, turned.re);
    turing_output_added(stage, turned.im);
}

// the slope stage. Member 0 is the twist records, member 1 the verdict records, and member 2 the point records. With
// `theta' = ln s / 2`, it gives the sign, Z and `Z' = 2 Re(i theta' w + exp(i theta) F')` of each point. That is the
// slope of the main sum, without R: `Z' = 2 (exp(i theta) F' / 2^shift) 2^shift - 2 theta' Im w` in its real part
static void turing_slope_build(TuringStage *stage, const TuringStage *twist, const TuringStage *verdict,
                               const TuringStage *point, unsigned int shift)
{
    TuringProgram *const program = &stage->program;
    const DeviceRecordStep *const turned_place = turing_place(twist, 0u);
    const DeviceRecordStep *const sign_place = turing_place(verdict, 0u);
    const DeviceRecordStep *const z_place = turing_place(verdict, 6u);
    const DeviceRecordStep *const im_place = turing_place(verdict, 8u);
    const DeviceRecordStep *const log_place = turing_place(point, 4u);
    const unsigned int turned =
        turing_read(program, turing_member_field(program, turned_place->out_bits, turned_place->out_offset), 0u);
    const unsigned int sign =
        turing_read(program, turing_member_field(program, sign_place->out_bits, sign_place->out_offset), 1u);
    const unsigned int z =
        turing_read(program, turing_member_field(program, z_place->out_bits, z_place->out_offset), 1u);
    const unsigned int im =
        turing_read(program, turing_member_field(program, im_place->out_bits, im_place->out_offset), 1u);
    const unsigned int log =
        turing_read(program, turing_member_field(program, log_place->out_bits, log_place->out_offset), 2u);
    const unsigned int clock = turing_op(program, ENGINE_RECORD_QUOTIENT, log, turing_constant(program, 2ULL));
    const unsigned int half = turing_op(program, ENGINE_RECORD_DIFFERENCE,
                                        turing_op(program, ENGINE_RECORD_PRODUCT, turned, turing_power(program, shift)),
                                        turing_scaled(program, clock, im));
    const unsigned int listed[3] = {sign, z, turing_op(program, ENGINE_RECORD_SUM, half, half)};
    turing_outputs_set(stage, listed, 3u);
}

// the slope stage by pairs. Member 0 is the sums of each point of `k^(-1/2) sin(phi)` and `k^(-1/2) ln k sin(phi)`,
// `sum_limbs` limbs each. Member 1 is the verdict records, and member 2 the point records, with ln s at output
// `log_output`. With `d/dt cos(theta - t ln k) = -(theta' - ln k) sin(phi)`, it gives the sign, Z and
// `Z' = 2 (sum of k^(-1/2) ln k sin(phi) - theta' sum of k^(-1/2) sin(phi))` of each point
static void turing_slope_pairs_build(TuringStage *stage, const TuringStage *verdict, const TuringStage *point,
                                     unsigned int log_output, unsigned int sum_limbs)
{
    TuringProgram *const program = &stage->program;
    const DeviceRecordStep *const sign_place = turing_place(verdict, 0u);
    const DeviceRecordStep *const z_place = turing_place(verdict, 6u);
    const DeviceRecordStep *const log_place = turing_place(point, log_output);
    const unsigned int sine = turing_read(program, turing_member_field(program, 32u * sum_limbs, 0u), 0u);
    const unsigned int weighted =
        turing_read(program, turing_member_field(program, 32u * sum_limbs, 32u * sum_limbs), 0u);
    const unsigned int sign =
        turing_read(program, turing_member_field(program, sign_place->out_bits, sign_place->out_offset), 1u);
    const unsigned int z =
        turing_read(program, turing_member_field(program, z_place->out_bits, z_place->out_offset), 1u);
    const unsigned int log =
        turing_read(program, turing_member_field(program, log_place->out_bits, log_place->out_offset), 2u);
    const unsigned int clock = turing_op(program, ENGINE_RECORD_QUOTIENT, log, turing_constant(program, 2ULL));
    const unsigned int half =
        turing_op(program, ENGINE_RECORD_DIFFERENCE, weighted, turing_scaled(program, clock, sine));
    const unsigned int listed[3] = {sign, z, turing_op(program, ENGINE_RECORD_SUM, half, half)};
    turing_outputs_set(stage, listed, 3u);
}

// the margin stage, with lane q the step from point q - 1 to point q. Members 0 and 1 are the slope records at q and
// q - 1. Member 2 is the shared record of h / 3, the margin and the steepness, its parameters.
//
// The cubic through Z and Z' at the ends of the step, h apart, lies in the hull of z0, `z0 + (h / 3) Z'0`,
// `z1 - (h / 3) Z'1` and z1. Where all four carry the sign of the ends past the margin, Z keeps it over the whole
// step, and the step is clean.
//
// The certified signs of the ends can change. The slope of the cubic is a quadratic. Where its three Bernstein points
// are past the steepness in the direction that Z crosses, Z' keeps that direction over the step. Z then crosses once,
// and the step is single. The stage gives clean, the flag, 1 where the step is neither, and single
static void turing_margin_build(TuringStage *stage, const TuringStage *slope, unsigned int third_bits,
                                unsigned int margin_bits, unsigned int steep_bits)
{
    TuringProgram *const program = &stage->program;
    const DeviceRecordStep *const places[3] = {turing_place(slope, 0u), turing_place(slope, 1u),
                                               turing_place(slope, 2u)};
    unsigned int fields[3];
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        fields[at] = turing_member_field(program, places[at]->out_bits, places[at]->out_offset);
    }
    program->shared_bits = 0u;
    const unsigned int third_field = turing_param_field(stage, third_bits);
    const unsigned int margin_field = turing_param_field(stage, margin_bits);
    const unsigned int steep_field = turing_param_field(stage, steep_bits);
    turing_shared_taken(stage, (program->shared_bits + 31u) / 32u);

    const unsigned int s1 = turing_read(program, fields[0], 0u);
    const unsigned int z1 = turing_read(program, fields[1], 0u);
    const unsigned int d1 = turing_read(program, fields[2], 0u);
    const unsigned int s0 = turing_read(program, fields[0], 1u);
    const unsigned int z0 = turing_read(program, fields[1], 1u);
    const unsigned int d0 = turing_read(program, fields[2], 1u);
    const unsigned int third = turing_read(program, third_field, 2u);
    const unsigned int margin = turing_read(program, margin_field, 2u);
    const unsigned int both = turing_op(program, ENGINE_RECORD_PRODUCT, s0, s1);
    const unsigned int same = turing_equal(program, both, turing_constant(program, 1ULL));
    const unsigned int changed = turing_equal(program, both, turing_negate(program, turing_constant(program, 1ULL)));
    const unsigned int hull[4] = {z0, turing_op(program, ENGINE_RECORD_SUM, z0, turing_scaled(program, third, d0)),
                                  turing_op(program, ENGINE_RECORD_DIFFERENCE, z1, turing_scaled(program, third, d1)),
                                  z1};
    unsigned int clean = same;
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        clean = turing_op(program, ENGINE_RECORD_PRODUCT, clean,
                          turing_above(program, turing_op(program, ENGINE_RECORD_PRODUCT, s0, hull[at]), margin));
    }
    // the slope of the cubic is a quadratic whose Bernstein points, over h / 3, are Z'0, `(b2 - b1) / (h / 3)` and Z'1.
    // Each must be past the steepness in the direction that Z crosses, the middle one as
    // `s1 (b2 - b1) > (h / 3) steepness`
    const unsigned int steepness = turing_read(program, steep_field, 2u);
    const unsigned int middle = turing_op(program, ENGINE_RECORD_DIFFERENCE, hull[2], hull[1]);
    unsigned int single = changed;
    single = turing_op(program, ENGINE_RECORD_PRODUCT, single,
                       turing_above(program, turing_op(program, ENGINE_RECORD_PRODUCT, s1, d0), steepness));
    single = turing_op(program, ENGINE_RECORD_PRODUCT, single,
                       turing_above(program, turing_op(program, ENGINE_RECORD_PRODUCT, s1, d1), steepness));
    single = turing_op(program, ENGINE_RECORD_PRODUCT, single,
                       turing_above(program, turing_op(program, ENGINE_RECORD_PRODUCT, s1, middle),
                                    turing_scaled(program, third, steepness)));
    const unsigned int flag =
        turing_op(program, ENGINE_RECORD_DIFFERENCE,
                  turing_op(program, ENGINE_RECORD_DIFFERENCE, turing_constant(program, 1ULL), clean), single);
    const unsigned int listed[3] = {clean, flag, single};
    turing_outputs_set(stage, listed, 3u);
}

// the verdict stage: member 0 the sums, member 1 the point records, and member 2 the shared record of `nu^2 2^p`,
// `2 nu + 1` and the bounds.
// Member 0 is the F of the transform where the caller gives `transform`, its layout. Else it is the sums of the pair
// stage. Member 1 is the point records, or the Euler-Maclaurin records, which position their term and theta / pi alike.
// `Z = 2 sum + the term` where `doubled`, the half of the Riemann-Siegel sum, and `sum + the term` where not, that of
// Euler-Maclaurin. The fields of the shared record are the parameters of the stage, in order
static void turing_verdict_build(TuringStage *stage, unsigned int p, unsigned int sum_limbs, const TuringStage *point,
                                 unsigned int bound_bits, unsigned int theta_bits, const TuringExpansion *transform,
                                 int doubled, const DeviceRecordStep *s_place)
{
    TuringProgram *const program = &stage->program;
    const DeviceRecordStep *const scaled_place = turing_place(point, 0u);
    const DeviceRecordStep *const theta_place = turing_place(point, 1u);
    const unsigned int scaled_field = turing_member_field(program, scaled_place->out_bits, scaled_place->out_offset);
    const unsigned int theta_field = turing_member_field(program, theta_place->out_bits, theta_place->out_offset);
    program->shared_bits = 0u;
    const unsigned int floor_field = turing_param_field(stage, turing_s_bits);
    const unsigned int step_field = turing_param_field(stage, turing_nu_bits + 3u);
    const unsigned int bound_field = turing_param_field(stage, bound_bits);
    const unsigned int theta_bound_field = turing_param_field(stage, theta_bits);
    turing_shared_taken(stage, (program->shared_bits + 31u) / 32u);

    const unsigned int lane_index = turing_lane(program, p + 1u);
    const unsigned int step = turing_read(program, step_field, 2u);
    const unsigned int big_s =
        (s_place != EMBED_NULL)
            ? turing_read(program, turing_member_field(program, s_place->out_bits, s_place->out_offset), 1u)
            : turing_op(program, ENGINE_RECORD_SUM, turing_read(program, floor_field, 2u),
                        turing_op(program, ENGINE_RECORD_PRODUCT, lane_index, step));
    TuringComplex w = {0u, 0u};
    if (transform != EMBED_NULL)
    {
        w = turing_main_from_transform(program, *transform, point);
    }
    else
    {
        w.re = turing_read(program, turing_member_field(program, 32u * sum_limbs, 0u), 0u);
        w.im = turing_constant(program, 0ULL);
    }
    const unsigned int sum = w.re;
    const unsigned int z =
        turing_op(program, ENGINE_RECORD_SUM, doubled ? turing_op(program, ENGINE_RECORD_SUM, sum, sum) : sum,
                  turing_read(program, scaled_field, 1u));
    const unsigned int bound = turing_read(program, bound_field, 2u);
    const unsigned int below = turing_op(program, ENGINE_RECORD_DIFFERENCE, turing_constant(program, 0ULL), bound);
    const unsigned int sign =
        turing_op(program, ENGINE_RECORD_DIFFERENCE, turing_above(program, z, bound), turing_above(program, below, z));
    const unsigned int theta = turing_read(program, theta_field, 1u);
    const unsigned int theta_bound = turing_read(program, theta_bound_field, 2u);
    const unsigned int low = turing_op(program, ENGINE_RECORD_DIFFERENCE, theta, theta_bound);
    const unsigned int high = turing_op(program, ENGINE_RECORD_SUM, theta, theta_bound);
    const unsigned int low_step = turing_op(program, ENGINE_RECORD_PRODUCT, step, low);
    const unsigned int high_step = turing_op(program, ENGINE_RECORD_PRODUCT, step, high);
    const unsigned int listed[9] = {sign, big_s, low, high, low_step, high_step, z, w.re, w.im};
    turing_outputs_set(stage, listed, 9u);
}

// the count stage: members 0, 1 and 2 the verdict records at q, q - 1 and q - 2
static void turing_count_build(TuringStage *stage, unsigned int p, const TuringStage *verdict)
{
    TuringProgram *const program = &stage->program;
    const DeviceRecordStep *const sign_place = turing_place(verdict, 0u);
    const DeviceRecordStep *const s_place = turing_place(verdict, 1u);
    const unsigned int sign_field = turing_member_field(program, sign_place->out_bits, sign_place->out_offset);
    const unsigned int s_field = turing_member_field(program, s_place->out_bits, s_place->out_offset);
    unsigned int sign[3], big_s[3];
    for (unsigned int back = 0u; back < 3u; back += 1u)
    {
        sign[back] = turing_read(program, sign_field, back);
        big_s[back] = turing_read(program, s_field, back);
    }
    const unsigned int certified = turing_op(program, ENGINE_RECORD_ABSOLUTE, sign[0], 0u);
    const unsigned int other = turing_op(program, ENGINE_RECORD_DIFFERENCE, turing_constant(program, 0ULL), sign[0]);
    const unsigned int one_back = turing_equal(program, sign[1], other);
    const unsigned int gap = turing_op(program, ENGINE_RECORD_DIFFERENCE, turing_constant(program, 1ULL),
                                       turing_op(program, ENGINE_RECORD_ABSOLUTE, sign[1], 0u));
    const unsigned int two_back = turing_op(program, ENGINE_RECORD_PRODUCT, gap, turing_equal(program, sign[2], other));
    const unsigned int zero =
        turing_op(program, ENGINE_RECORD_PRODUCT, certified, turing_op(program, ENGINE_RECORD_SUM, one_back, two_back));
    const unsigned int at_q = turing_op(program, ENGINE_RECORD_PRODUCT, zero, big_s[0]);
    const unsigned int at_p =
        turing_op(program, ENGINE_RECORD_PRODUCT, certified,
                  turing_op(program, ENGINE_RECORD_SUM, turing_op(program, ENGINE_RECORD_PRODUCT, one_back, big_s[1]),
                            turing_op(program, ENGINE_RECORD_PRODUCT, two_back, big_s[2])));
    const unsigned int grown = turing_above(program, turing_lane(program, p + 1u), turing_constant(program, 1ULL));
    const unsigned int second_gap = turing_op(program, ENGINE_RECORD_DIFFERENCE, turing_constant(program, 1ULL),
                                              turing_op(program, ENGINE_RECORD_ABSOLUTE, sign[2], 0u));
    const unsigned int loose =
        turing_op(program, ENGINE_RECORD_PRODUCT, turing_op(program, ENGINE_RECORD_PRODUCT, grown, certified),
                  turing_op(program, ENGINE_RECORD_PRODUCT, gap, second_gap));
    const unsigned int listed[4] = {zero, at_q, at_p, loose};
    turing_outputs_set(stage, listed, 4u);
}

// a word of the input at its cursor, the cursor past it. 0 where the input ends first
static int turing_word(TuringInput *in, long long *value)
{
    if ((in->bytes == EMBED_NULL) || (in->count - in->at < EMBED_SIZEOF(long long)))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = value, .src = in->bytes + in->at, .bytes = EMBED_SIZEOF(long long));
    in->at += EMBED_SIZEOF(long long);
    return 1;
}

// A constant of the input at its cursor: its count of limbs, the limbs, and its sign. The constant points at its limbs
// in the input, which the job holds past every stage
static int turing_read_constant(TuringInput *in, TuringConstant *constant)
{
    long long limbs = 0;
    int read = turing_word(in, &limbs) && (limbs >= 0) && (limbs < 4096);
    const unsigned long long bytes = read ? (unsigned long long)limbs * EMBED_SIZEOF(unsigned int) : 0ULL;
    read = read && (in->count - in->at >= bytes);
    // Explicit cast reads the limbs in the input as words. The input's cell starts on a word, and each field before
    // them is a whole word
    constant->magnitude = read ? (const unsigned int *)(const void *)(in->bytes + in->at) : EMBED_NULL;
    constant->limbs = read ? (unsigned int)limbs : 0u;
    in->at += bytes;
    read = read && turing_word(in, &constant->sign);
    unsigned int width = 32u * constant->limbs;
    while ((width > 0u) && (((constant->magnitude[(width - 1u) / 32u] >> ((width - 1u) % 32u)) & 1u) == 0u))
    {
        width -= 1u;
    }
    constant->bits = width + 1u;
    return read;
}

// `bits` of a two's complement value, its magnitude's `count` limbs given, positioned at `offset` of `record`. The code
// takes the complement of each limb as the bits reach it, with the carry of the limb before
static void turing_put(unsigned int *record, unsigned int offset, unsigned int bits, const unsigned int *limbs,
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

static void turing_put_field(TuringStage *stage, unsigned int field, const unsigned int *limbs, unsigned int count,
                             long long sign)
{
    turing_put(stage->shared, stage->program.field_offset[field], stage->program.field_bits[field], limbs, count, sign);
}

// a constant of the input put in a field of the stage's shared record
static void turing_put_constant(TuringStage *stage, unsigned int field, const TuringConstant *constant)
{
    turing_put_field(stage, field, constant->magnitude, constant->limbs, constant->sign);
}

static void turing_put_small(TuringStage *stage, unsigned int field, unsigned long long value, long long sign)
{
    const unsigned int limbs[2] = {(unsigned int)value, (unsigned int)(value >> 32u)};
    turing_put_field(stage, field, limbs, 2u, sign);
}

// the stage's shared record arranged and its constants filled
static void turing_seal(TuringStage *stage)
{
    turing_shared_taken(stage, (stage->program.shared_bits + 31u) / 32u + 1u);
    for (unsigned int at = 0u; at < stage->put_count; at += 1u)
    {
        turing_put_constant(stage, stage->put_field[at], stage->put_constant[at]);
    }
}

static void turing_open_stage(TuringStage *stage, const char *name, unsigned int members)
{
    stage->name = name;
    stage->members = members;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &stage->program, .bytes = EMBED_SIZEOF(stage->program), .val = 0);
    stage->outputs = EMBED_NULL;
    stage->output_count = 0u;
    stage->output_room = 0u;
    stage->params = EMBED_NULL;
    stage->param_count = 0u;
    stage->param_room = 0u;
    stage->put_field = EMBED_NULL;
    stage->put_constant = EMBED_NULL;
    stage->put_count = 0u;
    stage->put_room = 0u;
    stage->anchored = 0;
    stage->swept = 0u;
    stage->cached = 0;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = stage->in_limbs, .bytes = EMBED_SIZEOF(stage->in_limbs), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &stage->key, .bytes = EMBED_SIZEOF(stage->key), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &stage->layout, .bytes = EMBED_SIZEOF(stage->layout), .val = 0);
    stage->record = EMBED_NULL;
    stage->shared = EMBED_NULL;
    stage->shared_count = 0ULL;
}

static int turing_load_once(SimResults *job, TuringStage *stage, EngineError *error);

// imprints, arranges and loads a stage's program, the seconds it takes counted
static int turing_load(SimResults *job, TuringStage *stage, EngineError *error)
{
    const double began = turing_now();
    const int ok = turing_load_once(job, stage, error);
    turing_load_seconds += turing_now() - began;
    return ok;
}

// `count` bytes added to the content at `at`, and the place after them
static unsigned long long turing_content_add(unsigned char *content, unsigned long long at, const void *bytes,
                                             unsigned long long count)
{
    if (count != 0ULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = content + at, .src = bytes, .bytes = count);
    }
    return at + count;
}

// The program of the stage as the imprint and the layout read it, in a cell of the persistent tier that the caller
// owns. That is its steps, the widths and places of its fields, its members with their widths, and its outputs. The
// bytes are four counts, four words a step, two words a field, a word a member and a word an output. A pool that
// cannot meet the cell stops the process
static unsigned char *turing_content(const TuringStage *stage, unsigned long long *bytes)
{
    const TuringProgram *const program = &stage->program;
    *bytes = 16ULL + 16ULL * program->count + 8ULL * program->field_count + 4ULL * stage->members +
             4ULL * stage->output_count;
    unsigned char *const content = (unsigned char *)turing_cleared(*bytes, 1u, 0);
    if (content == EMBED_NULL)
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "  exact_zeta_turing: the pool cannot meet the content of the ");
            mmgr_line_put(&error_line, stage->name);
            mmgr_line_put(&error_line, " program\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        platform_process_ended(1);
    }
    const unsigned int counts[4] = {program->count, program->field_count, stage->members, stage->output_count};
    unsigned long long at = turing_content_add(content, 0ULL, counts, EMBED_SIZEOF(counts));
    for (unsigned int step = 0u; step < program->count; step += 1u)
    {
        const EngineRecordStep *const each = &program->steps[step];
        const unsigned int words[4] = {(unsigned int)each->operation, each->left, each->right, each->member};
        at = turing_content_add(content, at, words, EMBED_SIZEOF(words));
    }
    at = turing_content_add(content, at, program->field_bits, program->field_count * EMBED_SIZEOF(unsigned int));
    at = turing_content_add(content, at, program->field_offset, program->field_count * EMBED_SIZEOF(unsigned int));
    at = turing_content_add(content, at, stage->in_limbs, stage->members * EMBED_SIZEOF(unsigned int));
    (void)turing_content_add(content, at, stage->outputs, stage->output_count * EMBED_SIZEOF(unsigned int));
    return content;
}

// the order of two contents: the shorter first, and two of one length by their bytes
static int turing_content_order(const unsigned char *left, unsigned long long left_bytes, const unsigned char *right,
                                unsigned long long right_bytes)
{
    if (left_bytes != right_bytes)
    {
        return (left_bytes < right_bytes) ? -1 : 1;
    }
    const embed_iword compared =
        EMBED_CALL(memor.cmp, MemoriaCfg, .src = left, .other = right, .bytes = (embed_word)left_bytes);
    return (compared < 0) ? -1 : ((compared > 0) ? 1 : 0);
}

// the order of two places of the programs the process holds, by their content, for memor.sort
static int turing_loaded_place_order(const void *left, const void *right)
{
    const TuringLoaded *const one = &turing_loaded[*(const unsigned int *)left];
    const TuringLoaded *const other = &turing_loaded[*(const unsigned int *)right];
    return turing_content_order(one->content, one->content_bytes, other->content, other->content_bytes);
}

// the program the process holds under a content, found by halves of the order, or EMBED_NULL where it holds none
static TuringLoaded *turing_loaded_found(const unsigned char *content, unsigned long long bytes)
{
    unsigned int low = 0u;
    unsigned int high = turing_loaded_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const TuringLoaded *const at = &turing_loaded[turing_loaded_order[middle]];
        const int order = turing_content_order(at->content, at->content_bytes, content, bytes);
        low = (order < 0) ? (middle + 1u) : low;
        high = (order < 0) ? high : middle;
    }
    if (low < turing_loaded_count)
    {
        TuringLoaded *const at = &turing_loaded[turing_loaded_order[low]];
        if (turing_content_order(at->content, at->content_bytes, content, bytes) == 0)
        {
            return at;
        }
    }
    return EMBED_NULL;
}

// the programs the process stores, each released once at its end
static void turing_forget(void)
{
    for (unsigned int at = 0u; at < turing_loaded_count; at += 1u)
    {
        TuringLoaded *const loaded = &turing_loaded[at];
        if (loaded->record != EMBED_NULL)
        {
            cycle_record_release(loaded->record);
        }
        key_schedule_record_release(&loaded->layout);
        keymath_record_release(&loaded->key);
        turing_released(loaded->content);
        loaded->content = EMBED_NULL;
        loaded->content_bytes = 0ULL;
    }
    turing_loaded_count = 0u;
}

// imprints, arranges and loads the program of a stage, and reports where it stops when it does. The code reads a
// program that the process already stores from it, and stores one that it loads
static int turing_load_once(SimResults *job, TuringStage *stage, EngineError *error)
{
    TuringProgram *const program = &stage->program;
    const unsigned int fields = program->field_count;
    unsigned long long content_bytes = 0ULL;
    unsigned char *const content = turing_content(stage, &content_bytes);
    const TuringLoaded *const found = turing_loaded_found(content, content_bytes);
    if (found != EMBED_NULL)
    {
        turing_released(content);
        stage->key = found->key;
        stage->layout = found->layout;
        stage->record = found->record;
        stage->cached = 1;
        turing_reuses += 1u;
        turing_check(job, 1, "keymath imprints the ", stage->name, " program");
        turing_check(job, 1, "the scheduler positions the ", stage->name, " program out");
        turing_check(job, 1, "the ", stage->name, " program loads onto the device");
        return 1;
    }
    // a program whose cells do not hold its steps, fields and outputs fails the imprint
    const int built = (program->steps != EMBED_NULL) && !program->full;
    const KeymathRecordRequest encode = {
        program->steps, program->count,      program->field_bits, fields, stage->members,
        stage->outputs, stage->output_count, EMBED_NULL,          0u,     &stage->key,
        error};
    const double began = turing_now();
    int ok = built && (keymath_record_encode(&encode) != KEYMATH_ERROR);
    turing_imprint_seconds += turing_now() - began;
    if (built && !ok)
    {
        const EngineRecordStep *const first = program->steps;
        const EngineRecordStep *const last = first + program->count;
        const EngineRecordStep *const at = (const EngineRecordStep *)error->evacaddr;
        const long long step = ((at >= first) && (at < last)) ? (long long)(at - first) : -1;
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "  exact_zeta_turing: the ");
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
    turing_check(job, ok, "keymath imprints the ", stage->name, " program");
    const KeyScheduleRecordRequest position = {&stage->key, program->field_offset, fields, stage->in_limbs,
                                               1,           &stage->layout,        error};
    const double imprinted = turing_now();
    const int positioned = ok && (key_schedule_record_layout(&position) != KEY_SCHEDULE_ERROR);
    turing_layout_seconds += turing_now() - imprinted;
    if (ok && !positioned)
    {
        const char *const end = (error->evacaddr == (embed_word)&stage->key)         ? "the register file"
                                : (error->evacaddr == (embed_word)stage->key.output) ? "the outputs"
                                                                                     : "a step";
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "  exact_zeta_turing: the ");
            mmgr_line_put(&error_line, stage->name);
            mmgr_line_put(&error_line, " layout ends at ");
            mmgr_line_put(&error_line, end);
            mmgr_line_put(&error_line, "\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
    }
    ok = positioned;
    turing_check(job, ok, "the scheduler positions the ", stage->name, " program out");
    ok = ok && (cycle_record_load(&stage->layout, &stage->record, error) != CYCLE_ERROR);
    turing_check(job, ok, "the ", stage->name, " program loads onto the device");
    if (ok && (turing_loaded_count >= TURING_PROGRAMS_MAX))
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "  exact_zeta_turing: the process holds ");
            mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(TURING_PROGRAMS_MAX), 1u);
            mmgr_line_put(&error_line, " programs, the most it holds\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        platform_process_ended(1);
    }
    if (ok)
    {
        // the program goes last, and the order of the contents takes its place
        TuringLoaded *const loaded = &turing_loaded[turing_loaded_count];
        loaded->content = content;
        loaded->content_bytes = content_bytes;
        loaded->key = stage->key;
        loaded->layout = stage->layout;
        loaded->record = stage->record;
        turing_loaded_order[turing_loaded_count] = turing_loaded_count;
        turing_loaded_count += 1u;
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = turing_loaded_order, .bytes = EMBED_SIZEOF(unsigned int),
                         .scratch = turing_loaded_scratch, .count = turing_loaded_count,
                         .order = turing_loaded_place_order);
        stage->cached = 1;
        turing_loads += 1u;
    }
    else
    {
        turing_released(content);
    }
    return ok;
}

// runs a stage's lanes on the device over its members, the records left in device memory
static int turing_run(TuringStage *stage, unsigned int *const members[3], const unsigned long long bodies[3],
                      const unsigned int *device_index, unsigned long long lanes, unsigned int *device_out,
                      EngineError *error)
{
    const CycleRecordRunRequest run = {stage->record,
                                       {members[0], members[1], members[2]},
                                       {bodies[0], bodies[1], bodies[2]},
                                       device_index,
                                       lanes,
                                       device_out,
                                       error};
    return cycle_record_run(&run) == (long)lanes;
}

// the inputs of a host check, copied back from the device. Of each member, it holds the records that the checked lanes
// read, and their count. It also holds the index into them, and the records of the device of the checked lanes. The
// first of them is lane `records_first`. `out` takes the records of the host, as many as `records`. Each part of the
// check writes the lanes it runs, and no worker takes a cell
typedef struct
{
    EngineRecordLayout layout;
    TuringWords members[3];
    unsigned long long bodies[3];
    TuringWords index;
    TuringWords records;
    TuringWords out;
    unsigned long long records_first;
} TuringCheck;

// a check in a cell of the temporary tier, cleared, its words empty. A pool that cannot meet it stops the process
static TuringCheck *turing_check_taken(void)
{
    TuringCheck *const check = (TuringCheck *)turing_cleared(1ULL, EMBED_SIZEOF(TuringCheck), 1);
    if (check == EMBED_NULL)
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "  exact_zeta_turing: the pool cannot meet a host check\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        platform_process_ended(1);
    }
    return check;
}

// a check given back with each cell it holds
static void turing_check_released(TuringCheck *check)
{
    for (unsigned int member = 0u; member < 3u; member += 1u)
    {
        turing_words_released(&check->members[member]);
    }
    turing_words_released(&check->index);
    turing_words_released(&check->records);
    turing_words_released(&check->out);
    turing_released(check);
}

// the host's run of lanes [first, end) of a check, each with its own number, against the device's records of them
static int turing_check_lanes(const TuringCheck *check, unsigned long long first, unsigned long long end)
{
    const TuringCheck &check_ref = *check;
    const unsigned long long count = end - first;
    CycleRecordHostRequest host;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &host, .bytes = EMBED_SIZEOF(host), .val = 0);
    for (unsigned int member = 0u; member < check_ref.layout.members; member += 1u)
    {
        host.in[member] = check_ref.members[member].at;
        host.bodies[member] = check_ref.bodies[member];
    }
    const unsigned long long at = (first - check_ref.records_first) * check_ref.layout.out_limbs;
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    host.layout = &check_ref.layout;
    host.index = check_ref.index.at;
    host.count = count;
    host.out = check_ref.out.at + at;
    host.error = &error;
    host.first = first;
    return (cycle_record_run_host(&host) == (long)count) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = check_ref.out.at + at, .other = check_ref.records.at + at,
                       .bytes = count * check_ref.layout.out_limbs * EMBED_SIZEOF(unsigned int)) == 0);
}

// The host checks beside the device go through a ticket ring of embedded_types behind a set of turnstiles. The main
// thread is the grantor. It takes the next ticket for each part of a check, and grants and pushes the part inside a
// pass. Each worker takes the next ticket with one fetch-add. It pops that ticket inside a pass at its own address, and
// runs the part.
//
// The main thread settles the parts in the order of their tickets. It reads the result of each part,
// then drains the turnstiles and releases the part. The parts in flight are at max one a worker, and so at max
// TURING_JOBS. Thus the place of each new ticket holds a released part.

// the parts of the ring as a shift, 2^6, and the workers at max, one part in flight to each
#define TURING_JOBS_SHIFT 6u
#define TURING_JOBS (1u << TURING_JOBS_SHIFT)

// one part of a check: the check, its lanes [first, end), and the flag that it clears where it differs. Also whether it
// is the last part of its check, and its result, which `done` publishes
typedef struct
{
    TuringCheck *check;
    unsigned long long first;
    unsigned long long end;
    int *same;
    int last_part;
    int result;
    embed_atomic_u32 done;
} TuringJob;

// the ring of the parts, its turnstiles, the part of each place, and the workers, zeros at rest
static EmbedTicketRingSlot turing_job_places[TURING_JOBS];
static EmbedTicketRing turing_job_ring;
static EmbedTurnstiles turing_job_turnstiles;
static TuringJob turing_jobs[TURING_JOBS];
static PlatformWorker turing_workers[TURING_JOBS];
static unsigned int turing_worker_count = 0u;

// the next ticket that a worker takes, and 1 while the workers run
static embed_atomic_u64 turing_job_taken;
static embed_atomic_u32 turing_job_running;

// the next ticket that the main thread grants, and the next that it settles. The main thread alone reads these
static unsigned long long turing_job_granted = 0ULL;
static unsigned long long turing_job_settled = 0ULL;

// the epoch of every stamp of the run, which the first grant sets from the clock
static embed_word turing_job_epoch = 0u;

static embed_word turing_job_stamp(unsigned long long ticket)
{
    return EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, .epoch = turing_job_epoch, .ticket = (embed_word)ticket);
}

// the work of one worker: each ticket it takes waited for until the main thread pushes it, popped inside a pass, and
// its part run. A worker that waits ends where the workers stop
static void turing_job_worker(void *context)
{
    embed_word found = 0u;
    // Explicit cast carries the address of a local of this worker as the place that its passes enter at
    const embed_atomic_uptr_value worker = (embed_atomic_uptr_value)(embed_word)&found;
    const embed_word pushed = (embed_word)(EMBED_TICKET_PUSHED_BIT >> EMBED_TICKET_FLAG_SHIFT);
    (void)context;
    for (;;)
    {
        const unsigned long long ticket =
            EMBED_CALL(embed_atomic_u64_fetch_add, EmbedAtomicU64FetchAddCfg, .word = &turing_job_taken, .value = 1u);
        EmbedTicketRingSlot *const place = &turing_job_places[ticket & (TURING_JOBS - 1u)];
        for (;;)
        {
            const embed_word word = EMBED_CALL(embed_atomic_word_load, EmbedAtomicWordLoadCfg, .word = &place->stamp);
            const embed_word flags = EMBED_CALL(embed_ticket_flags_of_stamp, EmbedTicketFlagsOfStampCfg, .stamp = word);
            if ((EMBED_CALL(embed_ticket_of_stamp, EmbedTicketOfStampCfg, .stamp = word) ==
                 ((embed_word)ticket & EMBED_TICKET_MASK)) &&
                ((flags & pushed) != 0u))
            {
                break;
            }
            if (EMBED_CALL(embed_atomic_u32_load, EmbedAtomicU32LoadCfg, .word = &turing_job_running) == 0u)
            {
                return;
            }
            platform_paused(1u);
        }
        void *job = EMBED_NULL;
        if (EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, .set = &turing_job_turnstiles,
                       .address = worker, .ring = &turing_job_ring, .stamp = turing_job_stamp(ticket), .job = &job,
                       .found_stamp = &found))
        {
            TuringJob *const part = (TuringJob *)job;
            part->result = turing_check_lanes(part->check, part->first, part->end);
            EMBED_CALL(embed_atomic_u32_store, EmbedAtomicU32StoreCfg, .word = &part->done, .value = 1u);
        }
    }
}

// the workers started on the first part: half the cores, the other half for the driver and the machine
static void turing_workers_started(void)
{
    const unsigned int cores = platform_processors();
    const unsigned int wanted = (cores > 3u) ? cores / 2u : 1u;
    EMBED_CALL(embed_ticket_ring_begin, EmbedTicketRingBeginCfg, .ring = &turing_job_ring, .slots = turing_job_places,
               .shift = TURING_JOBS_SHIFT);
    // The epoch moves every 2^32 ns, far past the life of a stamp of one part
    turing_job_epoch = (embed_word)(platform_clock_ns() >> 32u);
    EMBED_CALL(embed_atomic_u64_store, EmbedAtomicU64StoreCfg, .word = &turing_job_taken, .value = turing_job_granted);
    EMBED_CALL(embed_atomic_u32_store, EmbedAtomicU32StoreCfg, .word = &turing_job_running, .value = 1u);
    turing_worker_count = 0u;
    for (unsigned int index = 0u; index < ((wanted < TURING_JOBS) ? wanted : TURING_JOBS); index += 1u)
    {
        turing_worker_count +=
            (platform_worker_started(&turing_workers[index], turing_job_worker, EMBED_NULL) != 0) ? 1u : 0u;
    }
    if (turing_worker_count == 0u)
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "exact_zeta_turing: the system started no worker for the host checks\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        platform_process_ended(1);
    }
}

// the workers stopped and waited for, after every part settled
static void turing_workers_stopped(void)
{
    EMBED_CALL(embed_atomic_u32_store, EmbedAtomicU32StoreCfg, .word = &turing_job_running, .value = 0u);
    for (unsigned int index = 0u; index < turing_worker_count; index += 1u)
    {
        platform_worker_joined(&turing_workers[index]);
    }
    turing_worker_count = 0u;
}

// the oldest part in flight waited for, its result put in its flag, and its place released after a drain. The last
// part of a check frees the check
static void turing_settle_one(void)
{
    const unsigned long long ticket = turing_job_settled;
    TuringJob *const part = &turing_jobs[ticket & (TURING_JOBS - 1u)];
    embed_word found = 0u;
    while (EMBED_CALL(embed_atomic_u32_load, EmbedAtomicU32LoadCfg, .word = &part->done) == 0u)
    {
        platform_paused(1u);
    }
    *part->same = *part->same && part->result;
    if (!EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, .set = &turing_job_turnstiles,
                    .ring = &turing_job_ring, .stamp = turing_job_stamp(ticket), .found_stamp = &found))
    {
        *part->same = 0;
    }
    if (part->last_part)
    {
        turing_check_released(part->check);
    }
    turing_job_settled += 1ULL;
}

// the lanes a part of a check runs on one host thread, at the least
#define TURING_PART_LANES 8ULL

// the lanes [from, from + tried) of a check run on the host beside the device and beside the other checks. They run in
// parts of TURING_PART_LANES lanes or more, as many parts at once as the workers. The ring holds the check until its
// last part settles, and then frees it. This call frees a check with no lane
static void turing_dispatch(TuringCheck *check, unsigned long long from, unsigned long long tried, int *same)
{
    if (tried == 0ULL)
    {
        turing_check_released(check);
        return;
    }
    // the main thread takes the records of the host before the first part
    turing_words_released(&check->out);
    check->out = turing_words_taken(check->records.count);
    if (turing_worker_count == 0u)
    {
        turing_workers_started();
    }
    const unsigned long long threads = (turing_worker_count > 0u) ? turing_worker_count : 1ULL;
    unsigned long long part = (tried + threads - 1ULL) / threads;
    part = (part > TURING_PART_LANES) ? part : TURING_PART_LANES;
    embed_word found = 0u;
    // Explicit cast carries the address of a local of the main thread as the place that its passes enter at
    const embed_atomic_uptr_value grantor = (embed_atomic_uptr_value)(embed_word)&found;
    for (unsigned long long first = from; first < from + tried; first += part)
    {
        while (turing_job_granted - turing_job_settled >= threads)
        {
            turing_settle_one();
        }
        const unsigned long long end = (first + part < from + tried) ? first + part : from + tried;
        const unsigned long long ticket = turing_job_granted;
        TuringJob *const held = &turing_jobs[ticket & (TURING_JOBS - 1u)];
        held->check = check;
        held->first = first;
        held->end = end;
        held->same = same;
        held->last_part = (end == from + tried) ? 1 : 0;
        held->result = 0;
        EMBED_CALL(embed_atomic_u32_store, EmbedAtomicU32StoreCfg, .word = &held->done, .value = 0u);
        const embed_word stamp = turing_job_stamp(ticket);
        if (!EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, .set = &turing_job_turnstiles,
                        .address = grantor, .ring = &turing_job_ring, .stamp = stamp, .found_stamp = &found) ||
            !EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, .set = &turing_job_turnstiles,
                        .address = grantor, .ring = &turing_job_ring, .stamp = stamp, .job = held,
                        .found_stamp = &found))
        {
            {
                char error_text[512];
                VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
                mmgr_line_put(&error_line,
                              "exact_zeta_turing: the ring refused the grant or the push of a host check\n");
                platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
            }
            platform_process_ended(1);
        }
        turing_job_granted += 1ULL;
    }
}

// a check of the run that reads the flag of a host check, taken once each host check ran. Its text is a literal
typedef struct
{
    int ok;
    int *flag;
    const char *what;
} TuringDeferred;

// the deferred checks of a job at max: a job defers one to each stage that the host checks beside the device
#define TURING_DEFERRED_MAX 64u

// the deferred checks of the job, `turing_deferred_count` of them
static TuringDeferred turing_deferred[TURING_DEFERRED_MAX];
static unsigned int turing_deferred_count = 0u;

static void turing_defer(int ok, int *flag, const char *what)
{
    if (turing_deferred_count >= TURING_DEFERRED_MAX)
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "  exact_zeta_turing: a job defers more than ");
            mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(TURING_DEFERRED_MAX), 1u);
            mmgr_line_put(&error_line, " checks\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        platform_process_ended(1);
    }
    turing_deferred[turing_deferred_count].ok = ok;
    turing_deferred[turing_deferred_count].flag = flag;
    turing_deferred[turing_deferred_count].what = what;
    turing_deferred_count += 1u;
}

// every host check run out and its flag settled, then each deferred check taken
static void turing_settle(SimResults *job)
{
    const double began = turing_now();
    while (turing_job_settled < turing_job_granted)
    {
        turing_settle_one();
    }
    if (turing_worker_count != 0u)
    {
        turing_workers_stopped();
    }
    turing_check_seconds += turing_now() - began;
    for (unsigned int at = 0u; at < turing_deferred_count; at += 1u)
    {
        sim_check(job, turing_deferred[at].ok && *turing_deferred[at].flag, turing_deferred[at].what);
    }
    turing_deferred_count = 0u;
}

// `words` words of the device copied back to a cell of the host. A copy that fails gives back the cell and gives no
// words
static TuringWords turing_copy_back(const unsigned int *device, embed_word words)
{
    TuringWords host = turing_words_taken(words);
    if ((words != 0u) && (!platform_device_crossed_out(host.at, device, words * EMBED_SIZEOF(unsigned int))))
    {
        turing_words_released(&host);
    }
    return host;
}

// the records `taken` of a device array of `limbs` limbs a record, ascending, copied back side by side. Each run of
// consecutive records goes in one copy. The result is 1 where each copy matches
static int turing_gather(const unsigned int *device, unsigned int limbs, const TuringLanes &taken, TuringWords *host)
{
    turing_words_released(host);
    *host = turing_words_taken(taken.count * limbs);
    int ok = 1;
    for (unsigned long long at = 0ULL; ok && (at < taken.count);)
    {
        unsigned long long end = at + 1ULL;
        while ((end < taken.count) && (taken.at[end] == taken.at[end - 1ULL] + 1ULL))
        {
            end += 1ULL;
        }
        ok = platform_device_crossed_out(&host->at[at * limbs], device + taken.at[at] * limbs,
                                         (end - at) * limbs * EMBED_SIZEOF(unsigned int));
        at = end;
    }
    return ok;
}

// a two's complement value of `limbs` limbs, written as a signed hexadecimal integer
static void turing_hex(PlatformFile *out, const unsigned int *word, unsigned int limbs)
{
    if (limbs > TURING_VALUE_LIMBS)
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "  exact_zeta_turing: a value of ");
            mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(limbs), 1u);
            mmgr_line_put(&error_line, " limbs, past the ");
            mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(TURING_VALUE_LIMBS), 1u);
            mmgr_line_put(&error_line, " it writes at max\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        platform_process_ended(1);
    }
    unsigned int value[TURING_VALUE_LIMBS];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = value, .src = word, .bytes = limbs * EMBED_SIZEOF(unsigned int));
    const int negative = (limbs != 0u) && ((value[limbs - 1u] >> 31u) != 0u);
    if (negative)
    {
        unsigned long long carry = 1ULL;
        for (unsigned int at = 0u; at < limbs; at += 1u)
        {
            const unsigned int flipped = ~value[at];
            carry += (unsigned long long)flipped;
            value[at] = (unsigned int)carry;
            carry >>= 32u;
        }
    }
    unsigned int top = limbs;
    while ((top > 1u) && (value[top - 1u] == 0u))
    {
        top -= 1u;
    }
    mmgr_line_put(platform_file_line(out), negative ? " -" : " ");
    mmgr_line_hex(platform_file_line(out), (top != 0u) ? value[top - 1u] : 0u, 1u);
    for (unsigned int at = top - 1u; (top != 0u) && (at-- > 0u);)
    {
        mmgr_line_hex(platform_file_line(out), (embed_u64)(unsigned)(value[at]), 8u);
    }
}

// output `output` of record `lane` of a stage's records on the host, sign-extended into limbs
static TuringValue turing_output(const TuringStage *stage, const TuringWords &records, unsigned long long lane_index,
                                 unsigned int output)
{
    const DeviceRecordStep *const step = turing_place(stage, output);
    const unsigned int limbs = (step->out_bits + 31u) / 32u + 1u;
    TuringValue value;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = value.limbs, .bytes = limbs * EMBED_SIZEOF(unsigned int), .val = 0);
    value.count = limbs;
    const unsigned int *const record = &records.at[lane_index * stage->layout.out_limbs];
    for (unsigned int bit = 0u; bit < step->out_bits; bit += 1u)
    {
        const unsigned int from = step->out_offset + bit;
        value.limbs[bit / 32u] |= ((record[from / 32u] >> (from % 32u)) & 1u) << (bit % 32u);
    }
    if (((value.limbs[(step->out_bits - 1u) / 32u] >> ((step->out_bits - 1u) % 32u)) & 1u) != 0u)
    {
        for (unsigned int bit = step->out_bits; bit < 32u * limbs; bit += 1u)
        {
            value.limbs[bit / 32u] |= 1u << (bit % 32u);
        }
    }
    return value;
}

static void turing_write_output(PlatformFile *out, const TuringStage *stage, const TuringWords &records,
                                unsigned long long lane_index, unsigned int output)
{
    const TuringValue value = turing_output(stage, records, lane_index, output);
    turing_hex(out, value.limbs, value.count);
}

// the sum of output `output` over lanes [first, first + count) of the records of a stage, on the device and on the
// host, written after `key`. The result is 1 where the two agree word for word
static int turing_range(PlatformFile *out, const char *key, const TuringStage *stage,
                        const unsigned int *device_records, const TuringWords &host_records, unsigned long long first,
                        unsigned long long count, unsigned int output, EngineError *error)
{
    const DeviceRecordStep *const step = turing_place(stage, output);
    const unsigned int limbs = (step->out_bits + 40u + 31u) / 32u + 1u;
    TuringValue sum_value, host_value;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &sum_value, .bytes = EMBED_SIZEOF(sum_value), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &host_value, .bytes = EMBED_SIZEOF(host_value), .val = 0);
    unsigned int *const sum = sum_value.limbs;
    unsigned int *const host_sum = host_value.limbs;
    int same = 1;
    if (count != 0ULL)
    {
        const unsigned int out_limbs = stage->layout.out_limbs;
        const CycleRecordSumRequest device = {device_records + first * out_limbs,
                                              count,
                                              count,
                                              out_limbs,
                                              step->out_offset,
                                              step->out_bits,
                                              limbs,
                                              sum,
                                              error};
        const CycleRecordSumRequest host = {host_records.at + first * out_limbs,
                                            count,
                                            count,
                                            out_limbs,
                                            step->out_offset,
                                            step->out_bits,
                                            limbs,
                                            host_sum,
                                            error};
        same = (cycle_record_sum(&device) != CYCLE_ERROR) && (cycle_record_sum_host(&host) != CYCLE_ERROR) &&
               (EMBED_CALL(memor.cmp, MemoriaCfg, .src = sum, .other = host_sum,
                           .bytes = limbs * EMBED_SIZEOF(unsigned int)) == 0);
    }
    mmgr_line_put(platform_file_line(out), key);
    turing_hex(out, sum, limbs);
    mmgr_line_put(platform_file_line(out), "\n");
    return same;
}

// a stage's program, where the process does not cache it
static void turing_release(TuringStage *stage)
{
    turing_program_released(stage);
    turing_released(stage->shared);
    stage->shared = EMBED_NULL;
    stage->shared_count = 0ULL;
    if (stage->cached)
    {
        return;
    }
    if (stage->record != EMBED_NULL)
    {
        cycle_record_release(stage->record);
    }
    key_schedule_record_release(&stage->layout);
    keymath_record_release(&stage->key);
}

// device memory the run owns, zeroed, freed at its end. A run that takes more than TURING_OWNED_MAX of them stops the
// process
static unsigned int *turing_alloc(TuringOwned *owned, embed_word words)
{
    unsigned int *device = EMBED_NULL;
    if ((!platform_device_room_taken((words + 1u) * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, 1,
                                     (void **)&device)) ||
        (!platform_device_filled(device, (unsigned char)(0), (words + 1u) * EMBED_SIZEOF(unsigned int))))
    {
        return EMBED_NULL;
    }
    if (owned->count >= TURING_OWNED_MAX)
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "  exact_zeta_turing: a run takes more than ");
            mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(TURING_OWNED_MAX), 1u);
            mmgr_line_put(&error_line, " parts of the device's memory\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        platform_process_ended(1);
    }
    owned->device[owned->count] = device;
    owned->count += 1u;
    return device;
}

// a device copy of `count` words of the host, in memory the run owns
static unsigned int *turing_upload_words(TuringOwned *owned, const unsigned int *host, unsigned long long count)
{
    unsigned int *const device = turing_alloc(owned, (embed_word)count);
    if ((device != EMBED_NULL) && (count != 0ULL) &&
        (!platform_device_crossed_into(device, host, count * EMBED_SIZEOF(unsigned int))))
    {
        return EMBED_NULL;
    }
    return device;
}

static unsigned int *turing_upload(TuringOwned *owned, const TuringWords &host)
{
    return turing_upload_words(owned, host.at, host.count);
}

// no words: the index of a run whose lanes each read their own record
static const TuringWords turing_no_words = {EMBED_NULL, 0ULL};

// the order of two lane numbers, for memor.sort
static int turing_lane_order(const void *left, const void *right)
{
    const unsigned long long one = *(const unsigned long long *)left;
    const unsigned long long other = *(const unsigned long long *)right;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// The place of `lane` in the ascending lane numbers `taken`, found by halves, or `taken.count` where it is not in them
static unsigned long long turing_lane_found(const TuringLanes &taken, unsigned long long lane_index)
{
    unsigned long long low = 0ULL;
    unsigned long long high = taken.count;
    while (low < high)
    {
        const unsigned long long middle = low + (high - low) / 2ULL;
        if (taken.at[middle] < lane_index)
        {
            low = middle + 1ULL;
        }
        else
        {
            high = middle;
        }
    }
    return ((low < taken.count) && (taken.at[low] == lane_index)) ? low : taken.count;
}

// the check of the host of lanes [from, from + tried) of the run of a stage, beside the next runs of the device. Of
// each member, it copies back alone the records that those lanes read. It takes the index to their places in the copy.
//
// A record that a lane names past the end of its member stays past the end of the copy. The lane is zero on both.
// With no index, a lane reads its own record, and the checked lanes start at 0. The result is 1 where the copies match
static int turing_check_range(const TuringStage *stage, unsigned int *const members[3],
                              const unsigned long long bodies[3], const TuringWords &index, unsigned long long from,
                              unsigned long long tried, const unsigned int *device_out, int *same)
{
    // the ring frees the check when its last part settles, and this call frees it where it dispatches no part
    TuringCheck *const check = turing_check_taken();
    check->layout = stage->layout;
    check->records_first = from;
    const int indexed = (index.count != 0ULL);
    check->index = turing_words_taken(indexed ? (from + tried) * stage->members : 0ULL);
    int ok = indexed ? 1 : (from == 0ULL);
    for (unsigned int member = 0u; ok && (member < stage->members); member += 1u)
    {
        // The lanes read at max `tried` records of the member, and one record where they read none. The count of
        // `taken` falls to the records they read
        TuringLanes taken = turing_lanes_taken(tried + 1ULL);
        taken.count = 0ULL;
        if (!indexed)
        {
            const unsigned long long first =
                (bodies[member] == 1ULL) ? 1ULL : ((tried < bodies[member]) ? tried : bodies[member]);
            for (unsigned long long body = 0ULL; body < first; body += 1ULL)
            {
                taken.at[taken.count] = body;
                taken.count += 1ULL;
            }
        }
        else
        {
            for (unsigned long long lane_index = from; lane_index < from + tried; lane_index += 1ULL)
            {
                const unsigned long long body = index.at[lane_index * stage->members + member];
                if (body < bodies[member])
                {
                    taken.at[taken.count] = body;
                    taken.count += 1ULL;
                }
            }
            TuringLanes scratch = turing_lanes_taken(taken.count);
            (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = taken.at, .bytes = EMBED_SIZEOF(unsigned long long),
                             .scratch = scratch.at, .count = (embed_word)taken.count, .order = turing_lane_order);
            turing_lanes_released(&scratch);
            // each lane number once: a number that equals the one before it drops out
            unsigned long long retained = 0ULL;
            for (unsigned long long at = 0ULL; at < taken.count; at += 1ULL)
            {
                if ((retained == 0ULL) || (taken.at[at] != taken.at[retained - 1ULL]))
                {
                    taken.at[retained] = taken.at[at];
                    retained += 1ULL;
                }
            }
            taken.count = retained;
            for (unsigned long long lane_index = from; lane_index < from + tried; lane_index += 1ULL)
            {
                const unsigned long long body = index.at[lane_index * stage->members + member];
                // Explicit cast narrows the place in the copy, below `tried + 1`, to the width of the index
                check->index.at[lane_index * stage->members + member] = (unsigned int)turing_lane_found(taken, body);
            }
        }
        if (taken.count == 0ULL)
        {
            taken.at[0] = 0ULL;
            taken.count = 1ULL;
        }
        ok = turing_gather(members[member], stage->in_limbs[member], taken, &check->members[member]);
        check->bodies[member] = taken.count;
        turing_lanes_released(&taken);
    }
    if (ok)
    {
        check->records = turing_copy_back(device_out + from * stage->layout.out_limbs,
                                          (embed_word)(tried * stage->layout.out_limbs));
    }
    ok = ok && (check->records.count != 0ULL);
    if (ok)
    {
        turing_dispatch(check, from, tried, same);
    }
    else
    {
        turing_check_released(check);
    }
    return ok;
}

// a run of a stage over `lanes` lanes on the device, with its members wired by `index` where it is not empty. The host
// runs its first `checked` lanes against the records of the device, beside the next runs of the device. It runs as
// many again from lane `also` where it is not 0.
// The result is 1 where the run matches. `same` stays 0 once a check differs, and turing_settle settles it
static int turing_sweep(TuringStage *stage, unsigned int *const members[3], const unsigned long long bodies[3],
                        const TuringWords &index, unsigned long long lanes, unsigned int *device_out,
                        unsigned long long checked, EngineError *error, int *same, unsigned long long also = 0ULL)
{
    if (lanes == 0ULL)
    {
        return 1;
    }
    // the index lives for the run alone
    unsigned int *device_index = EMBED_NULL;
    int ok = (index.count == 0ULL) ||
             ((platform_device_room_taken(index.count * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, 1,
                                          (void **)&device_index)) &&
              (platform_device_crossed_into(device_index, index.at, index.count * EMBED_SIZEOF(unsigned int))));
    ok = ok && turing_run(stage, members, bodies, device_index, lanes, device_out, error);
    if (device_index != EMBED_NULL)
    {
        platform_device_given(device_index, platform_place_g_program_owner);
    }
    const double began = turing_now();
    const unsigned long long wanted = (stage->swept == 0u) ? checked : 1ULL;
    const unsigned long long tried = (wanted < lanes) ? wanted : lanes;
    stage->swept += 1u;
    ok = ok && turing_check_range(stage, members, bodies, index, 0ULL, tried, device_out, same);
    if (ok && (also != 0ULL) && (also < lanes))
    {
        const unsigned long long more = (tried < lanes - also) ? tried : lanes - also;
        ok = turing_check_range(stage, members, bodies, index, also, more, device_out, same);
    }
    *same = *same && ok;
    turing_check_seconds += turing_now() - began;
    return ok;
}

// a stage's shared record on the device, its `count` parameters set first
static unsigned int *turing_shared(TuringOwned *owned, TuringStage *stage, const long long *params, unsigned int count)
{
    for (unsigned int at = 0u; (at < count) && (at < stage->param_count); at += 1u)
    {
        const unsigned long long magnitude =
            (params[at] < 0) ? (unsigned long long)(-params[at]) : (unsigned long long)params[at];
        turing_put_small(stage, stage->params[at], magnitude, (params[at] < 0) ? -1 : 1);
    }
    return turing_upload_words(owned, stage->shared, stage->shared_count);
}

// A stage's shared records on the device, `record_count` of them, in order: a lane reads the one its index names.
// Record r takes the `per_record` parameters from `params[r * per_record]`
static unsigned int *turing_shared_records(TuringOwned *owned, TuringStage *stage, const long long *params,
                                           unsigned long long record_count, unsigned int per_record)
{
    // the records one after another, in a cell of the temporary tier that the call gives back once the device holds
    // them
    const unsigned long long count = record_count * stage->shared_count;
    unsigned int *const records = (unsigned int *)turing_cleared(count, EMBED_SIZEOF(unsigned int), 1);
    if (records == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    for (unsigned long long record = 0ULL; record < record_count; record += 1ULL)
    {
        for (unsigned int at = 0u; (at < per_record) && (at < stage->param_count); at += 1u)
        {
            const long long value = params[record * per_record + at];
            turing_put_small(stage, stage->params[at],
                             (value < 0) ? (unsigned long long)(-value) : (unsigned long long)value,
                             (value < 0) ? -1 : 1);
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &records[record * stage->shared_count], .src = stage->shared,
                   .bytes = stage->shared_count * EMBED_SIZEOF(unsigned int));
    }
    unsigned int *const device = turing_upload_words(owned, records, count);
    turing_released(records);
    return device;
}

// Sums of output `output` over each run of `group` records, to the host, each as a signed 64-bit value. `values` takes
// `count / group` of them
static void turing_group_sums(const TuringStage *stage, const unsigned int *device_records, unsigned long long count,
                              unsigned long long group, unsigned int output, unsigned int sum_limbs, EngineError *error,
                              int *ok, long long *values)
{
    const DeviceRecordStep *const place = turing_place(stage, output);
    TuringWords sums = turing_words_taken((count / group) * sum_limbs);
    const CycleRecordSumRequest request = {
        device_records, count,   group, stage->layout.out_limbs, place->out_offset, place->out_bits,
        sum_limbs,      sums.at, error};
    *ok = *ok && (count == 0ULL || cycle_record_sum(&request) != CYCLE_ERROR);
    for (unsigned long long at = 0ULL; at < count / group; at += 1ULL)
    {
        // Explicit cast takes the two low limbs of the sum as a two's complement 64-bit value
        values[at] = (long long)(((unsigned long long)sums.at[at * sum_limbs + 1u] << 32u) | sums.at[at * sum_limbs]);
    }
    turing_words_released(&sums);
}

// the fold of each group of `group` expansions into one expansion a group, by sums of three. Each is record
// `map[g * group + member_at]` of `records`, or `zero`, the last record of the array, where a position is empty.
// Returns the array of one a group. The groups are `sets` runs of as many each, and the code checks the lanes of each
// run
static unsigned int *turing_fold(TuringOwned *owned, TuringStage *fold, unsigned int *records, unsigned long long zero,
                                 const TuringWords &map, unsigned long long groups, unsigned long long group,
                                 unsigned long long checked, EngineError *error, int *same, int *ok,
                                 unsigned int sets = 1u)
{
    unsigned int *current = records;
    unsigned long long current_zero = zero;
    const unsigned int limbs = fold->layout.out_limbs;
    // After the first fold, the map of each next fold takes record `at` to position `at`
    int identity = 0;
    unsigned long long map_count = map.count;
    while (*ok && (group > 1ULL || map_count != groups))
    {
        const unsigned long long next = (group + 2ULL) / 3ULL;
        const unsigned long long lanes = groups * next;
        TuringWords index = turing_words_taken(3ULL * lanes);
        for (unsigned long long g = 0ULL; g < groups; g += 1ULL)
        {
            for (unsigned long long j = 0ULL; j < next; j += 1ULL)
            {
                for (unsigned long long t = 0ULL; t < 3ULL; t += 1ULL)
                {
                    const unsigned long long member_at = 3ULL * j + t;
                    const unsigned long long place = g * group + member_at;
                    // Explicit cast narrows a record number, below the records of the array, to the width of the index
                    index.at[3ULL * (g * next + j) + t] =
                        (unsigned int)((member_at < group) ? (identity ? place : map.at[place]) : current_zero);
                }
            }
        }
        unsigned int *const out = turing_alloc(owned, (embed_word)((lanes + 1ULL) * limbs));
        unsigned int *const members[3] = {current, current, current};
        const unsigned long long bodies[3] = {current_zero + 1ULL, current_zero + 1ULL, current_zero + 1ULL};
        *ok = (out != EMBED_NULL) && turing_sweep(fold, members, bodies, index, lanes, out, checked, error, same,
                                                  (sets > 1u) ? (groups / sets) * next : 0ULL);
        turing_words_released(&index);
        current = out;
        current_zero = lanes;
        group = next;
        identity = 1;
        map_count = lanes;
    }
    return current;
}

// the largest |a - b| over `points` lanes, a and b output `output` of two stages' records, as limbs, and the lane it
// falls at after them
static TuringValue turing_widest(const TuringStage *stage_a, const TuringWords &records_a, const TuringStage *stage_b,
                                 const TuringWords &records_b, unsigned int output, unsigned long long points)
{
    unsigned long long widest_at = 0ULL;
    TuringValue widest;
    widest.count = 0u;
    for (unsigned long long lane_index = 0ULL; lane_index < points; lane_index += 1ULL)
    {
        const TuringValue a = turing_output(stage_a, records_a, lane_index, output);
        const TuringValue b = turing_output(stage_b, records_b, lane_index, output);
        const unsigned int limbs = (a.count > b.count) ? a.count : b.count;
        TuringValue d;
        d.count = limbs;
        long long borrow = 0;
        for (unsigned int at = 0u; at < limbs; at += 1u)
        {
            const long long left =
                (long long)((at < a.count) ? a.limbs[at] : ((a.limbs[a.count - 1u] >> 31u) ? 0xFFFFFFFFu : 0u));
            const long long right =
                (long long)((at < b.count) ? b.limbs[at] : ((b.limbs[b.count - 1u] >> 31u) ? 0xFFFFFFFFu : 0u));
            long long v = left - right - borrow;
            borrow = (v < 0) ? 1 : 0;
            d.limbs[at] = (unsigned int)(v & 0xFFFFFFFFLL);
        }
        if (d.limbs[limbs - 1u] >> 31u)
        {
            unsigned long long carry = 1ULL;
            for (unsigned int at = 0u; at < limbs; at += 1u)
            {
                carry += (unsigned long long)(~d.limbs[at] & 0xFFFFFFFFu);
                d.limbs[at] = (unsigned int)carry;
                carry >>= 32u;
            }
        }
        int larger = (widest.count == 0u);
        for (unsigned int at = limbs; !larger && (at-- > 0u);)
        {
            const unsigned int w = (at < widest.count) ? widest.limbs[at] : 0u;
            if (d.limbs[at] != w)
            {
                larger = (d.limbs[at] > w);
                break;
            }
        }
        if (larger)
        {
            widest = d;
            widest_at = lane_index;
        }
    }
    // the lane of the widest, last, past its limbs
    widest.limbs[widest.count] = (unsigned int)widest_at;
    widest.count += 1u;
    return widest;
}

// the circular distance of boxes a and b among `boxes`
static unsigned long long turing_apart(unsigned long long a, unsigned long long b, unsigned long long boxes)
{
    const unsigned long long d = (a > b) ? (a - b) : (b - a);
    return (d < boxes - d) ? d : boxes - d;
}

// the stages of the multiple evaluation, and the boxes of a level at max as a power of two
#define TURING_OS_STAGES 10u
#define TURING_LEVELS_MAX 64u

// the steps of each stage of the multiple evaluation, in the order of its stages
typedef struct
{
    unsigned int steps[TURING_OS_STAGES];
    unsigned int count;
} TuringOsReport;

// the pairs of a box: their count, and the first five, the ones its fold reads
typedef struct
{
    unsigned int count;
    unsigned int first[5];
} TuringBoxPairs;

// The sources that each target of a level interacts with, by the circular distance Delta from -5 to 5. Where
// `targets` is EMBED_NULL, the call counts the pairs of each Delta into `counts`. Otherwise it puts each pair after the
// `filled[d]` already put, at the place of Delta d
static void turing_interactions(unsigned int level, const TuringSigned &multipole_map, unsigned long long counts[11],
                                TuringLanes *targets, TuringLanes *sources, unsigned long long filled[11])
{
    const unsigned long long boxes = 1ULL << level;
    for (unsigned long long target = 0ULL; target < boxes; target += 1ULL)
    {
        // a target's list holds at max eight sources at level 3, and ten below it
        unsigned long long list[10];
        unsigned int listed = 0u;
        if (level == 3u)
        {
            for (unsigned long long source = 0ULL; source < boxes; source += 1ULL)
            {
                if (turing_apart(source, target, boxes) >= 3ULL)
                {
                    list[listed] = source;
                    listed += 1u;
                }
            }
        }
        else
        {
            const unsigned long long parents = boxes / 2ULL;
            for (long long shift = -2; shift <= 2; shift += 1)
            {
                const unsigned long long parent =
                    (unsigned long long)(((long long)(target / 2ULL) + shift + (long long)parents) %
                                         (long long)parents);
                for (unsigned long long child = 2ULL * parent; child < 2ULL * parent + 2ULL; child += 1ULL)
                {
                    if (turing_apart(child, target, boxes) >= 3ULL)
                    {
                        list[listed] = child;
                        listed += 1u;
                    }
                }
            }
        }
        for (unsigned int at = 0u; at < listed; at += 1u)
        {
            const unsigned long long source = list[at];
            if (multipole_map.at[source] < 0)
            {
                continue;
            }
            long long delta = (long long)((target + boxes - source) % boxes);
            if (delta > (long long)(boxes / 2ULL))
            {
                delta -= (long long)boxes;
            }
            const unsigned int d = (unsigned int)(delta + 5);
            if (targets == EMBED_NULL)
            {
                counts[d] += 1ULL;
            }
            else
            {
                targets[d].at[filled[d]] = target;
                sources[d].at[filled[d]] = source;
                filled[d] += 1ULL;
            }
        }
    }
}

// the multiple evaluation. It takes `sets` sets of pole records, each nu of them with a zero record after, and the
// poles of each set at the same places. It puts the sum at each point of the cell for each set into the returned
// array. Set s is at records s P to (s + 1) P - 1, arranged as `values`.
// The sets share the tree, its lists and its twiddles, and run in one run a stage, set after set. Each run checks the
// first lanes of the first set and of the last
static unsigned int *turing_os(SimResults *job, TuringOwned *owned, unsigned long long nu, unsigned int p,
                               unsigned int beta, unsigned int order, unsigned long long checked,
                               const TuringOsConstants &os, TuringStage *pole, unsigned int *device_pole,
                               TuringExpansion *values, TuringOsReport *report, EngineError *error, int *same,
                               unsigned int sets = 1u)
{
    const unsigned long long points = 1ULL << p;
    const unsigned long long width = 1ULL << beta;
    const unsigned long long leaves = points >> beta;
    const unsigned int top = p - beta;
    const unsigned long long poles = nu + 1ULL;
    // the lane where a run of `per` lanes a set starts its last set, checked beside the first; 0 with one set
    const unsigned long long last_set = sets - 1u;
#define TURING_ALSO(per) (last_set * (per))
    int ok = (top >= 3u) && (beta >= 2u);
    sim_check(job, ok, "the cell contains three levels of boxes or more");

    TuringStage below, p2m, fold, m2m, m2l, l2l, near, eval, twiddle, fft;
    turing_open_stage(&below, "below", 2u);
    turing_open_stage(&p2m, "leaf multipole", 2u);
    turing_open_stage(&fold, "fold", 3u);
    turing_open_stage(&m2m, "multipole shift", 2u);
    turing_open_stage(&m2l, "multipole to local", 2u);
    turing_open_stage(&l2l, "local shift", 3u);
    turing_open_stage(&near, "near field", 2u);
    turing_open_stage(&eval, "evaluation", 3u);
    turing_open_stage(&twiddle, "twiddle", 1u);
    turing_open_stage(&fft, "transform", 3u);
    TuringStage *const stages[10] = {&below, &p2m, &fold, &m2m, &m2l, &l2l, &near, &eval, &twiddle, &fft};

    TuringExpansion expansion;
    unsigned int near_limbs = 0u;
    if (ok)
    {
        (void)turing_built(&below, [&below, &beta, &pole]() { turing_below_build(&below, beta, pole); });
        turing_seal(&below);
        below.in_limbs[0] = pole->layout.out_limbs;
        below.in_limbs[1] = (unsigned int)below.shared_count;
        ok = turing_load(job, &below, error);
    }
    if (ok)
    {
        (void)turing_built(
            &p2m, [&beta, &order, &os, &p, &p2m, &pole]() { turing_p2m_build(&p2m, p, beta, order, pole, os); });
        turing_seal(&p2m);
        p2m.in_limbs[0] = pole->layout.out_limbs;
        p2m.in_limbs[1] = (unsigned int)p2m.shared_count;
        ok = turing_load(job, &p2m, error);
        expansion = turing_expansion_of(&p2m);
    }
    if (ok)
    {
        (void)turing_built(&fold, [&expansion, &fold]() { turing_fold_build(&fold, expansion); });
        fold.in_limbs[0] = fold.in_limbs[1] = fold.in_limbs[2] = expansion.out_limbs;
        ok = turing_load(job, &fold, error) && turing_same_expansion(turing_expansion_of(&fold), expansion);
    }
    if (ok)
    {
        (void)turing_built(&m2m, [&expansion, &m2m, &os]() { turing_m2m_build(&m2m, expansion, os); });
        turing_seal(&m2m);
        m2m.in_limbs[0] = expansion.out_limbs;
        m2m.in_limbs[1] = (unsigned int)m2m.shared_count;
        ok = turing_load(job, &m2m, error) && turing_same_expansion(turing_expansion_of(&m2m), expansion);
    }
    if (ok)
    {
        (void)turing_built(&m2l, [&expansion, &m2l, &os]() { turing_m2l_build(&m2l, expansion, os); });
        turing_seal(&m2l);
        m2l.in_limbs[0] = expansion.out_limbs;
        m2l.in_limbs[1] = (unsigned int)m2l.shared_count;
        ok = turing_load(job, &m2l, error) && turing_same_expansion(turing_expansion_of(&m2l), expansion);
    }
    if (ok)
    {
        (void)turing_built(&l2l, [&expansion, &l2l, &os]() { turing_l2l_build(&l2l, expansion, os); });
        turing_seal(&l2l);
        l2l.in_limbs[0] = l2l.in_limbs[1] = expansion.out_limbs;
        l2l.in_limbs[2] = (unsigned int)l2l.shared_count;
        ok = turing_load(job, &l2l, error) && turing_same_expansion(turing_expansion_of(&l2l), expansion);
    }
    if (ok)
    {
        (void)turing_built(&near, [&near, &os, &p, &pole]() { turing_near_build(&near, p, pole, os); });
        turing_seal(&near);
        near.in_limbs[0] = pole->layout.out_limbs;
        near.in_limbs[1] = (unsigned int)near.shared_count;
        ok = turing_load(job, &near, error);
    }
    if (ok)
    {
        const unsigned int widest = (turing_place(&near, 0u)->out_bits > turing_place(&near, 1u)->out_bits)
                                        ? turing_place(&near, 0u)->out_bits
                                        : turing_place(&near, 1u)->out_bits;
        near_limbs = (widest + 24u + 31u) / 32u + 1u;
        (void)turing_built(&eval, [&beta, &eval, &expansion, &near_limbs, &os, &p]() {
            turing_eval_build(&eval, p, beta, expansion, 32u * near_limbs, os);
        });
        turing_seal(&eval);
        eval.in_limbs[0] = expansion.out_limbs;
        eval.in_limbs[1] = 2u * near_limbs;
        eval.in_limbs[2] = (unsigned int)eval.shared_count;
        ok = turing_load(job, &eval, error);
        *values = turing_expansion_of(&eval);
    }
    if (ok)
    {
        (void)turing_built(&twiddle, [&os, &p, &twiddle]() { turing_twiddle_build(&twiddle, p, os); });
        turing_seal(&twiddle);
        twiddle.in_limbs[0] = (unsigned int)twiddle.shared_count;
        ok = turing_load(job, &twiddle, error);
    }
    if (ok)
    {
        (void)turing_built(&fft, [&fft, &twiddle, &values]() { turing_fft_build(&fft, *values, &twiddle); });
        fft.in_limbs[0] = fft.in_limbs[1] = values->out_limbs;
        fft.in_limbs[2] = twiddle.layout.out_limbs;
        ok = turing_load(job, &fft, error) && turing_same_expansion(turing_expansion_of(&fft), *values);
    }
    sim_check(job, ok, "the multiple evaluation's programs load, every expansion arranged alike");
    const unsigned int limbs = ok ? expansion.out_limbs : 0u;

    // the poles below each leaf boundary b W, b from 0, with the leaf of the frequency 0 first. That goes up to the
    // leaf past `pos_nu = (2 nu + 1) ln nu <= (2 nu + 1) 0.7 log2(2 nu)`, and two leaves short of P/2 at max.
    // That places the near field of each pole off the far side of the circle. The count of the device places each pole
    // below the last boundary, and the leaves end at the first boundary with each pole below it
    unsigned int bits = 0u;
    while ((nu >> bits) != 0ULL)
    {
        bits += 1u;
    }
    const unsigned long long reach = ((2ULL * nu + 1ULL) * bits * 7ULL) / 10ULL + 1ULL;
    unsigned long long boundaries = reach / width + 2ULL;
    if (boundaries > leaves / 2ULL - 2ULL)
    {
        boundaries = leaves / 2ULL - 2ULL;
    }
    // the count of poles below each boundary, `boundaries + 1` of them where the run holds
    TuringSigned below_count = {EMBED_NULL, 0ULL};
    if (ok)
    {
        const unsigned long long lanes = (boundaries + 1ULL) * nu;
        TuringWords index = turing_words_taken(2ULL * lanes);
        for (unsigned long long lane_index = 0ULL; lane_index < lanes; lane_index += 1ULL)
        {
            // Explicit cast narrows a pole number, below nu, to the width of the index
            index.at[2ULL * lane_index] = (unsigned int)(lane_index % nu);
        }
        unsigned int *const out = turing_alloc(owned, (embed_word)(lanes * below.layout.out_limbs));
        const long long below_params[1] = {(long long)nu};
        unsigned int *const shared = turing_shared(owned, &below, below_params, 1u);
        unsigned int *const members[3] = {device_pole, shared, EMBED_NULL};
        const unsigned long long bodies[3] = {poles, 1ULL, 0ULL};
        ok = (shared != EMBED_NULL) && (out != EMBED_NULL) &&
             turing_sweep(&below, members, bodies, index, lanes, out, checked, error, same);
        turing_words_released(&index);
        below_count = turing_signed_taken(lanes / nu, 0);
        turing_group_sums(&below, out, lanes, nu, 0u, 2u, error, &ok, below_count.at);
        ok = ok && (below_count.count == boundaries + 1ULL) && (below_count.at[boundaries] == (long long)nu);
        for (unsigned long long b = 1ULL; ok && (b < boundaries); b += 1ULL)
        {
            if (below_count.at[b] == (long long)nu)
            {
                boundaries = b;
            }
        }
    }
    sim_check(job, ok, "every pole falls in a leaf the multiple evaluation arranges");

    // the leaves' multipoles: lane (leaf, position) over the leaves that contain poles
    TuringLanes source_leaf = turing_lanes_taken(ok ? boundaries : 0ULL);
    source_leaf.count = 0ULL;
    unsigned long long poles_per_leaf = 1ULL;
    for (unsigned long long r = 0ULL; ok && (r < boundaries); r += 1ULL)
    {
        const unsigned long long in_range = (unsigned long long)(below_count.at[r + 1ULL] - below_count.at[r]);
        if (in_range != 0ULL)
        {
            source_leaf.at[source_leaf.count] = r;
            source_leaf.count += 1ULL;
            poles_per_leaf = (in_range > poles_per_leaf) ? in_range : poles_per_leaf;
        }
    }
    // Of each level, the map of its boxes to their multipoles, -1 where a box holds none. Then the array of its
    // multipoles and their count
    ok = ok && (top < TURING_LEVELS_MAX);
    TuringSigned multipole_map[TURING_LEVELS_MAX];
    unsigned int *multipole[TURING_LEVELS_MAX];
    unsigned long long multipole_count[TURING_LEVELS_MAX];
    for (unsigned int level = 0u; level < TURING_LEVELS_MAX; level += 1u)
    {
        multipole_map[level].at = EMBED_NULL;
        multipole_map[level].count = 0ULL;
        multipole[level] = EMBED_NULL;
        multipole_count[level] = 0ULL;
    }
    if (ok)
    {
        const unsigned long long per = source_leaf.count * poles_per_leaf;
        const unsigned long long lanes = sets * per;
        TuringWords index = turing_words_taken(2ULL * lanes);
        for (unsigned long long set = 0ULL; set < sets; set += 1ULL)
        {
            for (unsigned long long leaf = 0ULL; leaf < source_leaf.count; leaf += 1ULL)
            {
                const unsigned long long r = source_leaf.at[leaf];
                const unsigned long long first = (unsigned long long)below_count.at[r];
                const unsigned long long in_range = (unsigned long long)below_count.at[r + 1ULL] - first;
                for (unsigned long long position = 0ULL; position < poles_per_leaf; position += 1ULL)
                {
                    index.at[2ULL * (set * per + leaf * poles_per_leaf + position)] =
                        (unsigned int)(set * poles + ((position < in_range) ? first + position : nu));
                }
            }
        }
        unsigned int *const shared = turing_shared(owned, &p2m, EMBED_NULL, 0u);
        unsigned int *const out = turing_alloc(owned, (embed_word)((lanes + 1ULL) * limbs));
        unsigned int *const members[3] = {device_pole, shared, EMBED_NULL};
        const unsigned long long bodies[3] = {sets * poles, 1ULL, 0ULL};
        ok = (shared != EMBED_NULL) && (out != EMBED_NULL) &&
             turing_sweep(&p2m, members, bodies, index, lanes, out, checked, error, same, TURING_ALSO(per));
        turing_words_released(&index);
        TuringWords map = turing_words_taken(lanes);
        for (unsigned long long at = 0ULL; at < lanes; at += 1ULL)
        {
            // Explicit cast narrows a lane number, below the lanes of the run, to the width of the map
            map.at[at] = (unsigned int)at;
        }
        multipole[top] = (poles_per_leaf == 1ULL) ? out
                                                  : turing_fold(owned, &fold, out, lanes, map, sets * source_leaf.count,
                                                                poles_per_leaf, checked, error, same, &ok, sets);
        turing_words_released(&map);
        multipole_count[top] = source_leaf.count;
        multipole_map[top] = turing_signed_taken(leaves, -1);
        for (unsigned long long leaf = 0ULL; leaf < source_leaf.count; leaf += 1ULL)
        {
            multipole_map[top].at[leaves / 2ULL + source_leaf.at[leaf]] = (long long)leaf;
        }
    }
    turing_lanes_released(&source_leaf);
    sim_check(job, ok, "the leaves' multipoles are summed on the device");

    // up the tree. Each box with poles goes to the center of its parent, the lower children in one run and the upper
    // in another. A fold sums the two of each parent
    for (unsigned int level = top - 1u; ok && (level >= 3u) && (level < top); level -= 1u)
    {
        const unsigned long long boxes = 1ULL << level;
        const TuringSigned &children = multipole_map[level + 1u];
        // A level holds at max one parent a box, and one child a side of each box. `side_child[side]` holds the
        // multipole of each child of that side
        TuringLanes parents = turing_lanes_taken(boxes);
        parents.count = 0ULL;
        TuringWords side_child[2] = {turing_words_taken(boxes), turing_words_taken(boxes)};
        side_child[0].count = 0ULL;
        side_child[1].count = 0ULL;
        for (unsigned long long box = 0ULL; box < boxes; box += 1ULL)
        {
            if ((children.at[2ULL * box] >= 0) || (children.at[2ULL * box + 1ULL] >= 0))
            {
                parents.at[parents.count] = box;
                parents.count += 1ULL;
            }
            for (unsigned int side = 0u; side < 2u; side += 1u)
            {
                if (children.at[2ULL * box + side] >= 0)
                {
                    // Explicit cast narrows a multipole number, below the multipoles of the level, to the index width
                    side_child[side].at[side_child[side].count] = (unsigned int)children.at[2ULL * box + side];
                    side_child[side].count += 1ULL;
                }
            }
        }
        // the lower children's lanes first, then the upper's, each reading the shared record of its side, set after set
        const unsigned long long lower_count = side_child[0].count;
        const unsigned long long shifted = lower_count + side_child[1].count;
        const unsigned long long child_count = multipole_count[level + 1u];
        TuringWords index = turing_words_taken(2ULL * sets * shifted);
        unsigned long long placed = 0ULL;
        for (unsigned long long set = 0ULL; set < sets; set += 1ULL)
        {
            for (unsigned int side = 0u; side < 2u; side += 1u)
            {
                for (unsigned long long at = 0ULL; at < side_child[side].count; at += 1ULL)
                {
                    index.at[placed] = (unsigned int)(set * child_count + side_child[side].at[at]);
                    index.at[placed + 1ULL] = side;
                    placed += 2ULL;
                }
            }
        }
        turing_words_released(&side_child[0]);
        turing_words_released(&side_child[1]);
        const long long params[4] = {(long long)(1ULL << (level + 1u)), -1, (long long)(1ULL << (level + 1u)), 1};
        unsigned int *const shared = turing_shared_records(owned, &m2m, params, 2ULL, 2u);
        unsigned int *const out = turing_alloc(owned, (embed_word)((sets * shifted + 1ULL) * limbs));
        unsigned int *const members[3] = {multipole[level + 1u], shared, EMBED_NULL};
        const unsigned long long bodies[3] = {sets * child_count + 1ULL, 2ULL, 0ULL};
        ok =
            (shared != EMBED_NULL) && (out != EMBED_NULL) &&
            turing_sweep(&m2m, members, bodies, index, sets * shifted, out, checked, error, same, TURING_ALSO(shifted));
        turing_words_released(&index);
        // each parent's lower and upper shifted multipoles, where it has them, folded to one, set after set
        TuringWords map = turing_words_taken(2ULL * sets * parents.count);
        for (unsigned long long at = 0ULL; at < map.count; at += 1ULL)
        {
            // Explicit cast narrows the zero record, the last of the run, to the width of the map
            map.at[at] = (unsigned int)(sets * shifted);
        }
        multipole_map[level] = turing_signed_taken(boxes, -1);
        for (unsigned long long set = 0ULL; set < sets; set += 1ULL)
        {
            unsigned long long lower_at = set * shifted, upper_at = set * shifted + lower_count;
            for (unsigned long long at = 0ULL; at < parents.count; at += 1ULL)
            {
                const unsigned long long box = parents.at[at];
                const unsigned long long position = 2ULL * (set * parents.count + at);
                if (children.at[2ULL * box] >= 0)
                {
                    map.at[position] = (unsigned int)lower_at;
                    lower_at += 1ULL;
                }
                if (children.at[2ULL * box + 1ULL] >= 0)
                {
                    map.at[position + 1ULL] = (unsigned int)upper_at;
                    upper_at += 1ULL;
                }
                multipole_map[level].at[box] = (long long)at;
            }
        }
        multipole[level] = ok ? turing_fold(owned, &fold, out, sets * shifted, map, sets * parents.count, 2ULL, checked,
                                            error, same, &ok, sets)
                              : EMBED_NULL;
        turing_words_released(&map);
        multipole_count[level] = parents.count;
        turing_lanes_released(&parents);
    }
    sim_check(job, ok, "the multipoles are carried up the tree on the device");

    // across: each box's interaction list, the children of its parent's neighbors that are not its own neighbors;
    // then each box's sum by folds
    //
    // Of each level, the array of the sums of its boxes, the map of its boxes to those sums, and their count
    unsigned int *local_sum[TURING_LEVELS_MAX];
    TuringSigned local_sum_map[TURING_LEVELS_MAX];
    unsigned long long local_sum_count[TURING_LEVELS_MAX];
    for (unsigned int level = 0u; level < TURING_LEVELS_MAX; level += 1u)
    {
        local_sum[level] = EMBED_NULL;
        local_sum_map[level].at = EMBED_NULL;
        local_sum_map[level].count = 0ULL;
        local_sum_count[level] = 0ULL;
    }
    for (unsigned int level = 3u; ok && (level <= top); level += 1u)
    {
        const unsigned long long boxes = 1ULL << level;
        // the pairs of each Delta counted, then taken at their counts and put
        unsigned long long counts[11] = {0ULL};
        unsigned long long filled[11] = {0ULL};
        turing_interactions(level, multipole_map[level], counts, EMBED_NULL, EMBED_NULL, filled);
        TuringLanes targets_of[11];
        TuringLanes sources_of[11];
        unsigned long long pairs = 0ULL;
        for (unsigned int d = 0u; d < 11u; d += 1u)
        {
            targets_of[d] = turing_lanes_taken(counts[d]);
            sources_of[d] = turing_lanes_taken(counts[d]);
            pairs += counts[d];
        }
        turing_interactions(level, multipole_map[level], counts, targets_of, sources_of, filled);
        // one run over every pair of the level, each lane reading the shared record of its Delta
        TuringWords index = turing_words_taken(2ULL * sets * pairs);
        TuringBoxPairs *const pair_of = (TuringBoxPairs *)turing_cleared(boxes, EMBED_SIZEOF(TuringBoxPairs), 1);
        if (pair_of == EMBED_NULL)
        {
            {
                char error_text[512];
                VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
                mmgr_line_put(&error_line, "  exact_zeta_turing: the pool cannot meet the pairs of ");
                mmgr_line_decimal(&error_line, (embed_u64)(boxes), 1u);
                mmgr_line_put(&error_line, " boxes\n");
                platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
            }
            platform_process_ended(1);
        }
        long long params[22];
        unsigned long long lane_at = 0ULL;
        for (unsigned int d = 0u; d < 11u; d += 1u)
        {
            params[2u * d] = (long long)d - 5;
            params[2u * d + 1u] = (long long)(1ULL << level);
            for (unsigned long long lane_index = 0ULL; lane_index < targets_of[d].count; lane_index += 1ULL)
            {
                TuringBoxPairs *const box_pairs = &pair_of[targets_of[d].at[lane_index]];
                if (box_pairs->count < 5u)
                {
                    // Explicit cast narrows a pair number, below the pairs of the level, to the width of the map
                    box_pairs->first[box_pairs->count] = (unsigned int)lane_at;
                }
                box_pairs->count += 1u;
                index.at[2ULL * lane_at] = (unsigned int)multipole_map[level].at[sources_of[d].at[lane_index]];
                index.at[2ULL * lane_at + 1ULL] = d;
                lane_at += 1ULL;
            }
            turing_lanes_released(&targets_of[d]);
            turing_lanes_released(&sources_of[d]);
        }
        // the pairs of every set after the first's, each reading its own set's multipoles
        const unsigned long long source_count = multipole_count[level];
        for (unsigned long long set = 1ULL; set < sets; set += 1ULL)
        {
            for (unsigned long long lane_index = 0ULL; lane_index < pairs; lane_index += 1ULL)
            {
                const unsigned long long at = 2ULL * (set * pairs + lane_index);
                index.at[at] = (unsigned int)(set * source_count + index.at[2ULL * lane_index]);
                index.at[at + 1ULL] = index.at[2ULL * lane_index + 1ULL];
            }
        }
        unsigned int *const shared = turing_shared_records(owned, &m2l, params, 11ULL, 2u);
        unsigned int *const out = turing_alloc(owned, (embed_word)((sets * pairs + 1ULL) * limbs));
        unsigned int *const members[3] = {multipole[level], shared, EMBED_NULL};
        const unsigned long long bodies[3] = {sets * source_count + 1ULL, 11ULL, 0ULL};
        ok = (shared != EMBED_NULL) && (out != EMBED_NULL) &&
             turing_sweep(&m2l, members, bodies, index, sets * pairs, out, checked, error, same, TURING_ALSO(pairs));
        turing_words_released(&index);
        // the boxes with pairs, each list padded to five with the zero record, folded to one sum a box
        TuringLanes with = turing_lanes_taken(boxes);
        with.count = 0ULL;
        for (unsigned long long target = 0ULL; target < boxes; target += 1ULL)
        {
            if (pair_of[target].count != 0u)
            {
                with.at[with.count] = target;
                with.count += 1ULL;
            }
        }
        TuringWords map = turing_words_taken(5ULL * sets * with.count);
        for (unsigned long long at = 0ULL; at < map.count; at += 1ULL)
        {
            // Explicit cast narrows the zero record, the last of the run, to the width of the map
            map.at[at] = (unsigned int)(sets * pairs);
        }
        local_sum_map[level] = turing_signed_taken(boxes, -1);
        for (unsigned long long set = 0ULL; set < sets; set += 1ULL)
        {
            for (unsigned long long w = 0ULL; w < with.count; w += 1ULL)
            {
                const TuringBoxPairs *const list = &pair_of[with.at[w]];
                for (unsigned int position = 0u; position < list->count && position < 5u; position += 1u)
                {
                    map.at[5ULL * (set * with.count + w) + position] =
                        (unsigned int)(set * pairs + list->first[position]);
                }
                local_sum_map[level].at[with.at[w]] = (long long)w;
            }
        }
        turing_released(pair_of);
        local_sum[level] = (with.count == 0ULL) ? out
                                                : turing_fold(owned, &fold, out, sets * pairs, map, sets * with.count,
                                                              5ULL, checked, error, same, &ok, sets);
        turing_words_released(&map);
        local_sum_count[level] = with.count;
        turing_lanes_released(&with);
    }
    sim_check(job, ok, "the multipoles are carried across to local expansions on the device");

    // down the tree: every box's local expansion from its parent's and its own sum
    unsigned int *local = EMBED_NULL;
    unsigned long long local_count = 0ULL;
    for (unsigned int level = 3u; ok && (level <= top); level += 1u)
    {
        const unsigned long long boxes = 1ULL << level;
        TuringWords index = turing_words_taken(3ULL * sets * boxes);
        unsigned int *const parent = (level == 3u) ? local_sum[level] : local;
        // a set's parents and own sums, each array's zero record after every set's
        const unsigned long long parent_count = (level == 3u) ? local_sum_count[level] : local_count;
        const unsigned long long own_count = local_sum_count[level];
        for (unsigned long long set = 0ULL; set < sets; set += 1ULL)
        {
            for (unsigned long long box = 0ULL; box < boxes; box += 1ULL)
            {
                const embed_word lane_index = (embed_word)(set * boxes + box);
                index.at[3u * lane_index] =
                    (unsigned int)((level == 3u) ? sets * parent_count : set * parent_count + box / 2ULL);
                const long long own = local_sum_map[level].at[box];
                index.at[3u * lane_index + 1u] =
                    (unsigned int)((own >= 0) ? set * own_count + (unsigned long long)own : sets * own_count);
            }
        }
        const long long l2l_params[1] = {(long long)boxes};
        unsigned int *const shared = turing_shared(owned, &l2l, l2l_params, 1u);
        unsigned int *const out = turing_alloc(owned, (embed_word)((sets * boxes + 1ULL) * limbs));
        unsigned int *const members[3] = {parent, local_sum[level], shared};
        const unsigned long long bodies[3] = {sets * parent_count + 1ULL, sets * own_count + 1ULL, 1ULL};
        ok = (shared != EMBED_NULL) && (out != EMBED_NULL) &&
             turing_sweep(&l2l, members, bodies, index, sets * boxes, out, checked, error, same, TURING_ALSO(boxes));
        turing_words_released(&index);
        local = out;
        local_count = boxes;
    }
    sim_check(job, ok, "the local expansions are carried down the tree on the device");

    // the near field: the points of the leaves within two of a leaf with poles. Each goes against the poles of the five
    // leaves about its own
    const long long near_low = -2LL * (long long)width;
    const long long near_high = ((long long)boundaries + 2LL) * (long long)width;
    const unsigned long long near_points = (unsigned long long)(near_high - near_low);
    unsigned long long near_poles = 1ULL;
    for (long long leaf = -2; ok && (leaf < (long long)boundaries + 2); leaf += 1)
    {
        const long long lo = (leaf - 2 < 0) ? 0 : leaf - 2;
        const long long hi = (leaf + 3 > (long long)boundaries) ? (long long)boundaries : leaf + 3;
        if (lo < hi)
        {
            const unsigned long long in_range = (unsigned long long)(below_count.at[hi] - below_count.at[lo]);
            near_poles = (in_range > near_poles) ? in_range : near_poles;
        }
    }
    TuringWords near_records = {EMBED_NULL, 0ULL};
    if (ok)
    {
        const unsigned long long per = near_points * near_poles;
        const unsigned long long lanes = sets * per;
        TuringWords index = turing_words_taken(2ULL * per);
        for (unsigned long long h = 0ULL; h < near_points; h += 1ULL)
        {
            const long long point = near_low + (long long)h;
            const long long leaf =
                (point >= 0) ? point / (long long)width : -((-point + (long long)width - 1) / (long long)width);
            const long long lo = (leaf - 2 < 0) ? 0 : leaf - 2;
            const long long hi = (leaf + 3 > (long long)boundaries) ? (long long)boundaries : leaf + 3;
            const unsigned long long first = (lo < hi) ? (unsigned long long)below_count.at[lo] : 0ULL;
            const unsigned long long in_range = (lo < hi) ? (unsigned long long)below_count.at[hi] - first : 0ULL;
            for (unsigned long long position = 0ULL; position < near_poles; position += 1ULL)
            {
                index.at[(embed_word)(2ULL * (h * near_poles + position))] =
                    (unsigned int)((position < in_range) ? first + position : nu);
            }
        }
        const long long near_params[2] = {near_low, (long long)near_poles};
        unsigned int *const shared = turing_shared(owned, &near, near_params, 2u);
        unsigned int *const out = turing_alloc(owned, (embed_word)(lanes * near.layout.out_limbs));
        ok = (shared != EMBED_NULL) && (out != EMBED_NULL);
        // a lane finds its point from its own number: one run a set, its lanes from 0, each set's first lanes checked
        for (unsigned long long set = 0ULL; ok && (set < sets); set += 1ULL)
        {
            unsigned int *const members[3] = {device_pole + set * poles * near.in_limbs[0], shared, EMBED_NULL};
            const unsigned long long bodies[3] = {poles, 1ULL, 0ULL};
            near.swept = 0u;
            ok = turing_sweep(&near, members, bodies, index, per, out + set * per * near.layout.out_limbs, checked,
                              error, same);
        }
        turing_words_released(&index);
        // each point's sum, positioned into a record of two fields of near_limbs limbs, set after set
        near_records = turing_words_taken((sets * near_points + 1ULL) * 2ULL * near_limbs);
        TuringWords sums = turing_words_taken(sets * near_points * near_limbs);
        for (unsigned int part = 0u; ok && (part < 2u); part += 1u)
        {
            const DeviceRecordStep *const place = turing_place(&near, part);
            EMBED_CALL(memor.set, MemoriaCfg, .dst = sums.at, .bytes = sums.count * EMBED_SIZEOF(unsigned int),
                       .val = 0);
            const CycleRecordSumRequest request = {
                out,        lanes,   near_poles, near.layout.out_limbs, place->out_offset, place->out_bits,
                near_limbs, sums.at, error};
            ok = cycle_record_sum(&request) != CYCLE_ERROR;
            for (unsigned long long h = 0ULL; ok && (h < sets * near_points); h += 1ULL)
            {
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &near_records.at[(h * 2ULL + part) * near_limbs],
                           .src = &sums.at[h * near_limbs], .bytes = near_limbs * EMBED_SIZEOF(unsigned int));
            }
        }
        turing_words_released(&sums);
    }
    unsigned int *const device_near = ok ? turing_upload(owned, near_records) : EMBED_NULL;
    turing_words_released(&near_records);
    ok = ok && (device_near != EMBED_NULL);
    sim_check(job, ok, "the near field runs on the device and sums over each point");

    // each point's u_h / P from its leaf's local expansion and its near sum, at record o, h = o - P/2
    unsigned int *transform = EMBED_NULL;
    if (ok)
    {
        TuringWords index = turing_words_taken(3ULL * sets * points);
        for (unsigned long long set = 0ULL; set < sets; set += 1ULL)
        {
            for (unsigned long long o = 0ULL; o < points; o += 1ULL)
            {
                const long long h = (long long)o - (long long)(points / 2ULL);
                const embed_word lane_index = (embed_word)(set * points + o);
                index.at[3u * lane_index] = (unsigned int)(set * local_count + (o >> beta));
                index.at[3u * lane_index + 1u] =
                    (unsigned int)(((h >= near_low) && (h < near_high))
                                       ? set * near_points + (unsigned long long)(h - near_low)
                                       : sets * near_points);
            }
        }
        unsigned int *const shared = turing_shared(owned, &eval, EMBED_NULL, 0u);
        transform = turing_alloc(owned, (embed_word)(sets * points * values->out_limbs));
        unsigned int *const members[3] = {local, device_near, shared};
        const unsigned long long bodies[3] = {sets * local_count + 1ULL, sets * near_points + 1ULL, 1ULL};
        ok = (shared != EMBED_NULL) && (transform != EMBED_NULL) &&
             turing_sweep(&eval, members, bodies, index, sets * points, transform, checked, error, same,
                          TURING_ALSO(points));
        turing_words_released(&index);
    }
    sim_check(job, ok, "every point's sum of its expansion and near field runs on the device");

    // the transform, p stages of Stockham's, the first reading u at frequency h mod P from record h + P/2 mod P
    unsigned int *twiddles = EMBED_NULL;
    if (ok)
    {
        unsigned int *const shared = turing_shared(owned, &twiddle, EMBED_NULL, 0u);
        twiddles = turing_alloc(owned, (embed_word)(points * twiddle.layout.out_limbs));
        unsigned int *const members[3] = {shared, EMBED_NULL, EMBED_NULL};
        const unsigned long long bodies[3] = {1ULL, 0ULL, 0ULL};
        ok = (shared != EMBED_NULL) && (twiddles != EMBED_NULL) &&
             turing_sweep(&twiddle, members, bodies, turing_no_words, points, twiddles, checked, error, same);
    }
    // two arrays the stages run between, the evaluation's records left behind after the first
    unsigned int *const passes[2] = {
        ok ? turing_alloc(owned, (embed_word)(sets * points * values->out_limbs)) : EMBED_NULL,
        ok ? turing_alloc(owned, (embed_word)(sets * points * values->out_limbs)) : EMBED_NULL};
    for (unsigned int stage = 0u; ok && (stage < p); stage += 1u)
    {
        const unsigned long long span = 1ULL << stage;
        TuringWords index = turing_words_taken(3ULL * sets * points);
        for (unsigned long long set = 0ULL; set < sets; set += 1ULL)
        {
            for (unsigned long long o = 0ULL; o < points; o += 1ULL)
            {
                const unsigned long long e = (o >> stage) & 1ULL;
                const unsigned long long k = o & (span - 1ULL);
                const unsigned long long j = (o >> (stage + 1u)) * span + k;
                const unsigned long long at0 = (stage == 0u) ? (j + points / 2ULL) % points : j;
                const unsigned long long at1 = (stage == 0u) ? j : j + points / 2ULL;
                const embed_word lane_index = (embed_word)(set * points + o);
                index.at[3u * lane_index] = (unsigned int)(set * points + at0);
                index.at[3u * lane_index + 1u] = (unsigned int)(set * points + at1);
                index.at[3u * lane_index + 2u] = (unsigned int)(k * (points / (2ULL * span)) + e * (points / 2ULL));
            }
        }
        unsigned int *const out = passes[stage % 2u];
        unsigned int *const members[3] = {transform, transform, twiddles};
        const unsigned long long bodies[3] = {sets * points, sets * points, points};
        ok = (out != EMBED_NULL) &&
             turing_sweep(&fft, members, bodies, index, sets * points, out, checked, error, same, TURING_ALSO(points));
        turing_words_released(&index);
        transform = out;
    }
    sim_check(job, ok, "the transform's stages run on the device");
#undef TURING_ALSO

    turing_signed_released(&below_count);
    for (unsigned int level = 0u; level < TURING_LEVELS_MAX; level += 1u)
    {
        turing_signed_released(&multipole_map[level]);
        turing_signed_released(&local_sum_map[level]);
    }
    report->count = 0u;
    for (unsigned int at = 0u; at < TURING_OS_STAGES; at += 1u)
    {
        report->steps[at] = stages[at]->layout.steps;
        report->count += 1u;
        turing_release(stages[at]);
    }
    return ok ? transform : EMBED_NULL;
}

// one cell's run, from the input at `input` to the output at `output`
static int turing_job(const char *input, const char *output)
{
    // the phases of the run, marked as it passes each: the start, the pole and point stages, the pairs, and the
    // multiple evaluation. Then the twist, the verdict and count, and the slope and margin
    double marks[7] = {turing_now(), 0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
    turing_load_seconds = turing_check_seconds = turing_imprint_seconds = turing_layout_seconds = 0.0;
    turing_loads = turing_reuses = 0u;
    turing_scaled_bits = TURING_SCALED_FLOOR;
    SimResults job;
    char job_capacity[SIM_LINE_CAPACITY];
    sim_open(&job, job_capacity);
    // the input read once into one cell of the temporary tier, taken at the size of its file. The constants point into
    // it, and the job gives it back at its end
    TuringInput input_read = {EMBED_NULL, 0ULL, 0ULL};
    TuringInput *const in = &input_read;
    unsigned long long input_bytes = 0ULL;
    unsigned char *input_cell = EMBED_NULL;
    if (platform_file_size(input, &input_bytes))
    {
        input_cell = (unsigned char *)turing_cleared(input_bytes, 1u, 1);
    }
    if ((input_cell != EMBED_NULL) && platform_file_read(input, input_cell, input_bytes, &input_read.count))
    {
        input_read.bytes = input_cell;
    }
    long long header[18] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    int read = (input_read.bytes != EMBED_NULL);
    for (unsigned int at = 0u; read && (at < 18u); at += 1u)
    {
        read = turing_word(in, &header[at]);
    }
    // Euler-Maclaurin, method 3, takes N - 1 terms a point and is valid from cell 1. The others take nu from cell 2.
    // Only the multiple evaluation reads the leaf width 2^beta, which must lie below the 2^p points of the cell.
    //
    // The code reads the input for its form alone. Each count is at least what its series needs, and the points are the
    // 2^p that a 64-bit word stores. The code refuses none for its size.
    // Method 4, the listed points, takes the pairs at the points j that the input lists after its constants. Each is on
    // the lattice of 2^p, as many as the points word says
    const int em_header = (header[9] == 3);
    const int listed_header = (header[9] == 4);
    const long long terms_header = em_header ? header[14] - 1 : header[2];
    read = read && (header[2] >= (em_header ? 1 : 2)) && (header[3] >= 2) && (header[3] < 63) &&
           (listed_header ? (header[0] >= 1) : (header[0] == (1LL << header[3]))) && (header[1] > 0) &&
           (header[4] >= 2) && (header[5] >= 2) && (header[6] >= 2) && (header[7] >= 1) && (header[8] >= 1) &&
           (header[8] <= header[0]) && ((header[0] % header[8]) == 0) && (header[1] <= header[8]) && (header[9] >= 0) &&
           (header[9] <= 4) && (header[10] >= 2) && (header[11] >= 2) &&
           ((header[9] == 0) || em_header || listed_header || (header[11] < header[3])) && (header[12] >= 2) &&
           (header[13] >= 2) && (!em_header || ((header[14] >= 2) && (header[15] >= 2))) && (header[16] >= 0) &&
           (header[16] <= 3) && ((header[16] != 2) || (header[9] == 1) || (header[9] == 2) || (header[9] == 4)) &&
           (header[17] >= 1);
    const unsigned long long points = read ? (unsigned long long)header[0] : 0ULL;
    const unsigned long long checked = read ? (unsigned long long)header[1] : 0ULL;
    const unsigned long long nu = read ? (unsigned long long)header[2] : 0ULL;
    const unsigned int p = read ? (unsigned int)header[3] : 0u;
    const unsigned int newton = read ? (unsigned int)header[7] : 0u;
    const unsigned long long piece = read ? (unsigned long long)header[8] : 1ULL;
    const unsigned int method = read ? (unsigned int)header[9] : 0u;
    const unsigned int order = read ? (unsigned int)header[10] : 0u;
    const unsigned int beta = read ? (unsigned int)header[11] : 0u;
    const int listing = read && (header[16] >= 1);
    // with the listing word 2, Z' at each point, and the hull of each step against the margin:
    //   - by the multiple evaluation, the twist, `F' / 2^shift` at each point beside w. 2^shift is at least ln nu, the
    //     bits of the bits of nu.
    //   - at the listed points, by the sums of the pairs of `k^(-1/2) sin(phi)` and `k^(-1/2) ln k sin(phi)`.
    const int sloped = read && (header[16] == 2);
    const int twisted = sloped && ((header[9] == 1) || (header[9] == 2));
    // with the listing word 3, each point's theta / pi less and more its bound after its w
    const int bracketed = read && (header[16] == 3);
    const unsigned int shift =
        read ? turing_bits_of((unsigned long long)turing_bits_of((unsigned long long)header[2])) : 0u;
    // the width that each value wraps to: the floor, or 60 + l where the top level `l = p - beta` of the multiple
    // evaluation needs more
    if (read && (header[9] == 1 || header[9] == 2) &&
        (60u + (unsigned int)(header[3] - header[11]) > TURING_SCALED_FLOOR))
    {
        turing_scaled_bits = 60u + (unsigned int)(header[3] - header[11]);
    }
    // the widths of nu, S and the lanes, each its floor or what the input requests
    if (read)
    {
        const unsigned long long widest_k = em_header ? (unsigned long long)header[14] : (unsigned long long)header[2];
        const unsigned long long cell = (unsigned long long)header[2];
        const unsigned int k_bits = turing_bits_of(widest_k);
        turing_nu_bits = (k_bits > TURING_NU_FLOOR) ? k_bits : TURING_NU_FLOOR;
        const unsigned int s_bits = turing_bits_of((cell + 1ULL) * (cell + 1ULL)) + (unsigned int)header[3] + 2u;
        turing_s_bits = (s_bits > TURING_S_FLOOR) ? s_bits : TURING_S_FLOOR;
        unsigned int lane_bits = turing_bits_of((unsigned long long)header[8] * (unsigned long long)terms_header) + 1u;
        lane_bits = (lane_bits > (unsigned int)header[3]) ? lane_bits : (unsigned int)header[3];
        turing_lane_bits = (lane_bits > TURING_LANE_FLOOR) ? lane_bits : TURING_LANE_FLOOR;
        const unsigned long long near = ((2ULL * cell + 1ULL) * turing_nu_bits + 9ULL * (1ULL << header[11])) * cell;
        unsigned int os_bits = turing_bits_of(8ULL * (unsigned long long)header[0]) + 1u;
        os_bits = (turing_bits_of(near) + 1u > os_bits) ? turing_bits_of(near) + 1u : os_bits;
        turing_os_lane_bits = (os_bits > TURING_OS_LANE_FLOOR) ? os_bits : TURING_OS_LANE_FLOOR;
    }
    TuringConstant ln2, c96, c3, c5, bound, theta_bound;
    TuringOsConstants os;
    const unsigned int curves = read ? (unsigned int)header[17] : 1u;
    // The lists of constants, counted from the header, in one cell of the temporary tier. The job gives it back at its
    // end. The lists are the coefficients of the curves, artanh's and cos's. Then the multiple evaluation's of E1 and
    // of sinc, and by Euler-Maclaurin the ratios
    const unsigned int counts[6] = {read ? (unsigned int)(header[6] * header[17]) : 0u,
                                    read ? (unsigned int)header[4] : 0u,
                                    read ? (unsigned int)header[5] : 0u,
                                    read ? (unsigned int)header[12] : 0u,
                                    read ? (unsigned int)header[13] : 0u,
                                    (read && em_header) ? (unsigned int)(header[15] - 1) : 0u};
    const unsigned long long constant_count =
        (unsigned long long)counts[0] + counts[1] + counts[2] + counts[3] + counts[4] + counts[5];
    TuringConstant *const constants = (TuringConstant *)turing_cleared(constant_count, EMBED_SIZEOF(TuringConstant), 1);
    read = read && (constants != EMBED_NULL);
    TuringConstants lists[6];
    unsigned long long list_first = 0ULL;
    for (unsigned int list = 0u; list < 6u; list += 1u)
    {
        lists[list].at = (constants != EMBED_NULL) ? &constants[list_first] : EMBED_NULL;
        lists[list].count = (constants != EMBED_NULL) ? counts[list] : 0u;
        list_first += counts[list];
    }
    const TuringConstants gamma = lists[0];
    const TuringConstants artanh = lists[1];
    const TuringConstants cosine = lists[2];
    os.fact = lists[3];
    os.sinc = lists[4];
    const TuringConstants ratio = lists[5];
    read = read && turing_read_constant(in, &ln2);
    for (unsigned int k = 0u; read && (k < gamma.count); k += 1u)
    {
        read = turing_read_constant(in, &constants[k]);
    }
    for (unsigned int k = 0u; read && (k < artanh.count); k += 1u)
    {
        read = turing_read_constant(in, &constants[counts[0] + k]);
    }
    for (unsigned int k = 0u; read && (k < cosine.count); k += 1u)
    {
        read = turing_read_constant(in, &constants[counts[0] + counts[1] + k]);
    }
    read = read && turing_read_constant(in, &c96) && turing_read_constant(in, &c3) && turing_read_constant(in, &c5) &&
           turing_read_constant(in, &bound) && turing_read_constant(in, &theta_bound) && (bound.sign > 0) &&
           (theta_bound.sign >= 0) && turing_read_constant(in, &os.pi);
    const unsigned int fact_first = counts[0] + counts[1] + counts[2];
    for (unsigned int k = 0u; read && (k < os.fact.count); k += 1u)
    {
        read = turing_read_constant(in, &constants[fact_first + k]);
    }
    for (unsigned int k = 0u; read && (k < os.sinc.count); k += 1u)
    {
        read = turing_read_constant(in, &constants[fact_first + counts[3] + k]);
    }
    for (unsigned int k = 0u; read && (k < ratio.count); k += 1u)
    {
        read = turing_read_constant(in, &constants[fact_first + counts[3] + counts[4] + k]);
    }
    // with the listing word 2, the margin that the hull of a step must clear, h / 3. Then the steepness, which must
    // hold at both ends of a step whose ends change sign
    TuringConstant third, margin, steep;
    read = read &&
           (!sloped || (turing_read_constant(in, &margin) && turing_read_constant(in, &third) &&
                        turing_read_constant(in, &steep) && (third.sign > 0) && (margin.sign > 0) && (steep.sign > 0)));
    // the listed points j, each below 2^p, a record of two limbs a point, least significant first
    const unsigned int j_limbs = read ? ((unsigned int)header[3] + 2u + 31u) / 32u : 1u;
    // the listed points, counted from the header, in a cell that the job gives back at its end
    TuringWords listed_j = turing_words_taken((read && listed_header) ? (unsigned long long)header[0] * j_limbs : 0ULL);
    listed_j.count = 0ULL;
    for (long long k = 0; read && listed_header && (k < header[0]); k += 1)
    {
        long long j = 0;
        read = turing_word(in, &j) && (j >= 0) && (j < (1LL << header[3]));
        for (unsigned int limb = 0u; read && (limb < j_limbs); limb += 1u)
        {
            listed_j.at[listed_j.count] = (unsigned int)(((unsigned long long)j >> (32u * limb)) & 0xFFFFFFFFULL);
            listed_j.count += 1ULL;
        }
    }
    os.cosine = cosine;
    if (!read)
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "  exact_zeta_turing: ");
            mmgr_line_put(&error_line, input);
            mmgr_line_put(&error_line, " is not an input this program reads\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        turing_released(input_cell);
        turing_released(constants);
        turing_words_released(&listed_j);
        return 2;
    }
    const unsigned long long floor_s = (nu * nu) << p;
    const unsigned long long step_s = 2ULL * nu + 1ULL;
    const int em_run = (method == 3u);
    const int listed_run = (method == 4u);
    const int pairs_run = (method != 1u);
    const int transform_run = (method == 1u) || (method == 2u);
    const int pairs_sloped = sloped && pairs_run;
    const TuringOsConstants *const with_os = transform_run ? &os : EMBED_NULL;
    // the poles the pole stage takes, and the terms a point the pair stage takes: nu and nu, or N and N - 1
    const unsigned long long poles = em_run ? (unsigned long long)header[14] : nu;
    const unsigned long long heads = em_run ? poles - 1ULL : nu;

    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    // the parts of the device's memory the job owns, static for its size. One job runs at a time, and each starts with
    // none
    static TuringOwned owned;
    owned.count = 0u;
    TuringStage pole, point, pair, em, verdict, counted, verdict_pairs, pole_twist, twist, slope, slope_pairs, margined;
    turing_open_stage(&pole, "pole", 1u);
    turing_open_stage(&pole_twist, "pole, weighted by -i ln k", 1u);
    turing_open_stage(&twist, "twist", 2u);
    turing_open_stage(&slope, "slope", 3u);
    turing_open_stage(&slope_pairs, "slope of the pairs", 3u);
    turing_open_stage(&margined, "margin", 3u);
    turing_open_stage(&point, "point", listed_run ? 2u : 1u);
    turing_open_stage(&pair, "pair", 3u);
    turing_open_stage(&em, "Euler-Maclaurin", 3u);
    turing_open_stage(&verdict, "verdict", 3u);
    turing_open_stage(&counted, "count", 3u);
    turing_open_stage(&verdict_pairs, "verdict of the pairs", 3u);

    // the pole stage, and with the twist its weighted copy, each with its parameters and the logarithm's constants
    TuringStage *const pole_stages[2] = {&pole, &pole_twist};
    for (unsigned int weighted = 0u; weighted < (twisted ? 2u : 1u); weighted += 1u)
    {
        TuringStage *const stage = pole_stages[weighted];
        (void)turing_built(stage, [&artanh, &ln2, &newton, &p, &shift, &stage, &weighted, &with_os]() {
            turing_pole_build(stage, newton, ln2, artanh, p, with_os, (int)weighted, shift);
        });
        turing_seal(stage);
        if (transform_run)
        {
            turing_put_small(stage, stage->params[0], 2ULL * nu + 1ULL, 1);
            turing_put_small(stage, stage->params[1], 2ULL * nu * nu, 1);
        }
        stage->in_limbs[0] = (unsigned int)stage->shared_count;
        unsigned int at = 0u;
        turing_put_constant(stage, at++, &ln2);
        for (unsigned int k = 0u; k < artanh.count; k += 1u)
        {
            turing_put_constant(stage, at++, &artanh.at[k]);
        }
    }
    unsigned int field = 0u;

    (void)turing_built(&point, [&artanh, &c3, &c5, &c96, &curves, &gamma, &listed_run, &ln2, &newton, &p, &pairs_sloped,
                                &point, &with_os]() {
        turing_point_build(&point, p, newton, ln2, artanh, c96, c3, c5, gamma, curves, with_os, listed_run,
                           pairs_sloped);
    });
    turing_seal(&point);
    point.in_limbs[0] = (unsigned int)point.shared_count;
    point.in_limbs[1] = listed_run ? j_limbs : 0u;
    turing_put_small(&point, 0u, 1ULL, ((nu - 1ULL) % 2ULL) ? -1 : 1);
    turing_put_small(&point, 1u, floor_s, 1);
    turing_put_small(&point, 2u, step_s, 1);
    turing_put_small(&point, 3u, nu, 1);
    field = 4u;
    turing_put_constant(&point, field++, &ln2);
    for (unsigned int k = 0u; k < artanh.count; k += 1u)
    {
        turing_put_constant(&point, field++, &artanh.at[k]);
    }
    turing_put_constant(&point, field++, &c96);
    turing_put_constant(&point, field++, &c3);
    turing_put_constant(&point, field++, &c5);
    for (unsigned int k = 0u; k < gamma.count; k += 1u)
    {
        turing_put_constant(&point, field++, &gamma.at[k]);
    }

    int ok = turing_load(&job, &pole, &error) && turing_load(&job, &point, &error) &&
             (!twisted || turing_load(&job, &pole_twist, &error));
    // with the listed points, S as the point stage gives it, its last output
    const DeviceRecordStep *const s_place =
        (ok && listed_run) ? turing_place(&point, (unsigned int)point.output_count - 1u) : EMBED_NULL;
    if (ok && pairs_run)
    {
        (void)turing_built(&pair, [&cosine, &p, &pair, &pairs_sloped, &point, &pole, &s_place]() {
            turing_pair_build(&pair, p, &pole, &point, cosine, s_place, pairs_sloped);
        });
        pair.in_limbs[0] = pole.layout.out_limbs;
        pair.in_limbs[1] = point.layout.out_limbs;
        pair.in_limbs[2] = (unsigned int)pair.shared_count;
        turing_put_small(&pair, 3u, heads, 1);
        turing_put_small(&pair, 4u, floor_s, 1);
        turing_put_small(&pair, 5u, step_s, 1);
        for (unsigned int k = 0u; k < cosine.count; k += 1u)
        {
            turing_put_constant(&pair, 7u + (unsigned int)k, &cosine.at[k]);
        }
        ok = turing_load(&job, &pair, &error);
    }
    const unsigned int sum_limbs =
        (ok && pairs_run) ? (turing_place(&pair, 0u)->out_bits + turing_nu_bits + 31u) / 32u + 1u : 1u;
    if (ok && em_run)
    {
        (void)turing_built(
            &em, [&em, &os, &p, &point, &pole, &ratio]() { turing_em_build(&em, p, &pole, &point, os, ratio); });
        turing_seal(&em);
        em.in_limbs[0] = pole.layout.out_limbs;
        em.in_limbs[1] = point.layout.out_limbs;
        em.in_limbs[2] = (unsigned int)em.shared_count;
        turing_put_small(&em, em.params[0], floor_s, 1);
        turing_put_small(&em, em.params[1], step_s, 1);
        turing_put_small(&em, em.params[2], poles, 1);
        ok = turing_load(&job, &em, &error);
    }

    const unsigned long long pair_lanes = piece * heads;
    // the records of the multiple evaluation: the local expansion of each box, about 2 P / W of them, and the
    // evaluation. Then the two arrays of the transform and the twiddles, each a few limbs a point. Then the multipoles
    // and near field, a few expansions a pole
    const unsigned long long expansion_limbs = (2ULL * order * (TURING_EXP_BITS + 1u) + 31ULL) / 32ULL + 1ULL;
    const unsigned long long transform_words =
        (transform_run ? points * (2ULL * expansion_limbs / (1ULL << beta) + 32ULL) + 64ULL * nu * expansion_limbs
                       : 0ULL) *
        (twisted ? 2ULL : 1ULL);
    const unsigned long long declared = ((pairs_run ? pair_lanes * ((ok ? pair.layout.out_limbs : 0u) + 3u) : 0ULL) +
                                         2ULL * points * sum_limbs + points * 8u * (ok ? point.layout.out_limbs : 0u) +
                                         (em_run && ok ? points * em.layout.out_limbs : 0ULL) + transform_words) *
                                            EMBED_SIZEOF(unsigned int) +
                                        (64ULL << 20u);
    // the job's name and its two paths, each copied into a line of a fixed bound for the submission
    char named[3][TURING_LINE_BYTES];
    const char *const named_from[3] = {"exact_zeta_turing", input, output};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        VerbaLinea named_line = mmgr_line_over(named[at], EMBED_SIZEOF(named[at]));
        mmgr_line_put(&named_line, named_from[at]);
        ok = ok && mmgr_line_ok(&named_line);
        (void)mmgr_line_finish(&named_line);
    }
    char *const arguments[3] = {named[0], named[1], named[2]};
    ok = ok && sim_job_submit(&job, "exact_zeta_turing", 3, arguments, declared);

    // the pole and point stages. The pole records end in a zero record, the empty record that each link points at
    int host_pole = 1, host_point = 1, host_pair = 1, host_sums = 1, host_os = 1, host_verdict = 1, host_count = 1;
    const unsigned long long one[3] = {1ULL, 0ULL, 0ULL};
    unsigned int *const device_pole_shared =
        ok ? turing_upload_words(&owned, pole.shared, pole.shared_count) : EMBED_NULL;
    unsigned int *const device_pole =
        ok ? turing_alloc(&owned, (embed_word)((poles + 1ULL) * pole.layout.out_limbs)) : EMBED_NULL;
    ok = ok && (device_pole_shared != EMBED_NULL) && (device_pole != EMBED_NULL);
    {
        unsigned int *const members[3] = {device_pole_shared, EMBED_NULL, EMBED_NULL};
        ok = ok && turing_sweep(&pole, members, one, turing_no_words, poles, device_pole, poles, &error, &host_pole);
    }
    turing_defer(ok, &host_pole, "the pole stage runs and the host's records equal the device's");
    unsigned int *const device_point_shared =
        ok ? turing_upload_words(&owned, point.shared, point.shared_count) : EMBED_NULL;
    unsigned int *const device_point =
        ok ? turing_alloc(&owned, (embed_word)(points * point.layout.out_limbs)) : EMBED_NULL;
    ok = ok && (device_point_shared != EMBED_NULL) && (device_point != EMBED_NULL);
    {
        // with the listed points, member 1 the points' records, read at each lane
        unsigned int *const device_listed = (ok && listed_run) ? turing_upload(&owned, listed_j) : EMBED_NULL;
        ok = ok && (!listed_run || (device_listed != EMBED_NULL));
        unsigned int *const members[3] = {device_point_shared, device_listed, EMBED_NULL};
        const unsigned long long bodies[3] = {1ULL, listed_run ? points : 0ULL, 0ULL};
        ok = ok &&
             turing_sweep(&point, members, bodies, turing_no_words, points, device_point, checked, &error, &host_point);
    }
    turing_defer(ok, &host_point, "the point stage runs and the host's records equal the device's");
    marks[1] = turing_now();

    // the pair stage, a piece of points at a time, each point's nu lanes summed on the device
    TuringWords sums = turing_words_taken(points * sum_limbs);
    // with the listed points sloped, each point's sums of the sine terms, k^(-1/2) sin(phi) and k^(-1/2) ln k sin(phi)
    TuringWords sine_sums[2] = {turing_words_taken(pairs_sloped ? points * sum_limbs : 0ULL),
                                turing_words_taken(pairs_sloped ? points * sum_limbs : 0ULL)};
    if (pairs_run)
    {
        const DeviceRecordStep *const term_place = ok ? turing_place(&pair, 0u) : EMBED_NULL;
        TuringWords index = turing_words_taken(3ULL * pair_lanes);
        for (unsigned long long lane_index = 0ULL; lane_index < pair_lanes; lane_index += 1ULL)
        {
            index.at[3ULL * lane_index] = (unsigned int)(lane_index % heads);
            index.at[3ULL * lane_index + 1ULL] = (unsigned int)(lane_index / heads);
        }
        unsigned int *const device_index = ok ? turing_upload(&owned, index) : EMBED_NULL;
        unsigned int *const device_pair_shared = ok ? turing_alloc(&owned, pair.shared_count) : EMBED_NULL;
        unsigned int *const device_pair_out =
            ok ? turing_alloc(&owned, (embed_word)(pair_lanes * pair.layout.out_limbs)) : EMBED_NULL;
        ok =
            ok && (device_index != EMBED_NULL) && (device_pair_shared != EMBED_NULL) && (device_pair_out != EMBED_NULL);
        for (unsigned long long start = 0ULL; ok && (start < points); start += piece)
        {
            turing_put_small(&pair, 6u, start, 1);
            ok = platform_device_crossed_into(device_pair_shared, pair.shared,
                                              pair.shared_count * EMBED_SIZEOF(unsigned int));
            unsigned int *const members[3] = {device_pole, device_point + start * point.layout.out_limbs,
                                              device_pair_shared};
            const unsigned long long bodies[3] = {poles + 1ULL, points - start, 1ULL};
            ok = ok && turing_run(&pair, members, bodies, device_index, pair_lanes, device_pair_out, &error);
            const CycleRecordSumRequest sum = {device_pair_out,
                                               pair_lanes,
                                               heads,
                                               pair.layout.out_limbs,
                                               term_place->out_offset,
                                               term_place->out_bits,
                                               sum_limbs,
                                               &sums.at[start * sum_limbs],
                                               &error};
            ok = ok && (cycle_record_sum(&sum) != CYCLE_ERROR);
            for (unsigned int at = 0u; ok && pairs_sloped && (at < 2u); at += 1u)
            {
                const DeviceRecordStep *const sine_place = turing_place(&pair, 1u + at);
                const CycleRecordSumRequest sine = {device_pair_out,
                                                    pair_lanes,
                                                    heads,
                                                    pair.layout.out_limbs,
                                                    sine_place->out_offset,
                                                    sine_place->out_bits,
                                                    sum_limbs,
                                                    &sine_sums[at].at[start * sum_limbs],
                                                    &error};
                ok = (cycle_record_sum(&sine) != CYCLE_ERROR);
            }
            if (ok && (start == 0ULL))
            {
                // the first piece's records whole, for the host's sums, and its first `checked` points' pairs run on
                // the host beside the device
                TuringWords records =
                    turing_copy_back(device_pair_out, (embed_word)(pair_lanes * pair.layout.out_limbs));
                const unsigned long long tried = checked * heads;
                // the ring frees the check when its last part settles, and this block frees it where it dispatches none
                TuringCheck *const check = turing_check_taken();
                check->layout = pair.layout;
                check->members[0] = turing_copy_back(device_pole, (embed_word)((poles + 1ULL) * pole.layout.out_limbs));
                check->members[1] = turing_copy_back(device_point, (embed_word)(points * point.layout.out_limbs));
                check->members[2] = turing_words_taken(pair.shared_count);
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = check->members[2].at, .src = pair.shared,
                           .bytes = pair.shared_count * EMBED_SIZEOF(unsigned int));
                check->bodies[0] = bodies[0];
                check->bodies[1] = bodies[1];
                check->bodies[2] = bodies[2];
                host_pair =
                    (records.count != 0ULL) && (check->members[0].count != 0ULL) && (check->members[1].count != 0ULL);
                if (host_pair)
                {
                    check->index = turing_words_taken(3ULL * tried);
                    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = check->index.at, .src = index.at,
                               .bytes = 3ULL * tried * EMBED_SIZEOF(unsigned int));
                    check->records = turing_words_taken(tried * pair.layout.out_limbs);
                    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = check->records.at, .src = records.at,
                               .bytes = tried * pair.layout.out_limbs * EMBED_SIZEOF(unsigned int));
                    check->records_first = 0ULL;
                    turing_dispatch(check, 0ULL, tried, &host_pair);
                }
                else
                {
                    turing_check_released(check);
                }
                TuringWords host_piece = turing_words_taken(piece * sum_limbs);
                const CycleRecordSumRequest host_sum = {records.at,
                                                        pair_lanes,
                                                        heads,
                                                        pair.layout.out_limbs,
                                                        term_place->out_offset,
                                                        term_place->out_bits,
                                                        sum_limbs,
                                                        host_piece.at,
                                                        &error};
                host_sums = (cycle_record_sum_host(&host_sum) != CYCLE_ERROR) &&
                            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = host_piece.at, .other = sums.at,
                                        .bytes = host_piece.count * EMBED_SIZEOF(unsigned int)) == 0);
                for (unsigned int at = 0u; pairs_sloped && (at < 2u); at += 1u)
                {
                    const DeviceRecordStep *const sine_place = turing_place(&pair, 1u + at);
                    const CycleRecordSumRequest host_sine = {records.at,
                                                             pair_lanes,
                                                             heads,
                                                             pair.layout.out_limbs,
                                                             sine_place->out_offset,
                                                             sine_place->out_bits,
                                                             sum_limbs,
                                                             host_piece.at,
                                                             &error};
                    host_sums = host_sums && (cycle_record_sum_host(&host_sine) != CYCLE_ERROR) &&
                                (EMBED_CALL(memor.cmp, MemoriaCfg, .src = host_piece.at, .other = sine_sums[at].at,
                                            .bytes = host_piece.count * EMBED_SIZEOF(unsigned int)) == 0);
                }
                turing_words_released(&host_piece);
                turing_words_released(&records);
            }
        }
        turing_words_released(&index);
        sim_check(&job, ok, "every pair of the cell runs on the device and sums over its point");
        turing_defer(host_sums, &host_pair, "the host's pair records and sums equal the device's word for word");
    }

    marks[2] = turing_now();
    // with the twist, the weighted poles first
    int host_twist = 1;
    unsigned int *device_pole_twist = EMBED_NULL;
    if (ok && twisted)
    {
        unsigned int *const shared = turing_upload_words(&owned, pole_twist.shared, pole_twist.shared_count);
        device_pole_twist = turing_alloc(&owned, (embed_word)((poles + 1ULL) * pole_twist.layout.out_limbs));
        ok = (shared != EMBED_NULL) && (device_pole_twist != EMBED_NULL);
        unsigned int *const members[3] = {shared, EMBED_NULL, EMBED_NULL};
        ok = ok && turing_sweep(&pole_twist, members, one, turing_no_words, poles, device_pole_twist, poles, &error,
                                &host_twist);
    }

    // the multiple evaluation. With the twist, it runs over the poles and the weighted poles as two sets of one
    // evaluation. The records of the weighted poles come after those of the poles, where the two have the same layout
    TuringExpansion values, values_twist;
    TuringOsReport report;
    report.count = 0u;
    unsigned int *device_transform = EMBED_NULL;
    unsigned int *device_transform_twist = EMBED_NULL;
    if (ok && transform_run)
    {
        // the evaluation reads the poles of each set at the places of the outputs of the poles. The weighted poles join
        // them where each output has the same place and width
        int joined = twisted && (pole_twist.layout.out_limbs == pole.layout.out_limbs) &&
                     (pole_twist.output_count == pole.output_count);
        for (unsigned int at = 0u; joined && (at < (unsigned int)pole.output_count); at += 1u)
        {
            joined = (turing_place(&pole, at)->out_offset == turing_place(&pole_twist, at)->out_offset) &&
                     (turing_place(&pole, at)->out_bits == turing_place(&pole_twist, at)->out_bits);
        }
        const embed_word pole_words = (embed_word)((poles + 1ULL) * pole.layout.out_limbs);
        unsigned int *const both = joined ? turing_alloc(&owned, 2u * pole_words) : EMBED_NULL;
        ok = !joined ||
             ((both != EMBED_NULL) &&
              (platform_device_copied(both, device_pole, pole_words * EMBED_SIZEOF(unsigned int))) &&
              (platform_device_copied(both + pole_words, device_pole_twist, pole_words * EMBED_SIZEOF(unsigned int))));
        device_transform =
            ok ? turing_os(&job, &owned, nu, p, beta, order, checked, os, &pole, joined ? both : device_pole, &values,
                           &report, &error, &host_os, joined ? 2u : 1u)
               : EMBED_NULL;
        ok = (device_transform != EMBED_NULL);
        if (ok && joined)
        {
            device_transform_twist = device_transform + points * values.out_limbs;
            values_twist = values;
        }
        turing_defer(ok, &host_os, "the multiple evaluation runs and the host's records equal the device's");
    }

    marks[3] = turing_now();
    // with the twist: F' / 2^shift from the evaluation over the weighted poles, and the twist stage
    TuringWords twist_records = {EMBED_NULL, 0ULL};
    unsigned int *device_twist = EMBED_NULL;
    if (ok && twisted)
    {
        TuringOsReport report_twist;
        if (device_transform_twist == EMBED_NULL)
        {
            device_transform_twist = turing_os(&job, &owned, nu, p, beta, order, checked, os, &pole_twist,
                                               device_pole_twist, &values_twist, &report_twist, &error, &host_twist);
        }
        ok = (device_transform_twist != EMBED_NULL);
        if (ok)
        {
            (void)turing_built(&twist,
                               [&point, &twist, &values_twist]() { turing_twist_build(&twist, values_twist, &point); });
            twist.in_limbs[0] = values_twist.out_limbs;
            twist.in_limbs[1] = point.layout.out_limbs;
            ok = turing_load(&job, &twist, &error);
        }
        device_twist = ok ? turing_alloc(&owned, (embed_word)(points * twist.layout.out_limbs)) : EMBED_NULL;
        ok = ok && (device_twist != EMBED_NULL);
        {
            unsigned int *const twist_members[3] = {device_transform_twist, device_point, EMBED_NULL};
            const unsigned long long bodies[3] = {points, points, 0ULL};
            ok = ok && turing_sweep(&twist, twist_members, bodies, turing_no_words, points, device_twist, checked,
                                    &error, &host_twist);
        }
        twist_records =
            ok ? turing_copy_back(device_twist, (embed_word)(points * twist.layout.out_limbs)) : turing_no_words;
        ok = ok && (twist_records.count != 0ULL);
        turing_defer(ok, &host_twist,
                     "the twist runs over the weighted poles and the host's records equal the device's");
    }

    marks[4] = turing_now();
    // Euler-Maclaurin's term at every point, over the pole N's record, the point records and its shared record
    int host_em = 1;
    unsigned int *device_em = EMBED_NULL;
    if (ok && em_run)
    {
        unsigned int *const device_em_shared = turing_upload_words(&owned, em.shared, em.shared_count);
        device_em = turing_alloc(&owned, (embed_word)(points * em.layout.out_limbs));
        ok = (device_em_shared != EMBED_NULL) && (device_em != EMBED_NULL);
        unsigned int *const members[3] = {device_pole + (poles - 1ULL) * pole.layout.out_limbs, device_point,
                                          device_em_shared};
        const unsigned long long bodies[3] = {1ULL, points, 1ULL};
        ok = ok && turing_sweep(&em, members, bodies, turing_no_words, points, device_em, checked, &error, &host_em);
        turing_defer(ok, &host_em, "the Euler-Maclaurin stage runs and the host's records equal the device's");
    }

    // the verdict stage, over F or the sums, the point records or Euler-Maclaurin's, and its shared record
    unsigned int *const device_sums = (ok && pairs_run) ? turing_upload(&owned, sums) : EMBED_NULL;
    const TuringStage *const measured_stage = em_run ? &em : &point;
    if (ok)
    {
        (void)turing_built(&verdict, [&bound, &em_run, &measured_stage, &p, &s_place, &sum_limbs, &theta_bound,
                                      &transform_run, &values, &verdict]() {
            turing_verdict_build(&verdict, p, sum_limbs, measured_stage, bound.bits, theta_bound.bits,
                                 transform_run ? &values : EMBED_NULL, !em_run, s_place);
        });
        verdict.in_limbs[0] = transform_run ? values.out_limbs : sum_limbs;
        verdict.in_limbs[1] = measured_stage->layout.out_limbs;
        verdict.in_limbs[2] = (unsigned int)verdict.shared_count;
        turing_put_small(&verdict, verdict.params[0], floor_s, 1);
        turing_put_small(&verdict, verdict.params[1], step_s, 1);
        turing_put_constant(&verdict, verdict.params[2], &bound);
        turing_put_constant(&verdict, verdict.params[3], &theta_bound);
        ok = turing_load(&job, &verdict, &error);
    }
    unsigned int *const device_verdict_shared =
        ok ? turing_upload_words(&owned, verdict.shared, verdict.shared_count) : EMBED_NULL;
    unsigned int *const device_verdict =
        ok ? turing_alloc(&owned, (embed_word)((points + TURING_PADS) * verdict.layout.out_limbs)) : EMBED_NULL;
    ok = ok && (device_verdict_shared != EMBED_NULL) && (device_verdict != EMBED_NULL);
    const unsigned int verdict_limbs = ok ? verdict.layout.out_limbs : 0u;
    {
        unsigned int *const members[3] = {transform_run ? device_transform : device_sums,
                                          em_run ? device_em : device_point, device_verdict_shared};
        const unsigned long long bodies[3] = {points, points, 1ULL};
        ok = ok && turing_sweep(&verdict, members, bodies, turing_no_words, points,
                                device_verdict + TURING_PADS * verdict_limbs, checked, &error, &host_verdict);
    }
    turing_defer(ok, &host_verdict, "the verdict stage runs and the host's records equal the device's");
    TuringWords verdict_records =
        ok ? turing_copy_back(device_verdict, (embed_word)((points + TURING_PADS) * verdict_limbs)) : turing_no_words;
    // the verdicts past the pads, in the cell of verdict_records [BORROWS]
    const unsigned long long pad_words = TURING_PADS * verdict_limbs;
    const TuringWords verdicts = (verdict_records.count > pad_words)
                                     ? TuringWords{verdict_records.at + pad_words, verdict_records.count - pad_words}
                                     : turing_no_words;

    // both ways at once: the pairs' verdict beside the transform's, and the max their Z differ by
    TuringValue apart;
    apart.count = 0u;
    if (ok && pairs_run && transform_run)
    {
        (void)turing_built(&verdict_pairs, [&bound, &p, &point, &s_place, &sum_limbs, &theta_bound, &verdict_pairs]() {
            turing_verdict_build(&verdict_pairs, p, sum_limbs, &point, bound.bits, theta_bound.bits, EMBED_NULL, 1,
                                 s_place);
        });
        verdict_pairs.in_limbs[0] = sum_limbs;
        verdict_pairs.in_limbs[1] = point.layout.out_limbs;
        verdict_pairs.in_limbs[2] = (unsigned int)verdict_pairs.shared_count;
        turing_put_small(&verdict_pairs, verdict_pairs.params[0], floor_s, 1);
        turing_put_small(&verdict_pairs, verdict_pairs.params[1], step_s, 1);
        turing_put_constant(&verdict_pairs, verdict_pairs.params[2], &bound);
        turing_put_constant(&verdict_pairs, verdict_pairs.params[3], &theta_bound);
        ok = turing_load(&job, &verdict_pairs, &error);
        unsigned int *const shared =
            ok ? turing_upload_words(&owned, verdict_pairs.shared, verdict_pairs.shared_count) : EMBED_NULL;
        unsigned int *const out =
            ok ? turing_alloc(&owned, (embed_word)(points * verdict_pairs.layout.out_limbs)) : EMBED_NULL;
        unsigned int *const members[3] = {device_sums, device_point, shared};
        const unsigned long long bodies[3] = {points, points, 1ULL};
        ok =
            ok && (shared != EMBED_NULL) && (out != EMBED_NULL) &&
            turing_sweep(&verdict_pairs, members, bodies, turing_no_words, points, out, checked, &error, &host_verdict);
        TuringWords other =
            ok ? turing_copy_back(out, (embed_word)(points * verdict_pairs.layout.out_limbs)) : turing_no_words;
        // the largest |Z_transform - Z_pairs| over the cell, as limbs, and where it falls
        if (ok)
        {
            apart = turing_widest(&verdict, verdicts, &verdict_pairs, other, 6u, points);
        }
        turing_words_released(&other);
    }

    // the count stage, over the verdict records at q, q - 1 and q - 2
    if (ok)
    {
        (void)turing_built(&counted, [&counted, &p, &verdict]() { turing_count_build(&counted, p, &verdict); });
        for (unsigned int member = 0u; member < 3u; member += 1u)
        {
            counted.in_limbs[member] = verdict.layout.out_limbs;
        }
        ok = turing_load(&job, &counted, &error);
    }
    unsigned int *const device_count =
        ok ? turing_alloc(&owned, (embed_word)(points * counted.layout.out_limbs)) : EMBED_NULL;
    ok = ok && (device_count != EMBED_NULL);
    {
        unsigned int *const members[3] = {device_verdict + 2u * verdict_limbs, device_verdict + verdict_limbs,
                                          device_verdict};
        const unsigned long long bodies[3] = {points, points, points};
        ok = ok && turing_sweep(&counted, members, bodies, turing_no_words, points, device_count, checked, &error,
                                &host_count);
    }
    turing_defer(ok, &host_count, "the count stage runs and the host's records equal the device's");
    TuringWords count_records =
        ok ? turing_copy_back(device_count, (embed_word)(points * counted.layout.out_limbs)) : turing_no_words;

    marks[5] = turing_now();
    // with the listing word 2: Z' at every point, by the twist or by the pairs' sine sums, then each step's hull
    // against the margin. The slope records positioned after one empty record, which point 0's step reads as
    // uncertified
    TuringWords margin_records = {EMBED_NULL, 0ULL};
    TuringValue slope_apart;
    slope_apart.count = 0u;
    unsigned int *device_margin = EMBED_NULL;
    if (ok && sloped)
    {
        // ln s follows cos theta and sin theta where the multiple evaluation gives them
        const unsigned int log_output = transform_run ? 4u : 2u;
        unsigned int *device_sines = EMBED_NULL;
        if (pairs_sloped)
        {
            TuringWords both = turing_words_taken(2ULL * points * sum_limbs);
            for (unsigned long long lane_index = 0ULL; lane_index < points; lane_index += 1ULL)
            {
                for (unsigned int at = 0u; at < 2u; at += 1u)
                {
                    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &both.at[(2ULL * lane_index + at) * sum_limbs],
                               .src = &sine_sums[at].at[lane_index * sum_limbs],
                               .bytes = sum_limbs * EMBED_SIZEOF(unsigned int));
                }
            }
            device_sines = turing_upload(&owned, both);
            turing_words_released(&both);
            ok = (device_sines != EMBED_NULL);
        }
        if (twisted)
        {
            (void)turing_built(&slope, [&point, &shift, &slope, &twist, &verdict]() {
                turing_slope_build(&slope, &twist, &verdict, &point, shift);
            });
            slope.in_limbs[0] = twist.layout.out_limbs;
        }
        else
        {
            (void)turing_built(&slope, [&log_output, &point, &slope, &sum_limbs, &verdict]() {
                turing_slope_pairs_build(&slope, &verdict, &point, log_output, sum_limbs);
            });
            slope.in_limbs[0] = 2u * sum_limbs;
        }
        slope.in_limbs[1] = verdict.layout.out_limbs;
        slope.in_limbs[2] = point.layout.out_limbs;
        ok = ok && turing_load(&job, &slope, &error);
        const unsigned int slope_limbs = ok ? slope.layout.out_limbs : 0u;
        unsigned int *const device_slope =
            ok ? turing_alloc(&owned, (embed_word)((points + 1ULL) * slope_limbs)) : EMBED_NULL;
        ok = ok && (device_slope != EMBED_NULL);
        {
            unsigned int *const members[3] = {twisted ? device_twist : device_sines,
                                              device_verdict + TURING_PADS * verdict_limbs, device_point};
            const unsigned long long bodies[3] = {points, points, points};
            ok = ok && turing_sweep(&slope, members, bodies, turing_no_words, points, device_slope + slope_limbs,
                                    checked, &error, &host_twist);
        }
        // with both methods, Z' by the pairs beside Z' by the twist, and the max the two differ by
        if (ok && twisted && pairs_sloped)
        {
            (void)turing_built(&slope_pairs, [&log_output, &point, &slope_pairs, &sum_limbs, &verdict]() {
                turing_slope_pairs_build(&slope_pairs, &verdict, &point, log_output, sum_limbs);
            });
            slope_pairs.in_limbs[0] = 2u * sum_limbs;
            slope_pairs.in_limbs[1] = verdict.layout.out_limbs;
            slope_pairs.in_limbs[2] = point.layout.out_limbs;
            ok = turing_load(&job, &slope_pairs, &error);
            unsigned int *const out =
                ok ? turing_alloc(&owned, (embed_word)(points * slope_pairs.layout.out_limbs)) : EMBED_NULL;
            unsigned int *const members[3] = {device_sines, device_verdict + TURING_PADS * verdict_limbs, device_point};
            const unsigned long long bodies[3] = {points, points, points};
            ok =
                ok && (out != EMBED_NULL) &&
                turing_sweep(&slope_pairs, members, bodies, turing_no_words, points, out, checked, &error, &host_twist);
            TuringWords by_twist =
                ok ? turing_copy_back(device_slope + slope_limbs, (embed_word)(points * slope_limbs)) : turing_no_words;
            TuringWords by_pairs =
                ok ? turing_copy_back(out, (embed_word)(points * slope_pairs.layout.out_limbs)) : turing_no_words;
            ok = ok && (by_twist.count != 0ULL) && (by_pairs.count != 0ULL);
            if (ok)
            {
                slope_apart = turing_widest(&slope, by_twist, &slope_pairs, by_pairs, 2u, points);
            }
            turing_words_released(&by_twist);
            turing_words_released(&by_pairs);
        }
        if (ok)
        {
            (void)turing_built(&margined, [&margin, &margined, &slope, &steep, &third]() {
                turing_margin_build(&margined, &slope, third.bits, margin.bits, steep.bits);
            });
            margined.in_limbs[0] = slope_limbs;
            margined.in_limbs[1] = slope_limbs;
            margined.in_limbs[2] = (unsigned int)margined.shared_count;
            turing_put_constant(&margined, margined.params[0], &third);
            turing_put_constant(&margined, margined.params[1], &margin);
            turing_put_constant(&margined, margined.params[2], &steep);
            ok = turing_load(&job, &margined, &error);
        }
        unsigned int *const device_margin_shared =
            ok ? turing_upload_words(&owned, margined.shared, margined.shared_count) : EMBED_NULL;
        device_margin = ok ? turing_alloc(&owned, (embed_word)(points * margined.layout.out_limbs)) : EMBED_NULL;
        ok = ok && (device_margin_shared != EMBED_NULL) && (device_margin != EMBED_NULL);
        {
            unsigned int *const members[3] = {device_slope + slope_limbs, device_slope, device_margin_shared};
            const unsigned long long bodies[3] = {points, points + 1ULL, 1ULL};
            ok = ok && turing_sweep(&margined, members, bodies, turing_no_words, points, device_margin, checked, &error,
                                    &host_twist);
        }
        margin_records =
            ok ? turing_copy_back(device_margin, (embed_word)(points * margined.layout.out_limbs)) : turing_no_words;
        ok = ok && (margin_records.count != 0ULL);
        turing_defer(ok, &host_twist, "the slope and margin stages run and the host's records equal the device's");
    }

    marks[6] = turing_now();
    // the cell's first and last certified points, read from the signs
    unsigned long long first = points, last = points;
    for (unsigned long long lane_index = 0ULL; ok && (lane_index < points); lane_index += 1ULL)
    {
        const TuringValue sign = turing_output(&verdict, verdicts, lane_index, 0u);
        if ((sign.limbs[0] != 0u) && (first == points))
        {
            first = lane_index;
        }
        if (sign.limbs[0] != 0u)
        {
            last = lane_index;
        }
    }
    ok = ok && (first < points);
    sim_check(&job, ok, "the cell contains a certified point");

    turing_settle(&job);
    PlatformFile *out = ok ? platform_file_open(output, "w") : EMBED_NULL;
    int host_ranges = 1;
    if (out != EMBED_NULL)
    {
        mmgr_line_put(platform_file_line(out), "cell ");
        mmgr_line_decimal(platform_file_line(out), (embed_u64)(nu), 1u);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_decimal(platform_file_line(out), (embed_u64)(unsigned)(p), 1u);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_decimal(platform_file_line(out), (embed_u64)(points), 1u);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_decimal(platform_file_line(out), (embed_u64)(first), 1u);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_decimal(platform_file_line(out), (embed_u64)(last), 1u);
        mmgr_line_put(platform_file_line(out), "\n");
        const unsigned long long marked[3] = {first, last, 0ULL};
        const char *const names[3] = {"first", "last", "origin"};
        for (unsigned int at = 0u; at < 3u; at += 1u)
        {
            mmgr_line_put(platform_file_line(out), names[at]);
            for (unsigned int output = 0u; output < 4u; output += 1u)
            {
                turing_write_output(out, &verdict, verdicts, marked[at], output);
            }
            mmgr_line_put(platform_file_line(out), "\n");
        }
        mmgr_line_put(platform_file_line(out), "control");
        turing_write_output(out, &verdict, verdicts, 0ULL, 6u);
        turing_write_output(out, &verdict, verdicts, points / 3ULL, 6u);
        mmgr_line_put(platform_file_line(out), "\n");
        const unsigned int *const verdict_device_out = device_verdict + TURING_PADS * verdict_limbs;
        host_ranges &= turing_range(out, "low_before", &verdict, verdict_device_out, verdicts, 0ULL, first, 4u, &error);
        host_ranges &=
            turing_range(out, "low_after", &verdict, verdict_device_out, verdicts, first, points - first, 4u, &error);
        host_ranges &= turing_range(out, "high_upto", &verdict, verdict_device_out, verdicts, 1ULL, first, 5u, &error);
        host_ranges &= turing_range(out, "high_after", &verdict, verdict_device_out, verdicts, first + 1ULL,
                                    points - first - 1ULL, 5u, &error);
        const char *const zero_keys[3][2] = {
            {"zeros_upto", "zeros_after"}, {"zeros_q_upto", "zeros_q_after"}, {"zeros_p_upto", "zeros_p_after"}};
        for (unsigned int output = 0u; output < 3u; output += 1u)
        {
            host_ranges &= turing_range(out, zero_keys[output][0], &counted, device_count, count_records, 0ULL,
                                        first + 1ULL, output, &error);
            host_ranges &= turing_range(out, zero_keys[output][1], &counted, device_count, count_records, first + 1ULL,
                                        points - first - 1ULL, output, &error);
        }
        host_ranges &= turing_range(out, "loose", &counted, device_count, count_records, first + 1ULL,
                                    points - first - 1ULL, 3u, &error);
        // with the listing word 2, the steps past F that are clean, and those flagged
        if (sloped)
        {
            host_ranges &= turing_range(out, "clean", &margined, device_margin, margin_records, first + 1ULL,
                                        points - first - 1ULL, 0u, &error);
            host_ranges &= turing_range(out, "flagged", &margined, device_margin, margin_records, first + 1ULL,
                                        points - first - 1ULL, 1u, &error);
            host_ranges &= turing_range(out, "single", &margined, device_margin, margin_records, first + 1ULL,
                                        points - first - 1ULL, 2u, &error);
        }
        mmgr_line_put(platform_file_line(out), "host ");
        mmgr_line_decimal_signed(platform_file_line(out), (embed_i64)(int)(host_pole));
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_decimal_signed(platform_file_line(out), (embed_i64)(int)(host_point));
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_decimal_signed(platform_file_line(out), (embed_i64)(int)(host_pair));
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_decimal_signed(platform_file_line(out), (embed_i64)(int)(host_sums));
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_decimal_signed(platform_file_line(out), (embed_i64)(int)(host_os));
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_decimal_signed(platform_file_line(out), (embed_i64)(int)(host_em));
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_decimal_signed(platform_file_line(out), (embed_i64)(int)(host_verdict));
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_decimal_signed(platform_file_line(out), (embed_i64)(int)(host_count));
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_decimal_signed(platform_file_line(out), (embed_i64)(int)(host_ranges));
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_decimal_signed(platform_file_line(out), (embed_i64)(int)(host_twist));
        mmgr_line_put(platform_file_line(out), "\n");
        // the seconds to each mark from the one before, then those of the program loads and of the checks of the host.
        // Then the run in full before the output, and of the load, the imprint and the layout
        mmgr_line_put(platform_file_line(out), "seconds");
        for (unsigned int at = 1u; at < 7u; at += 1u)
        {
            mmgr_line_put(platform_file_line(out), " ");
            mmgr_line_fixed(platform_file_line(out), (double)(marks[at] - marks[at - 1u]), 3u, 0u, EMBED_FALSE);
        }
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_fixed(platform_file_line(out), (double)(turing_load_seconds), 3u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_fixed(platform_file_line(out), (double)(turing_check_seconds), 3u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_fixed(platform_file_line(out), (double)(turing_now() - marks[0]), 3u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_fixed(platform_file_line(out), (double)(turing_imprint_seconds), 3u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_fixed(platform_file_line(out), (double)(turing_layout_seconds), 3u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_file_line(out), "\n");
        // the programs the run loaded onto the device, and those it found loaded by an earlier run of the process
        mmgr_line_put(platform_file_line(out), "programs ");
        mmgr_line_decimal(platform_file_line(out), (embed_u64)(unsigned)(turing_loads), 1u);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_decimal(platform_file_line(out), (embed_u64)(unsigned)(turing_reuses), 1u);
        mmgr_line_put(platform_file_line(out), "\n");
        mmgr_line_put(platform_file_line(out), "steps ");
        mmgr_line_decimal(platform_file_line(out), (embed_u64)(unsigned)(pole.layout.steps), 1u);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_decimal(platform_file_line(out), (embed_u64)(unsigned)(point.layout.steps), 1u);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_decimal(platform_file_line(out), (embed_u64)(unsigned)(pairs_run ? pair.layout.steps : 0u), 1u);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_decimal(platform_file_line(out), (embed_u64)(unsigned)(verdict.layout.steps), 1u);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_decimal(platform_file_line(out), (embed_u64)(unsigned)(counted.layout.steps), 1u);
        for (unsigned int at = 0u; at < report.count; at += 1u)
        {
            mmgr_line_put(platform_file_line(out), " ");
            mmgr_line_decimal(platform_file_line(out), (embed_u64)(unsigned)(report.steps[at]), 1u);
        }
        if (em_run)
        {
            mmgr_line_put(platform_file_line(out), " ");
            mmgr_line_decimal(platform_file_line(out), (embed_u64)(unsigned)(em.layout.steps), 1u);
        }
        mmgr_line_put(platform_file_line(out), "\n");
        if (apart.count != 0u)
        {
            mmgr_line_put(platform_file_line(out), "apart");
            turing_hex(out, apart.limbs, apart.count - 1u);
            mmgr_line_put(platform_file_line(out), " ");
            mmgr_line_decimal(platform_file_line(out), (embed_u64)(unsigned)(apart.limbs[apart.count - 1u]), 1u);
            mmgr_line_put(platform_file_line(out), "\n");
        }
        if (slope_apart.count != 0u)
        {
            mmgr_line_put(platform_file_line(out), "slope_apart");
            turing_hex(out, slope_apart.limbs, slope_apart.count - 1u);
            mmgr_line_put(platform_file_line(out), " ");
            mmgr_line_decimal(platform_file_line(out), (embed_u64)(unsigned)(slope_apart.limbs[slope_apart.count - 1u]),
                              1u);
            mmgr_line_put(platform_file_line(out), "\n");
        }
        // each point, where the input asks: its sign, S, Z and `w = exp(i theta) F`, read from its verdict record. With
        // the twist, `exp(i theta) F' / 2^shift` from its twist record. With the listing word 2, last, the flag of the
        // step that ends at it
        if (twisted)
        {
            mmgr_line_put(platform_file_line(out), "twist ");
            mmgr_line_decimal(platform_file_line(out), (embed_u64)(unsigned)(shift), 1u);
            mmgr_line_put(platform_file_line(out), "\n");
        }
        const unsigned int point_outputs[5] = {0u, 1u, 6u, 7u, 8u};
        for (unsigned long long lane_index = 0ULL; listing && (lane_index < points); lane_index += 1ULL)
        {
            mmgr_line_put(platform_file_line(out), "point");
            for (unsigned int at = 0u; at < 5u; at += 1u)
            {
                turing_write_output(out, &verdict, verdicts, lane_index, point_outputs[at]);
            }
            for (unsigned int at = 0u; twisted && (at < 2u); at += 1u)
            {
                turing_write_output(out, &twist, twist_records, lane_index, at);
            }
            if (sloped)
            {
                turing_write_output(out, &margined, margin_records, lane_index, 1u);
            }
            for (unsigned int at = 2u; bracketed && (at < 4u); at += 1u)
            {
                turing_write_output(out, &verdict, verdicts, lane_index, at);
            }
            mmgr_line_put(platform_file_line(out), "\n");
        }
        (void)platform_file_close(out);
    }
    sim_check(&job, out != EMBED_NULL, "the cell's sums are written out");
    sim_check(&job, host_ranges, "the host's sums over the cell's ranges equal the device's word for word");

    for (unsigned int at = 0u; at < owned.count; at += 1u)
    {
        platform_device_given(owned.device[at], platform_place_g_program_owner);
    }
    turing_release(&pole);
    turing_release(&point);
    turing_release(&pair);
    turing_release(&em);
    turing_release(&verdict);
    turing_release(&counted);
    turing_release(&verdict_pairs);
    turing_release(&pole_twist);
    turing_release(&twist);
    turing_release(&slope);
    turing_release(&slope_pairs);
    turing_release(&margined);
    turing_released(input_cell);
    turing_released(constants);
    turing_words_released(&listed_j);
    turing_words_released(&sums);
    turing_words_released(&sine_sums[0]);
    turing_words_released(&sine_sums[1]);
    turing_words_released(&twist_records);
    turing_words_released(&verdict_records);
    turing_words_released(&count_records);
    turing_words_released(&margin_records);
    return sim_close(&job, "exact_zeta_turing");
}

// A line of `in` without its end, in `line` of TURING_LINE_BYTES bytes. The result is 0 at the end of the input. A line
// past the bound stops the process with its bound
static int turing_line(PlatformFile *in, char *line)
{
    if ((in == EMBED_NULL) || (platform_file_text_read(line, (int)TURING_LINE_BYTES, in) == EMBED_NULL))
    {
        return 0;
    }
    embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = line, .cap = TURING_LINE_BYTES);
    const int ended = (length > 0u) && (line[length - 1u] == '\n');
    if (!ended && !platform_file_ended(in))
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "  exact_zeta_turing: a line of the input passes ");
            mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(TURING_LINE_BYTES), 1u);
            mmgr_line_put(&error_line, " bytes\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        platform_process_ended(1);
    }
    // the end of the line, a newline and a carriage return before it, cut from the line
    length -= ended ? 1u : 0u;
    length -= ((length > 0u) && (line[length - 1u] == '\r')) ? 1u : 0u;
    line[length] = '\0';
    return 1;
}

// The pool of the program. The record programs of a cell compile with temporary cells past 72 MB
extern "C" unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 30u;
}

// The pool of the device. The record programs, the code generator of the device and the parts of each run take their
// cells from it
extern "C" unsigned long long device_pool_bytes(void)
{
    return 2ULL << 30u;
}

int program_main(int count, char **arguments)
{
    int code = 2;
    if (count == 3)
    {
        code = turing_job(arguments[1], arguments[2]);
    }
    else if ((count == 2) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = arguments[1],
                                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "serve", .ci = EMBED_FALSE)))
    {
        // a run for each two read lines, the path of its input and that of its output. The code answers each with the
        // line "done" and its code, once it writes its output
        code = 0;
        // the two paths of a run, each a line of a fixed bound
        static char input[TURING_LINE_BYTES];
        static char output[TURING_LINE_BYTES];
        PlatformFile *const requests = platform_file_input(0);
        while (turing_line(requests, input) && turing_line(requests, output))
        {
            const int done = turing_job(input, output);
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "done ");
                mmgr_line_decimal_signed(output_line, done);
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            platform_line_flushed();
            code = (done != 0) ? done : code;
        }
        (void)platform_file_close(requests);
    }
    else
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "  usage: exact_zeta_turing <input> <output>, or exact_zeta_turing serve\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
    }
    turing_forget();
    return code;
}

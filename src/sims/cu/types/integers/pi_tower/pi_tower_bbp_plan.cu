// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pi_tower_bbp_plan.cu: the BBP program arranged and planned
#include "../../../../../../includes/platform/platform_device.h"
#include "memoria_operor/memoria_operor.h"
#include "pi_tower_internal.h"

// the four denominators' offsets, 8 i + j
static const unsigned int s_pi_tower_bbp_offset[4] = {1u, 4u, 5u, 6u};

// The steps of the program that a build writes. The builds write one program at a time, and keymath copies the steps
// into the key that it encodes
static PiTowerSteps s_steps;

// the table of steps, empty, for the next build [BORROWS]
static PiTowerSteps *pi_tower_steps_begun(void)
{
    s_steps.count = 0u;
    return &s_steps;
}

// keymath encodes the program, its last step the output, and the scheduler arranges its registers. The scheduler uses
// a register again after its last reader runs
static int pi_tower_program_build(PiTowerProgram *program, const PiTowerSteps *steps, const unsigned int *field_bits,
                                  unsigned int members, const unsigned int *in_limbs, const EngineRecordTable *tables,
                                  unsigned int table_count, EngineError *error)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = program, .bytes = EMBED_SIZEOF(*program), .val = 0);
    const unsigned int count = steps->count;
    const unsigned int output = count - 1u;
    const unsigned int field_offset[1] = {0u};
    const KeymathRecordRequest encode_request = {steps->step, count,       field_bits,    1u,   members, &output, 1u,
                                                 tables,      table_count, &program->key, error};
    if (keymath_record_encode(&encode_request) == KEYMATH_ERROR)
    {
        return 0;
    }
    const KeyScheduleRecordRequest layout_request = {&program->key,    field_offset, 1u, in_limbs, 1,
                                                     &program->layout, error};
    if (key_schedule_record_layout(&layout_request) == KEY_SCHEDULE_ERROR)
    {
        keymath_record_release(&program->key);
        return 0;
    }
    return 1;
}

static void pi_tower_program_free(PiTowerProgram *program)
{
    cycle_record_release(program->record);
    key_schedule_record_release(&program->layout);
    keymath_record_release(&program->key);
    program->record = EMBED_NULL;
}

void pi_tower_bbp_free(PiTowerBbp *bbp)
{
    pi_tower_program_free(&bbp->term);
    pi_tower_program_free(&bbp->tail);
    pi_tower_program_free(&bbp->pair);
}

// the term lane: field 0 is i
static int pi_tower_bbp_term_build(PiTowerBbp *bbp, EngineError *error)
{
    PiTowerSteps *const steps = pi_tower_steps_begun();
    const unsigned int index = pi_tower_field(steps, 0u, 0u);
    const unsigned int position = pi_tower_constant(steps, bbp->position);
    const unsigned int exponent = pi_tower_step(steps, ENGINE_RECORD_DIFFERENCE, position, index);
    const unsigned int nibbles = (bbp->position_bits + 3u) / 4u;
    // 16^nibbles is above every exponent. A quotient by any lower power of 16 leaves a whole nibble to index by
    const unsigned int above = pi_tower_constant(steps, pi_tower_power_two(4u * nibbles));
    const unsigned int guarded = pi_tower_step(steps, ENGINE_RECORD_SUM, exponent, above);
    const unsigned int eight = pi_tower_step(steps, ENGINE_RECORD_CONSTANT, 8u, 0u);
    const unsigned int eighth = pi_tower_step(steps, ENGINE_RECORD_PRODUCT, eight, index);
    const unsigned int one = pi_tower_step(steps, ENGINE_RECORD_CONSTANT, 1u, 0u);
    unsigned int modulus[4];
    unsigned int residue[4];
    for (unsigned int type = 0u; type < 4u; type += 1u)
    {
        const unsigned int offset = pi_tower_step(steps, ENGINE_RECORD_CONSTANT, s_pi_tower_bbp_offset[type], 0u);
        modulus[type] = pi_tower_step(steps, ENGINE_RECORD_SUM, eighth, offset);
        residue[type] = one;
    }
    // 16^e from the top nibble down: r becomes r^16 . 16^(the nibble), each square and product taken mod 8 i + j
    for (unsigned int nibble = nibbles; nibble > 0u; nibble -= 1u)
    {
        const unsigned int place = pi_tower_constant(steps, pi_tower_power_two(4u * (nibble - 1u)));
        const unsigned int digit = pi_tower_step(steps, ENGINE_RECORD_QUOTIENT, guarded, place);
        const unsigned int power = pi_tower_step(steps, ENGINE_RECORD_TABLE, digit, 0u);
        for (unsigned int type = 0u; type < 4u; type += 1u)
        {
            for (unsigned int square = 0u; square < 4u; square += 1u)
            {
                const unsigned int squared = pi_tower_step(steps, ENGINE_RECORD_PRODUCT, residue[type], residue[type]);
                residue[type] = pi_tower_step(steps, ENGINE_RECORD_REMAINDER, squared, modulus[type]);
            }
            const unsigned int raised = pi_tower_step(steps, ENGINE_RECORD_PRODUCT, residue[type], power);
            residue[type] = pi_tower_step(steps, ENGINE_RECORD_REMAINDER, raised, modulus[type]);
        }
    }
    const unsigned int unit = pi_tower_constant(steps, pi_tower_power_two(bbp->fraction_bits));
    unsigned int fraction[4];
    for (unsigned int type = 0u; type < 4u; type += 1u)
    {
        const unsigned int scaled = pi_tower_step(steps, ENGINE_RECORD_PRODUCT, residue[type], unit);
        fraction[type] = pi_tower_step(steps, ENGINE_RECORD_QUOTIENT, scaled, modulus[type]);
    }
    pi_tower_bbp_combine(steps, fraction, bbp->fraction_bits);
    // 16^v for a nibble v, below 2^61
    unsigned int values[32];
    for (unsigned int row = 0u; row < 16u; row += 1u)
    {
        const unsigned long long power = 1ULL << (4u * row);
        // the low and high halves of the word each fit a limb
        values[2u * row] = (unsigned int)(power & 0xFFFFFFFFULL);
        values[(2u * row) + 1u] = (unsigned int)(power >> 32u);
    }
    const EngineRecordTable table = {4u, 61u, values};
    const unsigned int field_bits[1] = {bbp->position_bits};
    const unsigned int in_limbs[ENGINE_RECORD_MEMBERS_MAX] = {bbp->in_limbs, 0u, 0u};
    return pi_tower_program_build(&bbp->term, steps, field_bits, 1u, in_limbs, &table, 1u, error);
}

// the tail lane: field 0 is t, the term d + t
static int pi_tower_bbp_tail_build(PiTowerBbp *bbp, EngineError *error)
{
    PiTowerSteps *const steps = pi_tower_steps_begun();
    const unsigned int ahead = pi_tower_field(steps, 0u, 0u);
    const unsigned int position = pi_tower_constant(steps, bbp->position);
    const unsigned int index = pi_tower_step(steps, ENGINE_RECORD_SUM, position, ahead);
    const unsigned int eight = pi_tower_step(steps, ENGINE_RECORD_CONSTANT, 8u, 0u);
    const unsigned int eighth = pi_tower_step(steps, ENGINE_RECORD_PRODUCT, eight, index);
    const unsigned int scale = pi_tower_step(steps, ENGINE_RECORD_TABLE, ahead, 0u);
    const unsigned int unit = pi_tower_constant(steps, pi_tower_power_two(bbp->fraction_bits));
    unsigned int fraction[4];
    for (unsigned int type = 0u; type < 4u; type += 1u)
    {
        const unsigned int offset = pi_tower_step(steps, ENGINE_RECORD_CONSTANT, s_pi_tower_bbp_offset[type], 0u);
        const unsigned int modulus = pi_tower_step(steps, ENGINE_RECORD_SUM, eighth, offset);
        const unsigned int below = pi_tower_step(steps, ENGINE_RECORD_PRODUCT, modulus, scale);
        fraction[type] = pi_tower_step(steps, ENGINE_RECORD_QUOTIENT, unit, below);
    }
    pi_tower_bbp_combine(steps, fraction, bbp->fraction_bits);
    // 16^v for every v the tail's field can represent
    const unsigned int rows = 1u << bbp->tail_bits;
    const unsigned int out_bits = (4u * (rows - 1u)) + 1u;
    const unsigned int row_limbs = (out_bits + 31u) / 32u;
    // the table's rows in a cell of the temporary tier, every limb 0, as keymath copies the table into the key
    unsigned int *const values =
        (unsigned int *)platform_cell_cleared((unsigned long long)rows * row_limbs, EMBED_SIZEOF(unsigned int),
                                              (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (values == EMBED_NULL)
    {
        pi_tower_refused("the pool gave no cell");
    }
    for (unsigned int row = 0u; row < rows; row += 1u)
    {
        values[((embed_word)row * row_limbs) + ((4u * row) / 32u)] = 1u << ((4u * row) % 32u);
    }
    const EngineRecordTable table = {bbp->tail_bits, out_bits, values};
    const unsigned int field_bits[1] = {bbp->tail_bits};
    const unsigned int in_limbs[ENGINE_RECORD_MEMBERS_MAX] = {1u, 0u, 0u};
    const int built = pi_tower_program_build(&bbp->tail, steps, field_bits, 1u, in_limbs, &table, 1u, error);
    pi_tower_given(values);
    return built;
}

// the pair lane: two lanes' sums, members 0 and 1, added mod 2^W
static int pi_tower_bbp_pair_build(PiTowerBbp *bbp, EngineError *error)
{
    PiTowerSteps *const steps = pi_tower_steps_begun();
    const unsigned int left = pi_tower_field(steps, 0u, 0u);
    const unsigned int right = pi_tower_field(steps, 0u, 1u);
    const unsigned int sum = pi_tower_step(steps, ENGINE_RECORD_SUM, left, right);
    pi_tower_step(steps, ENGINE_RECORD_WRAP, sum, bbp->fraction_bits);
    const unsigned int field_bits[1] = {bbp->fraction_bits + 1u};
    const unsigned int in_limbs[ENGINE_RECORD_MEMBERS_MAX] = {bbp->out_limbs, bbp->out_limbs, 0u};
    return pi_tower_program_build(&bbp->pair, steps, field_bits, 2u, in_limbs, EMBED_NULL, 0u, error);
}

// E = 4 (N + T) + 1. Each of the N + T lanes floors four fractions with the weights 4, 2, 1 and 1. The lane is then
// off by less than 4 units either way, and the terms past the tail add less than 1
PiWide pi_tower_bbp_error(const PiTowerBbp *bbp)
{
    const PiWide lanes = pi_tower_sum(bbp->terms, pi_tower_unsigned(bbp->tail_terms));
    return pi_tower_sum(pi_tower_product(lanes, pi_tower_unsigned(4ULL)), pi_tower_unsigned(1ULL));
}

// The run at hex position d, from d alone. W contains PI_TOWER_BBP_CERTIFIED bits past the error with
// PI_TOWER_BBP_GUARD to spare. The tail runs until 16^T >= 2^(W + 8)
int pi_tower_bbp_plan(PiTowerBbp *bbp, const PiWide &position, unsigned long long lanes, EngineError *error)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = bbp, .bytes = EMBED_SIZEOF(*bbp), .val = 0);
    bbp->position = position;
    bbp->terms = pi_tower_sum(position, pi_tower_unsigned(1ULL));
    const unsigned int position_bits = pi_tower_bit_length(position);
    bbp->position_bits = (position_bits == 0u) ? 1u : position_bits;
    bbp->lanes = lanes;
    for (unsigned int limbs = 2u;; limbs += 1u)
    {
        bbp->fraction_bits = (32u * limbs) - 1u;
        bbp->tail_terms = (bbp->fraction_bits + 11u) / 4u;
        bbp->out_limbs = limbs;
        if (bbp->fraction_bits >=
            (PI_TOWER_BBP_CERTIFIED + PI_TOWER_BBP_GUARD + pi_tower_bit_length(pi_tower_bbp_error(bbp))))
        {
            break;
        }
    }
    bbp->tail_bits = pi_tower_bit_length(pi_tower_unsigned(bbp->tail_terms));
    bbp->in_limbs = (bbp->position_bits + 31u) / 32u;
    if (pi_tower_bbp_term_build(bbp, error) == 0)
    {
        return 0;
    }
    if (pi_tower_bbp_tail_build(bbp, error) == 0)
    {
        pi_tower_program_free(&bbp->term);
        return 0;
    }
    if (pi_tower_bbp_pair_build(bbp, error) == 0)
    {
        pi_tower_program_free(&bbp->term);
        pi_tower_program_free(&bbp->tail);
        return 0;
    }
    return 1;
}

// The most device bytes that pi_tower_bbp_sum holds at once, in the order of its takes. Each load holds the records
// before it. Then the inputs of the lanes, two buffers of sums, the index of the pair program and the total stay beside
// the three records. A run of the most lanes goes beside them
unsigned long long pi_tower_bbp_bytes(const PiTowerBbp *bbp)
{
    unsigned long long held = 0ULL;
    unsigned long long most = 0ULL;
    const EngineRecordLayout *const layouts[3] = {&bbp->term.layout, &bbp->tail.layout, &bbp->pair.layout};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        const unsigned long long load = held + cycle_record_load_bytes(layouts[at]);
        most = (load > most) ? load : most;
        held += cycle_record_bytes(layouts[at]);
    }
    const unsigned long long sum_bytes = bbp->out_limbs * EMBED_SIZEOF(unsigned int);
    held += platform_cell_bytes(bbp->lanes * bbp->in_limbs * EMBED_SIZEOF(unsigned int)) +
            (2ULL * platform_cell_bytes((bbp->lanes + 1ULL) * sum_bytes)) +
            platform_cell_bytes((bbp->lanes + 1ULL) * EMBED_SIZEOF(unsigned int)) + platform_cell_bytes(sum_bytes);
    const unsigned long long lanes = (bbp->tail_terms > bbp->lanes) ? bbp->tail_terms : bbp->lanes;
    const unsigned long long run = held + cycle_record_run_bytes(bbp->out_limbs, lanes);
    return (run > most) ? run : most;
}

// every lane's integer, first + lane, in limbs of 32 bits from the low
PLATFORM_DEVICE_KERNEL(pi_tower_bbp_count, unsigned int *out, unsigned long long count, unsigned int limbs,
                       unsigned long long first)
#if defined(__CUDACC__)
{
    const unsigned long long stride = (unsigned long long)gridDim.x * blockDim.x;
    for (unsigned long long lane = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x; lane < count;
         lane += stride)
    {
        const unsigned long long value = first + lane;
        unsigned int *const place = &out[lane * limbs];
        // the low and high halves of the word each fit a limb
        place[0] = (unsigned int)(value & 0xFFFFFFFFULL);
        for (unsigned int limb = 1u; limb < limbs; limb += 1u)
        {
            place[limb] = (limb == 1u) ? (unsigned int)(value >> 32u) : 0u;
        }
    }
}
#endif

int pi_tower_bbp_counted(SimResults *results, unsigned int *out, unsigned long long count, unsigned int limbs,
                         unsigned long long first)
{
    const unsigned long long blocks = sim_launch_blocks(count, 256ULL);
    // at max 4096 blocks. The count fits an unsigned int
    PLATFORM_DEVICE_LAUNCH(pi_tower_bbp_count, (unsigned int)((blocks < 4096ULL) ? blocks : 4096ULL), 256u, 0u, out,
                           count, limbs, first);
    return sim_status_check(results, !platform_device_waited(), "engine: the lanes' integers");
}

// The sums of count lanes in buffers[0], reduced to one by rounds of the pair program, the buffers in turn. The answer
// is the buffer that the one sum lands in, or EMBED_NULL
unsigned int *pi_tower_bbp_reduce(SimResults *results, const PiTowerBbp *bbp, unsigned int *const *buffers,
                                  const unsigned int *index, unsigned long long count, EngineError *error)
{
    unsigned int from = 0u;
    unsigned long long left = count;
    while (left > 1ULL)
    {
        const unsigned long long pairs = left / 2ULL;
        // lane k reads index 2 k and 2 k + 1, lanes 2 k and 2 k + 1 of the buffer
        const CycleRecordRunRequest run = {bbp->pair.record,
                                           {buffers[from], buffers[from], EMBED_NULL},
                                           {left, left, 0ULL},
                                           index,
                                           pairs,
                                           buffers[1u - from],
                                           error};
        if (cycle_record_run(&run) == CYCLE_ERROR)
        {
            sim_check(results, 0, "engine: the pair program adds a sweep's lanes");
            return EMBED_NULL;
        }
        // the odd lane out rides into the next round unpaired
        if (((left & 1ULL) != 0ULL) &&
            !sim_status_check(results,
                              !platform_device_copied(&buffers[1u - from][pairs * bbp->out_limbs],
                                                      &buffers[from][(left - 1ULL) * bbp->out_limbs],
                                                      bbp->out_limbs * EMBED_SIZEOF(unsigned int)),
                              "engine: the odd lane"))
        {
            return EMBED_NULL;
        }
        left = pairs + (left & 1ULL);
        from = 1u - from;
    }
    return buffers[from];
}

// the sum read from the device: the pair program's two's complement over W + 1 bits, taken mod 2^W
int pi_tower_bbp_read(SimResults *results, const PiTowerBbp *bbp, const unsigned int *total, PiWide *sum)
{
    if (bbp->out_limbs > ORIOR_EXACT_LIMBS)
    {
        pi_tower_refused("a lane's sum passes the exact width");
    }
    // the limbs land in an integer of their own, and the sum takes it only where the read succeeds
    PiWide read;
    orior_exact_zero(&read);
    if (!sim_status_check(results,
                          !platform_device_crossed_out(read.limb, total, bbp->out_limbs * EMBED_SIZEOF(unsigned int)),
                          "engine: the sum read back"))
    {
        return 0;
    }
    int zero = 1;
    // W = 32 k - 1. The sign's bit W is the top limb's top bit
    read.limb[bbp->out_limbs - 1u] &= 0x7FFFFFFFu;
    for (unsigned int limb = 0u; limb < bbp->out_limbs; limb += 1u)
    {
        zero = zero && (read.limb[limb] == 0u);
    }
    read.sign = (zero != 0) ? 0 : 1;
    *sum = read;
    return 1;
}

// a progress line: the terms done, the rate, and the terms and the time to go at that rate
void pi_tower_bbp_progress(SimResults *results, const PiTowerBbp *bbp, const PiTowerBbpRun *run)
{
    // a run's seconds are non-negative and far below 2^64 microseconds. The floor fits the word
    const unsigned long long micros = (unsigned long long)(run->seconds * 1000000.0);
    const PiWide left = pi_tower_difference(bbp->terms, pi_tower_unsigned(run->done));
    mmgr_line_put(&results->line, "    ");
    pi_tower_print_decimal(&results->line, pi_tower_unsigned(run->done));
    mmgr_line_put(&results->line, " of ");
    pi_tower_print_decimal(&results->line, bbp->terms);
    mmgr_line_put(&results->line, " terms in ");
    mmgr_line_decimal(&results->line, run->sweeps, 1u);
    mmgr_line_put(&results->line, " cycles and ");
    sim_fraction_print(&results->line, micros, 1000000ULL, 3u);
    mmgr_line_put(&results->line, " s, ");
    pi_tower_print_exponent(&results->line,
                            pi_tower_product(pi_tower_unsigned(run->done), pi_tower_unsigned(1000000ULL)),
                            pi_tower_unsigned((micros == 0ULL) ? 1ULL : micros));
    mmgr_line_put(&results->line, " terms a second");
    if ((left.sign != 0) && (run->done != 0ULL))
    {
        // the years left: left . micros / (done . 10^6 . 31557600)
        mmgr_line_put(&results->line, "; ");
        pi_tower_print_exponent(&results->line, left, pi_tower_unsigned(1ULL));
        mmgr_line_put(&results->line, " left, ");
        pi_tower_print_exponent(&results->line, pi_tower_product(left, pi_tower_unsigned(micros)),
                                pi_tower_product(pi_tower_unsigned(run->done), pi_tower_unsigned(31557600000000ULL)));
        mmgr_line_put(&results->line, " years at this rate");
    }
    mmgr_line_ch(&results->line, '\n');
    sim_flush(results);
}

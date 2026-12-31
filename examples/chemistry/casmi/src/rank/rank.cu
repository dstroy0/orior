// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// rank.cu: casmi_driver --rank. Each query molecule's train structures, ranked by their reference spectra against the
// molecule's own, read from the parquet files themselves. Every double is its 64 stored bits, m 2^(E - 1075) exactly:
// m its mantissa and E its exponent. Every value is an exact integer on the record machine and every verdict a sign
// the device returned. The host moves record numbers by those signs and does nothing else to a value.
//
// - ion: I = 10 x sum (molecules x f_k + a_k) x M_k - charge x e. Every candidate formula with every query adduct,
//   in 10^-16 Da, the CODATA 2022 electron.
// - window: the query's precursor x = n / d, n its mantissa and d = 2^(1075 - E). D = n |z| 10^16 - I d and N = I d.
//   The formula is inside where D / N is inside the envelope of the query's mode, by two COMPARE signs.
// - match: every query peak q against every peak r of every reference spectrum the window names, each m/z n / d.
//   `e = n_q d_r - n_r d_q` against `n_r d_q` by the same two signs, and `w = (1 - c_high)(1 + c_low) I_q I_r`.
//   Each intensity m 2^s on its row's least power of two, s its exponent above the row's least.
// - peak: each query peak's heaviest w by a COMPARE tournament.
// - sum: M = the sum of a pair's retained w. Q and R = the sums of I^2 over each spectrum's peaks.
// - score: (M^2, Q R), put in order by COMPARE(M_a^2 Q_b R_b, M_b^2 Q_a R_a). A row's power of two cancels in it.
// - list: a molecule's structures, the scored by repeated tournaments heaviest first, then the unscored in structure
//   order, the first 25 written.
//
// validate reserves the cfg's query library and places each molecule's answer in its list. Test reads the test file
// after the train file. It ranks its molecules against every spectrum of the train file and writes their lists' SMILES

#include "platform/platform.h"
#include "embed_types.h"
#include "rank.h"
#include "rank_internal.h"

#include "formats/cfg_json/cfg_json.h"
#include "../../../../../src/cu/engine/engine.h"
#include "../mass/mass.h"

#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#define RANK_ENVELOPE_LIMBS 8u
#define RANK_TOKENS_MAX 1024u
#define RANK_PATH_BYTES 1024u
#define RANK_TERMS_MAX (2u * CASMI_FORMULA_ELEMENTS_MAX)
#define RANK_ADDUCTS_MAX 64u

// The device bytes the job declares past its pool. Every cell of the run comes from the pool, which the process holds
// as it submits the job. The record programs that the run loads take the bytes past it
#define RANK_DECLARED (256ULL << 20u)

typedef struct
{
    OriorExactInteger part[RANK_ENVELOPE_FIELDS];
} RankEnvelope;

// one isotope of an ion: the formula's and the adduct's counts of it
typedef struct
{
    unsigned int isotope;
    long long formula;
    long long adduct;
} RankTerm;

// the larger of two counts
static unsigned int rank_larger(unsigned int one, unsigned int other)
{
    return (one > other) ? one : other;
}

// the smaller of two counts
static unsigned int rank_smaller(unsigned int one, unsigned int other)
{
    return (one < other) ? one : other;
}

int rank_number_order(const void *left, const void *right)
{
    const unsigned int one = *(const unsigned int *)left;
    const unsigned int other = *(const unsigned int *)right;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// 1 where `wanted` is among the `count` sorted numbers at `numbers`
static int rank_number_found(const unsigned int *numbers, unsigned long long count, unsigned int wanted)
{
    unsigned long long low = 0ULL;
    unsigned long long high = count;
    while (low < high)
    {
        const unsigned long long middle = low + ((high - low) / 2ULL);
        low = (numbers[middle] < wanted) ? (middle + 1ULL) : low;
        high = (numbers[middle] < wanted) ? high : middle;
    }
    return (low < count) && (numbers[low] == wanted);
}

// the `count` cells at `cells` given back
static void rank_cells_given(void *const *cells, unsigned int count)
{
    for (unsigned int each = 0u; each < count; each += 1u)
    {
        rank_cell_released(cells[each]);
    }
}

// ---- reading ----

static int rank_hex_read(const char *text, OriorExactInteger *value)
{
    orior_exact_zero(value);
    const char *at = text;
    const int negative = (*at == '-');
    at += negative ? 1 : 0;
    if ((at[0] != '0') || (at[1] != 'x'))
    {
        return 0;
    }
    at += 2;
    const embed_word digits = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if ((digits == 0u) || (digits > (RANK_ENVELOPE_LIMBS * 8u)))
    {
        return 0;
    }
    for (embed_word digit = 0u; digit < digits; digit += 1u)
    {
        // Explicit casts read the byte as its code point, and the folded letter as a count from 'a'
        const embed_u8 digit_char = (embed_u8)at[digits - 1u - digit];
        const int nibble = !EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_HEX, .byte = digit_char) ? -1
                           : EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = digit_char)
                               ? (int)(digit_char - '0')
                               : 10 + (int)(EMBED_CALL(ascii.lower, AsciiCfg, .byte = digit_char) - 'a');
        if (nibble < 0)
        {
            return 0;
        }
        value->limb[digit / 8u] |= (unsigned int)nibble << (4u * (unsigned int)(digit % 8u));
    }
    value->sign = 0;
    for (unsigned int limb = 0u; limb < RANK_ENVELOPE_LIMBS; limb += 1u)
    {
        value->sign = (value->limb[limb] != 0u) ? 1 : value->sign;
    }
    value->sign = negative ? -value->sign : value->sign;
    return 1;
}

static int rank_cfg_string(const char *text, const CfgJsonToken *tokens, unsigned int block, const char *name,
                           char *out)
{
    const unsigned int value = (block != 0u) ? cfg_json_member(text, tokens, block, name) : 0u;
    return (value != 0u) && cfg_json_string(text, &tokens[value], out, RANK_PATH_BYTES);
}

static unsigned int rank_terms_merge(const CasmiFormula *formula, const CasmiAdduct *adduct, RankTerm *term)
{
    unsigned int count = 0u;
    for (unsigned int index = 0u; index < (formula->element_count + adduct->terms.element_count); index += 1u)
    {
        const int from_formula = index < formula->element_count;
        const unsigned int at = from_formula ? index : (index - formula->element_count);
        const unsigned int named = from_formula ? formula->isotope[at] : adduct->terms.isotope[at];
        const long long term_count = from_formula ? formula->count[at] : adduct->terms.count[at];
        unsigned int entry = 0u;
        while ((entry < count) && (term[entry].isotope != named))
        {
            entry += 1u;
        }
        if (entry == count)
        {
            term[entry].isotope = named;
            term[entry].formula = 0LL;
            term[entry].adduct = 0LL;
            count += 1u;
        }
        term[entry].formula += from_formula ? term_count : 0LL;
        term[entry].adduct += from_formula ? 0LL : term_count;
    }
    return count;
}

static unsigned int rank_magnitude_bits(long long value)
{
    return exact_record_bits_of((value < 0LL) ? (unsigned long long)(-value) : (unsigned long long)value);
}

void rank_exact_signed(long long value, OriorExactInteger *out)
{
    rank_exact_of((value < 0LL) ? (unsigned long long)(-value) : (unsigned long long)value, out);
    out->sign = (value < 0LL) ? -out->sign : out->sign;
}

// The match's inside is (1 - high)(1 + low) of two signs of -1 or +1: 4 where the peaks match and 0 elsewhere. A
// retained weight is 4 I_q I_r and M^2 over Q R is 16 cos^2 on every pair alike
#define RANK_INSIDE_SQUARED 16ULL

// a pair's cosine squared in parts per million, floored: 10^6 M^2 over 16 Q R, exact; ~0 where it does not fit
static unsigned long long rank_score_ppm(const unsigned int *record, RankField numerator, RankField denominator)
{
    OriorExactInteger top;
    OriorExactInteger bottom;
    OriorExactInteger million;
    OriorExactInteger scaled;
    OriorExactInteger quotient;
    OriorExactInteger remainder;
    rank_field_read(record, numerator, &top);
    rank_field_read(record, denominator, &bottom);
    rank_exact_of(1000000ULL / RANK_INSIDE_SQUARED, &million);
    if ((orior_exact_multiply(&top, &million, &scaled) != ORIOR_EXACT_OK) ||
        (orior_exact_divide(&scaled, &bottom, &quotient, &remainder) != ORIOR_EXACT_OK))
    {
        return ~0ULL;
    }
    return ((unsigned long long)quotient.limb[1] << 32u) | quotient.limb[0];
}

// ---- a stored double ----

void rank_double(unsigned long long stored, unsigned long long *mantissa, unsigned int *exponent)
{
    const unsigned long long biased = (stored >> RANK_MANTISSA_BITS) & RANK_EXPONENT_MASK;
    const unsigned long long fraction = stored & ((1ULL << RANK_MANTISSA_BITS) - 1ULL);
    *mantissa = fraction | ((biased != 0ULL) ? (1ULL << RANK_MANTISSA_BITS) : 0ULL);
    *exponent = (*mantissa == 0ULL) ? RANK_UNIT_EXPONENT : (unsigned int)((biased != 0ULL) ? biased : 1ULL);
}

// ---- programs ----

// sign(a - b) as a register: 1, 0 or -1
static unsigned int rank_compare(ExactRecordProgram *program, unsigned int a, unsigned int b)
{
    return exact_record_difference(program, exact_record_above(program, a, b), exact_record_above(program, b, a));
}

unsigned int rank_denominator_steps(ExactRecordProgram *program, unsigned int exponent, unsigned int two_bits)
{
    return exact_record_two_to(
        program, exact_record_difference(program, exact_record_constant(program, RANK_UNIT_EXPONENT), exponent),
        two_bits);
}

// The envelope's two signs for the ratio e / n, n > 0, the envelope's fields read from member `member`.
// `c_high = COMPARE(2 e N_high, 2 D_high n + 1)` and `c_low = COMPARE(2 e N_low, 2 D_low n - 1)`. Neither side of
// either is ever equal to the other. Each sign is -1 or +1. `e / n` is inside [D_low / N_low, D_high / N_high] exactly
// where c_high = -1 and c_low = +1
static void rank_envelope_steps(ExactRecordProgram *program, const unsigned int *fields, unsigned int member,
                                unsigned int error, unsigned int reference, unsigned int *high, unsigned int *low)
{
    const unsigned int low_error = exact_record_read(program, fields[RANK_LOW_D], member);
    const unsigned int low_mass = exact_record_read(program, fields[RANK_LOW_N], member);
    const unsigned int high_error = exact_record_read(program, fields[RANK_HIGH_D], member);
    const unsigned int high_mass = exact_record_read(program, fields[RANK_HIGH_N], member);
    const unsigned int one = exact_record_constant(program, 1ULL);
    const unsigned int two = exact_record_constant(program, 2ULL);
    *high = rank_compare(
        program, exact_record_product(program, two, exact_record_product(program, error, high_mass)),
        exact_record_sum(
            program, exact_record_product(program, two, exact_record_product(program, high_error, reference)), one));
    *low = rank_compare(
        program, exact_record_product(program, two, exact_record_product(program, error, low_mass)),
        exact_record_difference(
            program, exact_record_product(program, two, exact_record_product(program, low_error, reference)), one));
}

void rank_envelope_fields(ExactRecordProgram *program, const RankEnvelopeLayout *envelope, unsigned int *fields)
{
    for (unsigned int part = 0u; part < RANK_ENVELOPE_FIELDS; part += 1u)
    {
        fields[part] = exact_record_member_field(program, envelope->bits[part], envelope->offset[part]);
    }
}

// A peak's record: its m/z's mantissa at bit 0 and exponent at exponent_offset. Its intensity's mantissa at
// intensity_offset and shift at shift_offset, the intensity's exponent less its row's least. Each row's intensities
// on the row's least power of two, a scale every score cancels
typedef struct
{
    unsigned int exponent_offset;
    unsigned int intensity_offset;
    unsigned int shift_offset;
    unsigned int shift_bits;
    unsigned int limbs;
} RankPeakLayout;

// ---- groups on the device ----

// The sum program: three records' one field, summed
static int rank_sum_position(SimResults *results, RankField value, unsigned int limbs, RankMachine *machine)
{
    ExactRecordProgram program;
    exact_record_open(&program);
    const unsigned int field = exact_record_member_field(&program, value.bits, value.offset);
    unsigned int sum = exact_record_read(&program, field, 0u);
    sum = exact_record_sum(&program, sum, exact_record_read(&program, field, 1u));
    sum = exact_record_sum(&program, sum, exact_record_read(&program, field, 2u));
    const unsigned int member_limbs[ENGINE_RECORD_MEMBERS_MAX] = {limbs, limbs, limbs};
    const int ok = rank_machine_load(results, "sum", &program, &sum, 1u, 3u, member_limbs, machine);
    exact_record_close(&program);
    return ok;
}

int rank_group_sum(SimResults *results, const char *name, RankField value, unsigned int value_limbs,
                   const unsigned int *records, unsigned long long record_count, const RankGroups *groups,
                   PlatformText *summed, RankField *summed_field, unsigned int *summed_limbs,
                   unsigned long long *microseconds)
{
    (void)record_count;
    unsigned long long entry_total = 0ULL;
    for (unsigned long long group = 0ULL; group < groups->group_count; group += 1ULL)
    {
        entry_total += groups->count[group];
    }
    // The groups' entries, firsts and counts, and each pass's planes and sums, are cells of the temporary tier that the
    // call gives back. The last pass's sums go into the caller's text before the call returns
    unsigned long long summed_records = 0ULL;
    unsigned int *current = EMBED_NULL;
    const unsigned int *source = records;
    unsigned int *const entry = (unsigned int *)rank_cell(entry_total + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    unsigned long long *const first =
        (unsigned long long *)rank_cell(groups->group_count + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    unsigned long long *const count =
        (unsigned long long *)rank_cell(groups->group_count + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    void *const work[3] = {count, first, entry};
    if (rank_cells_refused(results))
    {
        rank_cells_given(work, 3u);
        return 0;
    }
    unsigned long long widest = 0ULL;
    entry_total = 0ULL;
    for (unsigned long long group = 0ULL; group < groups->group_count; group += 1ULL)
    {
        first[group] = entry_total;
        count[group] = groups->count[group];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &entry[entry_total], .src = &groups->entry[groups->first[group]],
                   .bytes = (embed_word)(count[group] * EMBED_SIZEOF(unsigned int)));
        entry_total += count[group];
        widest = (count[group] > widest) ? count[group] : widest;
    }
    RankField field = value;
    unsigned int limbs = value_limbs;
    unsigned int passes = 0u;
    while ((passes == 0u) || (widest > 1ULL))
    {
        unsigned long long lanes = 0ULL;
        for (unsigned long long group = 0ULL; group < groups->group_count; group += 1ULL)
        {
            const unsigned long long group_lanes = (count[group] + 2ULL) / 3ULL;
            lanes += (group_lanes == 0ULL) ? 1ULL : group_lanes;
        }
        RankMachine sum;
        if (!rank_sum_position(results, field, limbs, &sum))
        {
            rank_cell_released(current);
            rank_cells_given(work, 3u);
            return 0;
        }
        // the pass's three planes, cells of the temporary tier that the pass gives back
        unsigned int *const plane[3] = {(unsigned int *)rank_cell(lanes * limbs, EMBED_SIZEOF(unsigned int), 1),
                                        (unsigned int *)rank_cell(lanes * limbs, EMBED_SIZEOF(unsigned int), 1),
                                        (unsigned int *)rank_cell(lanes * limbs, EMBED_SIZEOF(unsigned int), 1)};
        void *const planes[3] = {plane[2], plane[1], plane[0]};
        if (rank_cells_refused(results))
        {
            rank_cells_given(planes, 3u);
            rank_machine_release(&sum);
            rank_cell_released(current);
            rank_cells_given(work, 3u);
            return 0;
        }
        unsigned long long lane_index = 0ULL;
        widest = 0ULL;
        for (unsigned long long group = 0ULL; group < groups->group_count; group += 1ULL)
        {
            const unsigned long long counted = (count[group] + 2ULL) / 3ULL;
            const unsigned long long group_lanes = (counted == 0ULL) ? 1ULL : counted;
            for (unsigned long long at = 0ULL; at < count[group]; at += 1ULL)
            {
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &plane[at % 3ULL][(lane_index + (at / 3ULL)) * limbs],
                           .src = &source[(unsigned long long)entry[first[group] + at] * limbs],
                           .bytes = limbs * EMBED_SIZEOF(unsigned int));
            }
            for (unsigned long long each = 0ULL; (each < group_lanes) && (each < count[group]); each += 1ULL)
            {
                entry[first[group] + each] = (unsigned int)(lane_index + each);
            }
            count[group] = (count[group] == 0ULL) ? 0ULL : group_lanes;
            widest = (count[group] > widest) ? count[group] : widest;
            lane_index += group_lanes;
        }
        const unsigned int out_limbs = sum.layout.out_limbs;
        unsigned int *const next = (unsigned int *)rank_cell((lanes + 1ULL) * out_limbs, EMBED_SIZEOF(unsigned int), 1);
        const unsigned int *const members[ENGINE_RECORD_MEMBERS_MAX] = {plane[0], plane[1], plane[2]};
        const unsigned long long member_bodies[ENGINE_RECORD_MEMBERS_MAX] = {lanes, lanes, lanes};
        const int swept = (next != EMBED_NULL) && rank_sweep(results, name, &sum, members, member_bodies, EMBED_NULL,
                                                             lanes, next, microseconds);
        rank_cells_given(planes, 3u);
        if (!swept)
        {
            (void)rank_cells_refused(results);
            rank_cell_released(next);
            rank_machine_release(&sum);
            rank_cell_released(current);
            rank_cells_given(work, 3u);
            return 0;
        }
        field = rank_output(&sum, 0u);
        limbs = out_limbs;
        rank_machine_release(&sum);
        rank_cell_released(current);
        current = next;
        source = current;
        summed_records = lanes + 1ULL;
        passes += 1u;
    }
    const unsigned long long summed_bytes = summed_records * limbs * EMBED_SIZEOF(unsigned int);
    // Explicit cast reads the records as the bytes of the text
    const int put = mmgr_line_put_n(&summed->line, (const char *)current, (embed_word)summed_bytes) == summed_bytes;
    rank_cell_released(current);
    rank_cells_given(work, 3u);
    if (!put)
    {
        mmgr_line_put(&results->line, "  the sums of ");
        mmgr_line_put(&results->line, name);
        mmgr_line_put(&results->line, " passed RANK_LIST_BYTES, or the pool refused their text");
        rank_line_end(results);
        return 0;
    }
    *summed_field = field;
    *summed_limbs = limbs;
    return 1;
}

// Each group's heaviest record by a COMPARE tournament on the device. The entries go in pairs. The one the order
// program calls heavier goes on, the first where the two are equal, until one stays. `winner[g]` is a record number,
// RANK_ABSENT for an empty group
static int rank_group_best(SimResults *results, const char *name, const RankMachine *order, RankField sign_field,
                           const unsigned int *records, unsigned long long record_count, const RankGroups *groups,
                           unsigned int *winner, unsigned long long *microseconds)
{
    unsigned long long entry_total = 0ULL;
    for (unsigned long long group = 0ULL; group < groups->group_count; group += 1ULL)
    {
        entry_total += groups->count[group];
    }
    // the groups' entries, firsts and counts, the pairs' index and their signs, cells of the temporary tier that the
    // call gives back
    const unsigned int out_limbs = order->layout.out_limbs;
    unsigned int *const entry = (unsigned int *)rank_cell(entry_total + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    unsigned long long *const first =
        (unsigned long long *)rank_cell(groups->group_count + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    unsigned long long *const count =
        (unsigned long long *)rank_cell(groups->group_count + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    unsigned int *const index = (unsigned int *)rank_cell(entry_total + 2ULL, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const signs =
        (unsigned int *)rank_cell(((entry_total / 2ULL) + 1ULL) * out_limbs, EMBED_SIZEOF(unsigned int), 1);
    void *const work[5] = {signs, index, count, first, entry};
    if (rank_cells_refused(results))
    {
        rank_cells_given(work, 5u);
        return 0;
    }
    entry_total = 0ULL;
    for (unsigned long long group = 0ULL; group < groups->group_count; group += 1ULL)
    {
        first[group] = entry_total;
        count[group] = groups->count[group];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &entry[entry_total], .src = &groups->entry[groups->first[group]],
                   .bytes = (embed_word)(count[group] * EMBED_SIZEOF(unsigned int)));
        entry_total += count[group];
    }
    for (;;)
    {
        unsigned long long lanes = 0ULL;
        for (unsigned long long group = 0ULL; group < groups->group_count; group += 1ULL)
        {
            for (unsigned long long pair = 0ULL; pair < (count[group] / 2ULL); pair += 1ULL)
            {
                index[2ULL * lanes] = entry[first[group] + (2ULL * pair)];
                index[(2ULL * lanes) + 1ULL] = entry[first[group] + (2ULL * pair) + 1ULL];
                lanes += 1ULL;
            }
        }
        if (lanes == 0ULL)
        {
            break;
        }
        const unsigned int *const members[ENGINE_RECORD_MEMBERS_MAX] = {records, records, EMBED_NULL};
        const unsigned long long member_bodies[ENGINE_RECORD_MEMBERS_MAX] = {record_count, record_count, 0ULL};
        if (!rank_sweep(results, name, order, members, member_bodies, index, lanes, signs, microseconds))
        {
            rank_cells_given(work, 5u);
            return 0;
        }
        unsigned long long lane_index = 0ULL;
        for (unsigned long long group = 0ULL; group < groups->group_count; group += 1ULL)
        {
            const unsigned long long pairs = count[group] / 2ULL;
            for (unsigned long long pair = 0ULL; pair < pairs; pair += 1ULL)
            {
                const int sign = rank_field_sign(&signs[lane_index * out_limbs], sign_field);
                entry[first[group] + pair] = (sign >= 0) ? index[2ULL * lane_index] : index[(2ULL * lane_index) + 1ULL];
                lane_index += 1ULL;
            }
            if ((count[group] % 2ULL) != 0ULL)
            {
                entry[first[group] + pairs] = entry[first[group] + count[group] - 1ULL];
            }
            count[group] = pairs + (count[group] % 2ULL);
        }
    }
    for (unsigned long long group = 0ULL; group < groups->group_count; group += 1ULL)
    {
        winner[group] = (count[group] == 0ULL) ? RANK_ABSENT : entry[first[group]];
    }
    rank_cells_given(work, 5u);
    return 1;
}

int rank_value_order_position(SimResults *results, RankField value, unsigned int limbs, RankMachine *machine)
{
    ExactRecordProgram program;
    exact_record_open(&program);
    const unsigned int field = exact_record_member_field(&program, value.bits, value.offset);
    unsigned int sign =
        rank_compare(&program, exact_record_read(&program, field, 0u), exact_record_read(&program, field, 1u));
    const unsigned int member_limbs[ENGINE_RECORD_MEMBERS_MAX] = {limbs, limbs, 0u};
    const int ok = rank_machine_load(results, "value order", &program, &sign, 1u, 2u, member_limbs, machine);
    exact_record_close(&program);
    return ok;
}

// the ratio order program: COMPARE(n_a d_b, n_b d_a), the pair (n, d) read from two records
static int rank_ratio_order_position(SimResults *results, RankField numerator, RankField denominator,
                                     unsigned int limbs, RankMachine *machine)
{
    ExactRecordProgram program;
    exact_record_open(&program);
    const unsigned int top = exact_record_member_field(&program, numerator.bits, numerator.offset);
    const unsigned int bottom = exact_record_member_field(&program, denominator.bits, denominator.offset);
    const unsigned int left =
        exact_record_product(&program, exact_record_read(&program, top, 0u), exact_record_read(&program, bottom, 1u));
    const unsigned int right =
        exact_record_product(&program, exact_record_read(&program, top, 1u), exact_record_read(&program, bottom, 0u));
    unsigned int sign = rank_compare(&program, left, right);
    const unsigned int member_limbs[ENGINE_RECORD_MEMBERS_MAX] = {limbs, limbs, 0u};
    const int ok = rank_machine_load(results, "score order", &program, &sign, 1u, 2u, member_limbs, machine);
    exact_record_close(&program);
    return ok;
}

// ---- the run ----

typedef struct
{
    unsigned long long lanes;
    unsigned long long microseconds;
} RankTally;

// the clock as the run starts, each stage's line reading its end against it
static unsigned long long s_rank_started;

static void rank_tally_line(SimResults *results, const char *name, const RankTally *tally)
{
    mmgr_line_put(&results->line, "  ");
    mmgr_line_put(&results->line, name);
    rank_line_decimal(results, ": ", tally->lanes);
    rank_line_decimal(results, " lanes, device ", tally->microseconds);
    rank_line_decimal(results, " us, ended at ", engine_clock_microseconds() - s_rank_started);
    mmgr_line_put(&results->line, " us of the run");
    rank_line_end(results);
}

// The orders of a molecule's list from the pool. The matching list is the chosen structures, then the unscored ones;
// the graph stage gives its candidates. Each order lists a pool entry once, to RANK_LIST_MAX
#define RANK_MERGES 4u
#define RANK_MERGE_MATCHED_FIRST 0u
#define RANK_MERGE_GRAPH_FIRST 1u
#define RANK_MERGE_CHOSEN_GRAPH_UNSCORED 2u
#define RANK_MERGE_ALTERNATE 3u

// The order that the submission takes. It is the order of the most MRR@25 where the share of the molecules that the
// oracle holds is below 2 in 5, as validate and unseen measure each order; the public score bounds that share
#define RANK_MERGE_SUBMITTED RANK_MERGE_GRAPH_FIRST

static const char *const s_rank_merge_name[RANK_MERGES] = {"matched, then graph", "graph, then matched",
                                                           "chosen, then graph, then unscored",
                                                           "chosen and graph in turn, then unscored"};

// string `id` of text column `text`, and its length into *length
static const char *rank_text(const RankSet *set, unsigned int text, unsigned int id, unsigned int *length)
{
    const RankStrings *const strings = &set->strings[text];
    // a string of the set is below 2^32 bytes, as its reader bounds it
    *length = (unsigned int)(strings->offset[id + 1u] - strings->offset[id] - 1ULL);
    return rank_string(set, text, id);
}

// a run of pool entries
typedef struct
{
    const unsigned int *entry;
    unsigned int count;
} RankMergeRun;

// the entry put at the end of `out` where it is not RANK_ABSENT, not in it already, and the list has room
static void rank_merge_put(unsigned int entry, unsigned int *out, unsigned int *listed)
{
    int seen = (entry == RANK_ABSENT) || (*listed >= RANK_LIST_MAX);
    for (unsigned int at = 0u; !seen && (at < *listed); at += 1u)
    {
        seen = out[at] == entry;
    }
    if (!seen)
    {
        out[*listed] = entry;
        *listed += 1u;
    }
}

// The list of order `order` from the chosen, the unscored and the graph's entries. The answer is its length
static unsigned int rank_merged(unsigned int order, const RankMergeRun *chosen, const RankMergeRun *unscored,
                                const RankMergeRun *graph, unsigned int *out)
{
    unsigned int listed = 0u;
    const RankMergeRun *const first = (order == RANK_MERGE_GRAPH_FIRST) ? graph : chosen;
    const RankMergeRun *const second = (order == RANK_MERGE_GRAPH_FIRST)     ? chosen
                                       : (order == RANK_MERGE_MATCHED_FIRST) ? unscored
                                                                             : graph;
    const RankMergeRun *const third = (order == RANK_MERGE_GRAPH_FIRST)     ? unscored
                                      : (order == RANK_MERGE_MATCHED_FIRST) ? graph
                                                                            : unscored;
    if (order == RANK_MERGE_ALTERNATE)
    {
        const unsigned int most = (first->count > second->count) ? first->count : second->count;
        for (unsigned int at = 0u; at < most; at += 1u)
        {
            rank_merge_put((at < first->count) ? first->entry[at] : RANK_ABSENT, out, &listed);
            rank_merge_put((at < second->count) ? second->entry[at] : RANK_ABSENT, out, &listed);
        }
    }
    else
    {
        for (unsigned int at = 0u; at < first->count; at += 1u)
        {
            rank_merge_put(first->entry[at], out, &listed);
        }
        for (unsigned int at = 0u; at < second->count; at += 1u)
        {
            rank_merge_put(second->entry[at], out, &listed);
        }
    }
    for (unsigned int at = 0u; at < third->count; at += 1u)
    {
        rank_merge_put(third->entry[at], out, &listed);
    }
    return listed;
}

// MRR@25 in parts per million of `molecules`, `counts[p]` of them at place p from 1 to 25. Each reciprocal is in
// units of 10^-12 and floored, and so the answer is below the exact one by less than 1
static unsigned long long rank_places_ppm(const unsigned long long *counts, unsigned long long molecules)
{
    const unsigned long long pico = 1000000000000ULL;
    unsigned long long reciprocal = 0ULL;
    for (unsigned int place = 1u; place <= RANK_LIST_MAX; place += 1u)
    {
        reciprocal += counts[place] * (pico / place);
    }
    return (molecules != 0ULL) ? ((reciprocal / molecules) / 1000000ULL) : 0ULL;
}

int rank_run(SimResults *results, int count, char **arguments)
{
    s_rank_started = engine_clock_microseconds();
    const char *const train_path = arguments[2];
    const char *const cfg_path = arguments[3];
    // sift reserves the queries as validate does, and ends after the sift and the pick
    const int sift =
        (count == 5) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = arguments[4], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                    .other = "sift", .ci = EMBED_FALSE));
    const int validate_named =
        (count == 5) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = arguments[4], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                    .other = "validate", .ci = EMBED_FALSE));
    // unseen is validate with every spectrum of each query's structure out of the references, as a hidden molecule's
    const int unseen =
        (count == 5) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = arguments[4], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                    .other = "unseen", .ci = EMBED_FALSE));
    // overlap reserves the queries as unseen does, and ends after the overlap of each query with each reference
    const int overlap =
        (count == 5) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = arguments[4], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                    .other = "overlap", .ci = EMBED_FALSE));
    const int validate = sift || validate_named || unseen || overlap;
    const int test =
        (count == 6) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = arguments[4], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                    .other = "test", .ci = EMBED_FALSE));
    if (!validate && !test)
    {
        mmgr_line_put(&results->line, "  --rank TRAIN.parquet CFG validate, unseen, sift or overlap, or --rank "
                                      "TRAIN.parquet CFG test TEST.parquet");
        rank_line_end(results);
        return 0;
    }
    // the cfg: the envelope and the query library
    PlatformFile *const cfg_file = platform_file_open(cfg_path, "rb");
    static char cfg_text[1u << 16u];
    const embed_word cfg_length =
        (cfg_file != EMBED_NULL) ? platform_file_read_items(cfg_text, 1u, EMBED_SIZEOF(cfg_text) - 1u, cfg_file) : 0u;
    if (cfg_file != EMBED_NULL)
    {
        platform_file_close(cfg_file);
    }
    static CfgJsonToken tokens[RANK_TOKENS_MAX];
    CfgJsonParse parse;
    if ((cfg_length == 0u) || !cfg_json_parse(cfg_text, cfg_length, tokens, RANK_TOKENS_MAX, &parse))
    {
        mmgr_line_put(&results->line, "  the cfg did not read: ");
        mmgr_line_put(&results->line, cfg_path);
        rank_line_end(results);
        return 0;
    }
    static const char *const mode_name[RANK_MODES] = {"positive", "negative"};
    static const char *const envelope_name[RANK_ENVELOPE_FIELDS] = {"low_D", "low_N", "high_D", "high_N"};
    const unsigned int envelope_block = cfg_json_member(cfg_text, tokens, 0u, "envelope");
    const unsigned int validate_block = cfg_json_member(cfg_text, tokens, 0u, "validate");
    const unsigned int output_block = cfg_json_member(cfg_text, tokens, 0u, "output");
    char query_library[RANK_PATH_BYTES];
    char submission_path[RANK_PATH_BYTES];
    int ok = rank_cfg_string(cfg_text, tokens, validate_block, "query_library", query_library) &&
             rank_cfg_string(cfg_text, tokens, output_block, "submission", submission_path);
    RankEnvelope envelope[RANK_MODES];
    RankEnvelopeLayout envelope_layout;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &envelope_layout, .bytes = EMBED_SIZEOF(envelope_layout), .val = 0);
    for (unsigned int mode = 0u; ok && (mode < RANK_MODES); mode += 1u)
    {
        const unsigned int mode_block = cfg_json_member(cfg_text, tokens, envelope_block, mode_name[mode]);
        for (unsigned int part = 0u; ok && (part < RANK_ENVELOPE_FIELDS); part += 1u)
        {
            char hex[RANK_PATH_BYTES];
            ok = rank_cfg_string(cfg_text, tokens, mode_block, envelope_name[part], hex) &&
                 rank_hex_read(hex, &envelope[mode].part[part]);
            const unsigned int bits = rank_bits(&envelope[mode].part[part]) + 1u;
            envelope_layout.bits[part] = (bits > envelope_layout.bits[part]) ? bits : envelope_layout.bits[part];
        }
        ok = ok && (envelope[mode].part[RANK_LOW_N].sign > 0) && (envelope[mode].part[RANK_HIGH_N].sign > 0);
    }
    if (!ok)
    {
        mmgr_line_put(&results->line,
                      "  the cfg lacks validate.query_library, output.submission or an envelope with a positive N");
        rank_line_end(results);
        return 0;
    }
    unsigned int envelope_at = 0u;
    for (unsigned int part = 0u; part < RANK_ENVELOPE_FIELDS; part += 1u)
    {
        envelope_layout.offset[part] = envelope_at;
        envelope_at += envelope_layout.bits[part];
    }
    envelope_layout.limbs = (envelope_at + 31u) / 32u;
    // The envelopes' records, a cell of the temporary tier. Every table of the run below is one too, and the run gives
    // them back newest first as it ends. A list that grows is a text on the movable tier, and the run reads it through
    // a copy on the temporary tier
    const unsigned long long envelope_words = (unsigned long long)RANK_MODES * envelope_layout.limbs;
    unsigned int *const envelope_records = (unsigned int *)rank_cell(envelope_words, EMBED_SIZEOF(unsigned int), 1);
    if (rank_cells_refused(results))
    {
        return 0;
    }
    for (unsigned int mode = 0u; mode < RANK_MODES; mode += 1u)
    {
        for (unsigned int part = 0u; part < RANK_ENVELOPE_FIELDS; part += 1u)
        {
            rank_field_put(&envelope_records[mode * envelope_layout.limbs], envelope_layout.offset[part],
                           envelope_layout.bits[part], &envelope[mode].part[part]);
        }
    }

    // the train file, and in test the test file read after it, whose spectra are the queries
    static RankSet set;
    const char *const paths[RANK_FILES] = {train_path, test ? arguments[5] : EMBED_NULL};
    if (!rank_set_load(results, paths, test ? 2u : 1u, &set))
    {
        return 0;
    }
    const unsigned long long set_spectra = set.file_spectra[0];
    const unsigned long long spectra = set.spectra;
    if (test)
    {
        rank_line_decimal(results, "  test file: ", spectra - set_spectra);
        mmgr_line_put(&results->line, " spectra");
        rank_line_end(results);
    }
    rank_line_decimal(results, "  read: ", spectra);
    rank_line_decimal(results, " spectra in ", (unsigned long long)set.row_groups);
    rank_line_decimal(results, " row groups, ", set.mz.values);
    rank_line_decimal(results, " peaks, ", (unsigned long long)set.strings[RANK_KEY].count);
    rank_line_decimal(results, " structures, by ", engine_clock_microseconds() - s_rank_started);
    mmgr_line_put(&results->line, " us of the run");
    rank_line_end(results);

    // The bounds that arrange the programs, from the stored bits. The max 1075 - E a precursor or an m/z takes, and
    // each row's least intensity exponent and the max any intensity is above its row's. Every value is above 0 or
    // 0, and below 2^53
    unsigned int two_max = 0u;
    int signs_agree = 1;
    for (int column = 0; column < 2; column += 1)
    {
        const RankColumn *const stored = (column == 0) ? &set.precursor : &set.mz;
        for (unsigned long long value = 0ULL; value < stored->values; value += 1ULL)
        {
            unsigned long long mantissa = 0ULL;
            unsigned int exponent = 0u;
            const unsigned long long bits = rank_value(stored, value);
            rank_double(bits, &mantissa, &exponent);
            signs_agree = signs_agree && ((bits >> RANK_SIGN_BIT) == 0ULL) && (exponent <= RANK_UNIT_EXPONENT);
            two_max = rank_larger(two_max, RANK_UNIT_EXPONENT - rank_smaller(exponent, RANK_UNIT_EXPONENT));
        }
    }
    unsigned int *const intensity_floor = (unsigned int *)rank_cell(spectra + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    if (rank_cells_refused(results))
    {
        return 0;
    }
    for (unsigned long long spectrum = 0ULL; spectrum <= spectra; spectrum += 1ULL)
    {
        intensity_floor[spectrum] = RANK_UNIT_EXPONENT;
    }
    unsigned int shift_max = 0u;
    for (unsigned long long spectrum = 0ULL; spectrum < spectra; spectrum += 1ULL)
    {
        unsigned int highest = 0u;
        for (unsigned long long value = set.intensity.row_start[spectrum];
             value < set.intensity.row_start[spectrum + 1ULL]; value += 1ULL)
        {
            unsigned long long mantissa = 0ULL;
            unsigned int exponent = 0u;
            const unsigned long long bits = rank_value(&set.intensity, value);
            rank_double(bits, &mantissa, &exponent);
            signs_agree = signs_agree && ((bits >> RANK_SIGN_BIT) == 0ULL);
            if (mantissa != 0ULL)
            {
                intensity_floor[spectrum] = rank_smaller(intensity_floor[spectrum], exponent);
                highest = rank_larger(highest, exponent);
            }
        }
        shift_max =
            rank_larger(shift_max, (highest > intensity_floor[spectrum]) ? (highest - intensity_floor[spectrum]) : 0u);
    }
    const unsigned int two_bits = rank_larger(1u, exact_record_bits_of(two_max));
    const unsigned int shift_bits = rank_larger(1u, exact_record_bits_of(shift_max));
    rank_line_decimal(results, "  bounds: 1075 - E at max ", two_max);
    rank_line_decimal(results, ", an intensity's exponent above its row's least at max ", shift_max);
    rank_line_end(results);
    if (!signs_agree)
    {
        mmgr_line_put(&results->line, "  a value is below 0, or a precursor or an m/z is 2^53 or more");
        rank_line_end(results);
        return 0;
    }
    if (sim_job_submit(results, "casmi_driver", count, arguments, RANK_DECLARED) == 0)
    {
        return 0;
    }

    // each spectrum's mode, the reserved library, and the reference spectra of each structure
    unsigned int mode_of_string[2] = {rank_string_find(&set, RANK_MODE, mode_name[0]),
                                      rank_string_find(&set, RANK_MODE, mode_name[1])};
    // each spectrum's mode, whether it is a query and whether it is a reference, and each structure's first reference
    const unsigned long long structures = set.strings[RANK_KEY].count;
    unsigned int *const mode = (unsigned int *)rank_cell(spectra, EMBED_SIZEOF(unsigned int), 1);
    unsigned char *const is_query = (unsigned char *)rank_cell(spectra, 1u, 1);
    unsigned char *const reference = (unsigned char *)rank_cell(spectra, 1u, 1);
    unsigned long long *const structure_reference_first =
        (unsigned long long *)rank_cell(structures + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    if (rank_cells_refused(results))
    {
        return 0;
    }
    for (unsigned long long spectrum = 0ULL; spectrum < spectra; spectrum += 1ULL)
    {
        const unsigned int named = set.text[RANK_MODE][spectrum];
        mode[spectrum] = (named == mode_of_string[0]) ? 0u : (named == mode_of_string[1]) ? 1u : RANK_ABSENT;
    }
    const unsigned int library_query = validate ? rank_string_find(&set, RANK_LIBRARY, query_library) : RANK_ABSENT;
    if (validate && (library_query == RANK_ABSENT))
    {
        mmgr_line_put(&results->line, "  validate.query_library is no library of the set: ");
        mmgr_line_put(&results->line, query_library);
        rank_line_end(results);
        return 0;
    }
    // each spectrum a query or a reference: in validate the reserved library's spectra and every other, in test the
    // test set's and the set's
    for (unsigned long long spectrum = 0ULL; spectrum < spectra; spectrum += 1ULL)
    {
        is_query[spectrum] =
            (unsigned char)(validate ? (set.text[RANK_LIBRARY][spectrum] == library_query) : (spectrum >= set_spectra));
    }
    unsigned long long reference_count = 0ULL;
    unsigned long long held_count = 0ULL;
    {
        // in unseen and overlap, 1 for each structure of a query, a cell of the temporary tier that the block gives
        // back
        unsigned char *const held = (unsigned char *)rank_cell(structures + 1ULL, 1u, 1);
        if (rank_cells_refused(results))
        {
            return 0;
        }
        for (unsigned long long spectrum = 0ULL; (unseen || overlap) && (spectrum < spectra); spectrum += 1ULL)
        {
            const unsigned int structure = set.text[RANK_KEY][spectrum];
            if (is_query[spectrum] && (structure != RANK_ABSENT))
            {
                held[structure] = 1u;
            }
        }
        for (unsigned long long spectrum = 0ULL; spectrum < spectra; spectrum += 1ULL)
        {
            const unsigned int structure = set.text[RANK_KEY][spectrum];
            const int known = (mode[spectrum] != RANK_ABSENT) && (structure != RANK_ABSENT) && !is_query[spectrum];
            reference[spectrum] = (unsigned char)(known && (held[structure] == 0u));
            held_count += (known && (held[structure] != 0u)) ? 1ULL : 0ULL;
            if (reference[spectrum])
            {
                structure_reference_first[structure + 1ULL] += 1ULL;
                reference_count += 1ULL;
            }
        }
        rank_cell_released(held);
    }
    for (unsigned long long structure = 0ULL; structure < structures; structure += 1ULL)
    {
        structure_reference_first[structure + 1ULL] += structure_reference_first[structure];
    }
    unsigned int *const structure_reference =
        (unsigned int *)rank_cell(reference_count + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    {
        // each structure's references so far, a cell of the temporary tier that the block gives back
        unsigned long long *const filled =
            (unsigned long long *)rank_cell(structures + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
        if (rank_cells_refused(results))
        {
            return 0;
        }
        for (unsigned long long spectrum = 0ULL; spectrum < spectra; spectrum += 1ULL)
        {
            if (reference[spectrum])
            {
                const unsigned int structure = set.text[RANK_KEY][spectrum];
                structure_reference[structure_reference_first[structure] + filled[structure]] = (unsigned int)spectrum;
                filled[structure] += 1ULL;
            }
        }
        rank_cell_released(filled);
    }
    rank_line_decimal(results, "  reference spectra: ", reference_count);
    rank_line_decimal(results, "; out as a query's structure: ", held_count);
    rank_line_end(results);

    // the queries and their molecules: the query spectra of a known mode, grouped by structure in validate and by
    // molecule_id in test
    const unsigned int molecule_text = validate ? RANK_KEY : RANK_MOLECULE;
    const unsigned long long names = set.strings[molecule_text].count;
    unsigned int *const query = (unsigned int *)rank_cell(spectra + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const molecule_of_name = (unsigned int *)rank_cell(names + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const molecule_name = (unsigned int *)rank_cell(names + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    if (rank_cells_refused(results))
    {
        return 0;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = molecule_of_name,
               .bytes = (embed_word)((names + 1ULL) * EMBED_SIZEOF(unsigned int)), .val = 0xFF);
    unsigned long long query_count = 0ULL;
    unsigned long long molecule_count = 0ULL;
    for (unsigned long long spectrum = 0ULL; spectrum < spectra; spectrum += 1ULL)
    {
        const unsigned int name = set.text[molecule_text][spectrum];
        if (!is_query[spectrum] || (mode[spectrum] == RANK_ABSENT) || (name == RANK_ABSENT))
        {
            continue;
        }
        if (molecule_of_name[name] == RANK_ABSENT)
        {
            molecule_of_name[name] = (unsigned int)molecule_count;
            molecule_name[molecule_count] = name;
            molecule_count += 1ULL;
        }
        query[query_count] = (unsigned int)spectrum;
        query_count += 1ULL;
    }
    unsigned long long *const molecule_query_first =
        (unsigned long long *)rank_cell(molecule_count + 2ULL, EMBED_SIZEOF(unsigned long long), 1);
    unsigned int *const molecule_query = (unsigned int *)rank_cell(query_count + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    if (rank_cells_refused(results))
    {
        return 0;
    }
    for (unsigned long long each = 0ULL; each < query_count; each += 1ULL)
    {
        molecule_query_first[molecule_of_name[set.text[molecule_text][query[each]]] + 1ULL] += 1ULL;
    }
    for (unsigned long long molecule = 0ULL; molecule < molecule_count; molecule += 1ULL)
    {
        molecule_query_first[molecule + 1ULL] += molecule_query_first[molecule];
    }
    {
        // each molecule's queries so far, a cell of the temporary tier that the block gives back
        unsigned long long *const filled =
            (unsigned long long *)rank_cell(molecule_count + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
        if (rank_cells_refused(results))
        {
            return 0;
        }
        for (unsigned long long each = 0ULL; each < query_count; each += 1ULL)
        {
            const unsigned int molecule = molecule_of_name[set.text[molecule_text][query[each]]];
            molecule_query[molecule_query_first[molecule] + filled[molecule]] = (unsigned int)each;
            filled[molecule] += 1ULL;
        }
        rank_cell_released(filled);
    }
    rank_line_decimal(results, "  queries: ", query_count);
    rank_line_decimal(results, " spectra of ", molecule_count);
    mmgr_line_put(&results->line, " molecules");
    rank_line_end(results);

    // the query adducts, each read once
    // the adducts, RANK_ADDUCTS_MAX at max, `adduct_count` of them, and each query's
    CasmiAdduct *const adduct = (CasmiAdduct *)rank_cell(RANK_ADDUCTS_MAX, EMBED_SIZEOF(CasmiAdduct), 1);
    unsigned int adduct_name[RANK_ADDUCTS_MAX];
    unsigned int adduct_count = 0u;
    unsigned int *const query_adduct = (unsigned int *)rank_cell(query_count + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    if (rank_cells_refused(results))
    {
        return 0;
    }
    unsigned long long refused_adduct = 0ULL;
    for (unsigned long long each = 0ULL; each < query_count; each += 1ULL)
    {
        const unsigned int name = set.text[RANK_ADDUCT][query[each]];
        unsigned int position = 0u;
        while ((position < adduct_count) && (adduct_name[position] != name))
        {
            position += 1u;
        }
        if ((position == adduct_count) && (name != RANK_ABSENT) && (position < RANK_ADDUCTS_MAX))
        {
            CasmiAdduct read;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &read, .bytes = EMBED_SIZEOF(read), .val = 0);
            const CasmiAdductRead request = {rank_string(&set, RANK_ADDUCT, name),
                                             (embed_word)rank_string_length(&set, RANK_ADDUCT, name), &read};
            if (casmi_adduct_read(&request) == ENGINE_BYTES_ERROR)
            {
                read.charge = 0LL;
            }
            adduct[adduct_count] = read;
            adduct_name[adduct_count] = name;
            adduct_count += 1u;
        }
        const int readable = (position < adduct_count) && (adduct[position].charge != 0LL);
        query_adduct[each] = readable ? (unsigned int)position : RANK_ABSENT;
        refused_adduct += readable ? 0ULL : 1ULL;
    }
    rank_line_decimal(results, "  query adducts: ", adduct_count);
    rank_line_decimal(results, " read; query spectra whose adduct was refused ", refused_adduct);
    rank_line_end(results);

    // the candidate formulas: every structure that has a reference spectrum, its formula the first its spectra name
    const unsigned long long formula_texts = set.strings[RANK_FORMULA].count;
    unsigned int *const formula_of_structure =
        (unsigned int *)rank_cell(structures + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const formula_text_of_structure =
        (unsigned int *)rank_cell(structures + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const window_of_text = (unsigned int *)rank_cell(formula_texts + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    CasmiFormula *const formula = (CasmiFormula *)rank_cell(formula_texts + 1ULL, EMBED_SIZEOF(CasmiFormula), 1);
    unsigned int *const formula_text = (unsigned int *)rank_cell(formula_texts + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    if (rank_cells_refused(results))
    {
        return 0;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = formula_of_structure,
               .bytes = (embed_word)((structures + 1ULL) * EMBED_SIZEOF(unsigned int)), .val = 0xFF);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = formula_text_of_structure,
               .bytes = (embed_word)((structures + 1ULL) * EMBED_SIZEOF(unsigned int)), .val = 0xFF);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = window_of_text,
               .bytes = (embed_word)((formula_texts + 1ULL) * EMBED_SIZEOF(unsigned int)), .val = 0xFF);
    unsigned long long formula_count = 0ULL;
    for (unsigned long long spectrum = 0ULL; spectrum < spectra; spectrum += 1ULL)
    {
        const unsigned int structure = set.text[RANK_KEY][spectrum];
        if ((structure != RANK_ABSENT) && (formula_text_of_structure[structure] == RANK_ABSENT))
        {
            formula_text_of_structure[structure] = set.text[RANK_FORMULA][spectrum];
        }
    }
    unsigned long long candidate_structures = 0ULL;
    unsigned long long refused_formula = 0ULL;
    for (unsigned long long structure = 0ULL; structure < structures; structure += 1ULL)
    {
        const unsigned int text = formula_text_of_structure[structure];
        if ((structure_reference_first[structure + 1ULL] == structure_reference_first[structure]) ||
            (text == RANK_ABSENT))
        {
            continue;
        }
        candidate_structures += 1ULL;
        if (window_of_text[text] == RANK_ABSENT)
        {
            CasmiFormula read;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &read, .bytes = EMBED_SIZEOF(read), .val = 0);
            const unsigned long long formula_length = rank_string_length(&set, RANK_FORMULA, text);
            const CasmiFormulaRead request = {rank_string(&set, RANK_FORMULA, text), (embed_word)formula_length, &read};
            int good = (formula_length != 0ULL) && (casmi_formula_read(&request) >= 0LL) && (read.element_count > 0u);
            for (unsigned int element = 0u; good && (element < read.element_count); element += 1u)
            {
                good = read.count[element] >= 0LL;
            }
            if (good)
            {
                window_of_text[text] = (unsigned int)formula_count;
                formula[formula_count] = read;
                formula_text[formula_count] = text;
                formula_count += 1ULL;
            }
            else
            {
                window_of_text[text] = RANK_ABSENT - 1u;
                refused_formula += 1ULL;
            }
        }
        const unsigned int named = window_of_text[text];
        formula_of_structure[structure] = (named < (RANK_ABSENT - 1u)) ? named : RANK_ABSENT;
    }
    unsigned long long *const formula_structure_first =
        (unsigned long long *)rank_cell(formula_count + 2ULL, EMBED_SIZEOF(unsigned long long), 1);
    if (rank_cells_refused(results))
    {
        return 0;
    }
    for (unsigned long long structure = 0ULL; structure < structures; structure += 1ULL)
    {
        if (formula_of_structure[structure] != RANK_ABSENT)
        {
            formula_structure_first[formula_of_structure[structure] + 1ULL] += 1ULL;
        }
    }
    for (unsigned long long each = 0ULL; each < formula_count; each += 1ULL)
    {
        formula_structure_first[each + 1ULL] += formula_structure_first[each];
    }
    unsigned int *const formula_structure =
        (unsigned int *)rank_cell(formula_structure_first[formula_count] + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    {
        // each formula's structures so far, a cell of the temporary tier that the block gives back
        unsigned long long *const filled =
            (unsigned long long *)rank_cell(formula_count + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
        if (rank_cells_refused(results))
        {
            return 0;
        }
        for (unsigned long long structure = 0ULL; structure < structures; structure += 1ULL)
        {
            const unsigned int each = formula_of_structure[structure];
            if (each != RANK_ABSENT)
            {
                formula_structure[formula_structure_first[each] + filled[each]] = (unsigned int)structure;
                filled[each] += 1ULL;
            }
        }
        rank_cell_released(filled);
    }
    rank_line_decimal(results, "  candidate structures: ", candidate_structures);
    rank_line_decimal(results, "; formulas read ", formula_count);
    rank_line_decimal(results, ", refused ", refused_formula);
    rank_line_decimal(results, "; read by ", engine_clock_microseconds() - s_rank_started);
    mmgr_line_put(&results->line, " us of the run");
    rank_line_end(results);

    // ---- ion ----
    unsigned int isotope_count = 0u;
    const CasmiIsotope *const isotope = casmi_isotope_table(&isotope_count);
    unsigned int terms_max = 0u;
    unsigned int molecules_bits = 1u;
    unsigned int charge_bits = 1u;
    unsigned int formula_bits = 1u;
    unsigned int adduct_bits = 1u;
    unsigned int mass_bits = 1u;
    for (unsigned int position = 0u; position < adduct_count; position += 1u)
    {
        if (adduct[position].charge == 0LL)
        {
            continue;
        }
        molecules_bits = rank_larger(molecules_bits, rank_magnitude_bits(adduct[position].molecules));
        charge_bits = rank_larger(charge_bits, rank_magnitude_bits(adduct[position].charge));
        for (unsigned long long each = 0ULL; each < formula_count; each += 1ULL)
        {
            RankTerm term[RANK_TERMS_MAX];
            const unsigned int terms = rank_terms_merge(&formula[each], &adduct[position], term);
            terms_max = rank_larger(terms_max, terms);
            for (unsigned int entry = 0u; entry < terms; entry += 1u)
            {
                mass_bits = rank_larger(mass_bits, rank_magnitude_bits(isotope[term[entry].isotope].mass));
                formula_bits = rank_larger(formula_bits, rank_magnitude_bits(term[entry].formula));
                adduct_bits = rank_larger(adduct_bits, rank_magnitude_bits(term[entry].adduct));
            }
        }
    }
    // the ion record: molecules, charge, then each term's formula count, adduct count and mass, each signed
    const unsigned int ion_term_bits = (formula_bits + 1u) + (adduct_bits + 1u) + (mass_bits + 1u);
    const unsigned int ion_atom_bits = (molecules_bits + 1u) + (charge_bits + 1u) + (terms_max * ion_term_bits);
    const unsigned int ion_atom_limbs = (ion_atom_bits + 31u) / 32u;
    RankMachine ion;
    {
        ExactRecordProgram program;
        exact_record_open(&program);
        unsigned int at = 0u;
        const unsigned int molecules_field = exact_record_member_field(&program, molecules_bits + 1u, at);
        at += molecules_bits + 1u;
        const unsigned int charge_field = exact_record_member_field(&program, charge_bits + 1u, at);
        at += charge_bits + 1u;
        const unsigned int molecules = exact_record_read(&program, molecules_field, 0u);
        unsigned int sum = exact_record_constant(&program, 0ULL);
        for (unsigned int term = 0u; term < terms_max; term += 1u)
        {
            const unsigned int formula_field = exact_record_member_field(&program, formula_bits + 1u, at);
            at += formula_bits + 1u;
            const unsigned int adduct_field = exact_record_member_field(&program, adduct_bits + 1u, at);
            at += adduct_bits + 1u;
            const unsigned int mass_field = exact_record_member_field(&program, mass_bits + 1u, at);
            at += mass_bits + 1u;
            const unsigned int coefficient = exact_record_sum(
                &program, exact_record_product(&program, molecules, exact_record_read(&program, formula_field, 0u)),
                exact_record_read(&program, adduct_field, 0u));
            sum = exact_record_sum(
                &program, sum,
                exact_record_product(&program, coefficient, exact_record_read(&program, mass_field, 0u)));
        }
        const unsigned int charge = exact_record_read(&program, charge_field, 0u);
        unsigned int outputs[3];
        outputs[0] = exact_record_difference(
            &program,
            exact_record_product(&program, sum, exact_record_constant(&program, CASMI_TENTHS_PER_FEMTODALTON)),
            exact_record_product(&program, charge, exact_record_constant(&program, CASMI_ELECTRON_MASS_2022)));
        outputs[1] = exact_record_absolute(&program, charge);
        outputs[2] = sum;
        const unsigned int limbs[ENGINE_RECORD_MEMBERS_MAX] = {ion_atom_limbs, 0u, 0u};
        ok = rank_machine_load(results, "ion", &program, outputs, 3u, 1u, limbs, &ion);
        exact_record_close(&program);
        if (!ok)
        {
            return 0;
        }
    }
    const RankField ion_mass = rank_output(&ion, 0u);
    const RankField ion_charge = rank_output(&ion, 1u);
    const RankField ion_sum = rank_output(&ion, 2u);

    // ---- window ----
    // the precursor record: its mantissa at bit 0 and its exponent at 64, the precursor m 2^(E - 1075)
    const unsigned int precursor_limbs = 3u;
    RankMachine window;
    {
        ExactRecordProgram program;
        exact_record_open(&program);
        const unsigned int numerator_field = exact_record_member_field(&program, RANK_MANTISSA_FIELD_BITS, 0u);
        const unsigned int exponent_field = exact_record_member_field(&program, RANK_EXPONENT_BITS, 64u);
        const unsigned int mass_field = exact_record_member_field(&program, ion_mass.bits, ion_mass.offset);
        const unsigned int charge_field = exact_record_member_field(&program, ion_charge.bits, ion_charge.offset);
        unsigned int fields[RANK_ENVELOPE_FIELDS];
        rank_envelope_fields(&program, &envelope_layout, fields);
        const unsigned int numerator = exact_record_read_unsigned(&program, numerator_field, 0u);
        const unsigned int denominator =
            rank_denominator_steps(&program, exact_record_read_unsigned(&program, exponent_field, 0u), two_bits);
        const unsigned int mass = exact_record_read(&program, mass_field, 1u);
        const unsigned int charge = exact_record_read(&program, charge_field, 1u);
        // D = n |z| 10^16 - I d, N = I d
        const unsigned int measured = exact_record_product(&program, exact_record_product(&program, numerator, charge),
                                                           exact_record_constant(&program, RANK_PER_DALTON));
        const unsigned int exact = exact_record_product(&program, mass, denominator);
        unsigned int outputs[2];
        rank_envelope_steps(&program, fields, 2u, exact_record_difference(&program, measured, exact), exact,
                            &outputs[0], &outputs[1]);
        const unsigned int limbs[ENGINE_RECORD_MEMBERS_MAX] = {precursor_limbs, ion.layout.out_limbs,
                                                               envelope_layout.limbs};
        ok = rank_machine_load(results, "window", &program, outputs, 2u, 3u, limbs, &window);
        exact_record_close(&program);
        if (!ok)
        {
            return 0;
        }
    }
    const RankField window_high = rank_output(&window, 0u);
    const RankField window_low = rank_output(&window, 1u);

    // ion and window, one adduct at a time: the formulas inside each query's window, in formula order.
    // The formulas inside each query's window, a list that grows by the device's verdicts and outlasts the stage: a
    // text on the movable tier. The ion's records, and a chunk's queries and their precursor records at the most
    // queries a chunk holds
    unsigned long long *const inside_first =
        (unsigned long long *)rank_cell(query_count + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    unsigned long long *const inside_count =
        (unsigned long long *)rank_cell(query_count + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    PlatformText inside_text;
    platform_text_begun(&inside_text, RANK_LIST_BYTES, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    unsigned long long inside_used = 0ULL;
    const unsigned long long ion_words = (formula_count + 1ULL) * ion_atom_limbs;
    unsigned int *const ion_atoms = (unsigned int *)rank_cell(ion_words, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const ion_records =
        (unsigned int *)rank_cell((formula_count + 1ULL) * ion.layout.out_limbs, EMBED_SIZEOF(unsigned int), 1);
    const unsigned long long queries_max = (RANK_CHUNK_LANES / (formula_count + 1ULL)) + 1ULL;
    const unsigned long long chunk_queries = (queries_max < query_count) ? queries_max : query_count;
    unsigned int *const window_atoms =
        (unsigned int *)rank_cell(chunk_queries * precursor_limbs, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const window_query = (unsigned int *)rank_cell(chunk_queries, EMBED_SIZEOF(unsigned int), 1);
    ok = !rank_cells_refused(results);
    RankTally ion_tally = {0ULL, 0ULL};
    RankTally window_tally = {0ULL, 0ULL};
    unsigned long long ion_against_c = 0ULL;
    unsigned long long window_mixed = 0ULL;
    for (unsigned int position = 0u; ok && (position < adduct_count); position += 1u)
    {
        if (adduct[position].charge == 0LL)
        {
            continue;
        }
        EMBED_CALL(memor.set, MemoriaCfg, .dst = ion_atoms,
                   .bytes = (embed_word)(ion_words * EMBED_SIZEOF(unsigned int)), .val = 0);
        for (unsigned long long each = 0ULL; each < formula_count; each += 1ULL)
        {
            unsigned int *const atom = &ion_atoms[each * ion_atom_limbs];
            RankTerm term[RANK_TERMS_MAX];
            const unsigned int terms = rank_terms_merge(&formula[each], &adduct[position], term);
            OriorExactInteger value;
            unsigned int at = 0u;
            rank_exact_signed(adduct[position].molecules, &value);
            rank_field_put(atom, at, molecules_bits + 1u, &value);
            at += molecules_bits + 1u;
            rank_exact_signed(adduct[position].charge, &value);
            rank_field_put(atom, at, charge_bits + 1u, &value);
            at += charge_bits + 1u;
            for (unsigned int entry = 0u; entry < terms; entry += 1u)
            {
                rank_exact_signed(term[entry].formula, &value);
                rank_field_put(atom, at, formula_bits + 1u, &value);
                at += formula_bits + 1u;
                rank_exact_signed(term[entry].adduct, &value);
                rank_field_put(atom, at, adduct_bits + 1u, &value);
                at += adduct_bits + 1u;
                rank_exact_signed(isotope[term[entry].isotope].mass, &value);
                rank_field_put(atom, at, mass_bits + 1u, &value);
                at += mass_bits + 1u;
            }
        }
        const unsigned int *const ion_in[ENGINE_RECORD_MEMBERS_MAX] = {ion_atoms, EMBED_NULL, EMBED_NULL};
        const unsigned long long ion_bodies[ENGINE_RECORD_MEMBERS_MAX] = {formula_count, 0ULL, 0ULL};
        ok = rank_sweep(results, "ion", &ion, ion_in, ion_bodies, EMBED_NULL, formula_count, ion_records,
                        &ion_tally.microseconds);
        ion_tally.lanes += formula_count;
        // the engine's own C sum beside the record machine's, for every formula
        for (unsigned long long each = 0ULL; ok && (each < formula_count); each += 1ULL)
        {
            const long long neutral = casmi_formula_mass(&formula[each]);
            const long long numerator = (neutral < 0LL) ? -1LL : casmi_ion_numerator(neutral, &adduct[position]);
            const long long expected =
                (numerator < 0LL) ? -1LL : (numerator + (adduct[position].charge * CASMI_ELECTRON_MASS));
            OriorExactInteger formula_entry;
            rank_field_read(&ion_records[each * ion.layout.out_limbs], ion_sum, &formula_entry);
            OriorExactInteger wanted;
            rank_exact_signed(expected, &wanted);
            ion_against_c += ((expected >= 0LL) && !orior_exact_equal(&formula_entry, &wanted)) ? 1ULL : 0ULL;
        }
        // the queries of this adduct against every formula, as many at a time as fill a chunk
        unsigned long long each = 0ULL;
        while (ok && (each < query_count))
        {
            unsigned long long taken = 0ULL;
            while ((each < query_count) && (taken < queries_max))
            {
                if (query_adduct[each] == position)
                {
                    const unsigned long long spectrum = query[each];
                    unsigned long long mantissa = 0ULL;
                    unsigned int exponent = 0u;
                    rank_double(rank_value(&set.precursor, set.precursor.row_start[spectrum]), &mantissa, &exponent);
                    unsigned int *const atom = &window_atoms[taken * precursor_limbs];
                    EMBED_CALL(memor.set, MemoriaCfg, .dst = atom,
                               .bytes = precursor_limbs * EMBED_SIZEOF(unsigned int), .val = 0);
                    rank_put_unsigned(atom, 0u, RANK_MANTISSA_FIELD_BITS, mantissa);
                    rank_put_unsigned(atom, 64u, RANK_EXPONENT_BITS, exponent);
                    window_query[taken] = (unsigned int)each;
                    taken += 1ULL;
                }
                each += 1ULL;
            }
            if (taken == 0ULL)
            {
                continue;
            }
            // the chunk's index and signs, cells of the temporary tier that the chunk gives back
            const unsigned long long lanes = taken * formula_count;
            unsigned int *const index = (unsigned int *)rank_cell(3ULL * lanes, EMBED_SIZEOF(unsigned int), 1);
            unsigned int *const signs =
                (unsigned int *)rank_cell((lanes + 1ULL) * window.layout.out_limbs, EMBED_SIZEOF(unsigned int), 1);
            ok = !rank_cells_refused(results);
            unsigned long long index_at = 0ULL;
            for (unsigned long long local = 0ULL; ok && (local < taken); local += 1ULL)
            {
                const unsigned int query_mode = mode[query[window_query[local]]];
                for (unsigned long long candidate = 0ULL; candidate < formula_count; candidate += 1ULL)
                {
                    index[index_at] = (unsigned int)local;
                    index[index_at + 1ULL] = (unsigned int)candidate;
                    index[index_at + 2ULL] = query_mode;
                    index_at += 3ULL;
                }
            }
            const unsigned int *const window_in[ENGINE_RECORD_MEMBERS_MAX] = {window_atoms, ion_records,
                                                                              envelope_records};
            const unsigned long long window_bodies[ENGINE_RECORD_MEMBERS_MAX] = {taken, formula_count, RANK_MODES};
            ok = ok && rank_sweep(results, "window", &window, window_in, window_bodies, index, lanes, signs,
                                  &window_tally.microseconds);
            window_tally.lanes += lanes;
            unsigned long long lane_index = 0ULL;
            for (unsigned long long local = 0ULL; ok && (local < taken); local += 1ULL)
            {
                const unsigned int formula_entry = window_query[local];
                inside_first[formula_entry] = inside_used;
                for (unsigned long long candidate = 0ULL; candidate < formula_count; candidate += 1ULL)
                {
                    const unsigned int *const record = &signs[lane_index * window.layout.out_limbs];
                    const int high = rank_field_sign(record, window_high);
                    const int low = rank_field_sign(record, window_low);
                    window_mixed += ((high == 0) || (low == 0)) ? 1ULL : 0ULL;
                    if ((high < 0) && (low > 0))
                    {
                        const unsigned int named = (unsigned int)candidate;
                        // Explicit cast reads the formula's number as the bytes of the text
                        ok = ok && (mmgr_line_put_n(&inside_text.line, (const char *)&named, EMBED_SIZEOF(named)) ==
                                    EMBED_SIZEOF(named));
                        inside_used += ok ? 1ULL : 0ULL;
                        inside_count[formula_entry] += ok ? 1ULL : 0ULL;
                    }
                    lane_index += 1ULL;
                }
            }
            rank_cell_released(signs);
            rank_cell_released(index);
        }
    }
    rank_machine_release(&ion);
    rank_machine_release(&window);
    if (!mmgr_line_ok(&inside_text.line))
    {
        mmgr_line_put(&results->line, "  the formulas inside the windows passed RANK_LIST_BYTES, or the pool refused "
                                      "their text");
        rank_line_end(results);
    }
    if (!ok)
    {
        return 0;
    }
    rank_tally_line(results, "ion", &ion_tally);
    rank_line_decimal(results, "  ion against the engine's C sum: formulas differing ", ion_against_c);
    rank_line_end(results);
    rank_tally_line(results, "window", &window_tally);
    unsigned long long queries_empty = 0ULL;
    for (unsigned long long each = 0ULL; each < query_count; each += 1ULL)
    {
        queries_empty += (inside_count[each] == 0ULL) ? 1ULL : 0ULL;
    }
    rank_line_decimal(results, "  window: (query, formula) inside ", inside_used);
    rank_line_decimal(results, "; queries containing none ", queries_empty);
    rank_line_decimal(results, "; signs of 0 ", window_mixed);
    rank_line_end(results);
    // In validate, unseen and test, each query's candidates from the graph stage (A8), for its molecule's list. The
    // ranker owns the two cells and the text, and the overlap stage fills them
    unsigned long long *const graph_offset = (unsigned long long *)rank_cell((query_count * RANK_GRAPH_POOL_MAX) + 1ULL,
                                                                             EMBED_SIZEOF(unsigned long long), 1);
    unsigned int *const graph_count = (unsigned int *)rank_cell(query_count + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    if (rank_cells_refused(results))
    {
        return 0;
    }
    PlatformText graph_text;
    platform_text_begun(&graph_text, RANK_LIST_BYTES, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    RankGraphLists graph_lists = {&graph_text, graph_offset, graph_count};
    const int listed_by_graph = !sift && !overlap;
    int sift_ran = 0;
    {
        // Explicit cast reads the bytes of the text's copy as the formula numbers that the window stage put
        const unsigned int *const sift_inside = (const unsigned int *)platform_text_bytes(&inside_text);
        const RankSiftRun sift_run = {&set,
                                      query,
                                      query_count,
                                      mode,
                                      query_adduct,
                                      adduct,
                                      adduct_count,
                                      formula,
                                      formula_count,
                                      formula_text_of_structure,
                                      formula_of_structure,
                                      sift_inside,
                                      inside_first,
                                      inside_count,
                                      envelope_records,
                                      &envelope_layout,
                                      intensity_floor,
                                      two_bits,
                                      shift_bits,
                                      reference,
                                      overlap || listed_by_graph,
                                      listed_by_graph ? &graph_lists : EMBED_NULL};
        sift_ran = (sift_inside != EMBED_NULL) && rank_sift(results, &sift_run) && mmgr_line_ok(&graph_text.line);
    }
    if (listed_by_graph && !sift_ran)
    {
        return 0;
    }
    if (sift || overlap)
    {
        const int sifted = sift_ran;
        platform_text_ended(&graph_text);
        rank_cell_released(graph_count);
        rank_cell_released(graph_offset);
        platform_text_ended(&inside_text);
        void *const sift_cells[] = {window_query,
                                    window_atoms,
                                    ion_records,
                                    ion_atoms,
                                    inside_count,
                                    inside_first,
                                    formula_structure,
                                    formula_structure_first,
                                    formula_text,
                                    formula,
                                    window_of_text,
                                    formula_text_of_structure,
                                    formula_of_structure,
                                    query_adduct,
                                    adduct,
                                    molecule_query,
                                    molecule_query_first,
                                    molecule_name,
                                    molecule_of_name,
                                    query,
                                    structure_reference,
                                    structure_reference_first,
                                    reference,
                                    is_query,
                                    mode,
                                    intensity_floor,
                                    envelope_records};
        rank_cells_given(sift_cells, (unsigned int)(EMBED_SIZEOF(sift_cells) / EMBED_SIZEOF(sift_cells[0])));
        return sifted;
    }

    // ---- peaks ----
    RankPeakLayout peak_layout;
    peak_layout.exponent_offset = 64u;
    peak_layout.intensity_offset = 96u;
    peak_layout.shift_offset = peak_layout.intensity_offset + RANK_MANTISSA_FIELD_BITS;
    peak_layout.shift_bits = shift_bits;
    peak_layout.limbs = (peak_layout.shift_offset + shift_bits + 31u) / 32u;
    rank_line_decimal(results, "  peaks: record ", peak_layout.limbs);
    mmgr_line_put(&results->line, " limbs");
    rank_line_end(results);
    // A spectrum's peaks as records. Each m/z's mantissa and exponent, and each intensity's mantissa and its exponent
    // above its row's least, 0 for an intensity of 0
    auto peak_put = [&](unsigned long long spectrum, unsigned int *atoms) {
        const unsigned long long first = set.mz.row_start[spectrum];
        const unsigned long long past = set.mz.row_start[spectrum + 1ULL];
        const unsigned long long intensity_first = set.intensity.row_start[spectrum];
        for (unsigned long long value = first; value < past; value += 1ULL)
        {
            unsigned int *const atom = &atoms[(value - first) * peak_layout.limbs];
            unsigned long long mantissa = 0ULL;
            unsigned int exponent = 0u;
            rank_double(rank_value(&set.mz, value), &mantissa, &exponent);
            rank_put_unsigned(atom, 0u, RANK_MANTISSA_FIELD_BITS, mantissa);
            rank_put_unsigned(atom, peak_layout.exponent_offset, RANK_EXPONENT_BITS, exponent);
            rank_double(rank_value(&set.intensity, intensity_first + (value - first)), &mantissa, &exponent);
            rank_put_unsigned(atom, peak_layout.intensity_offset, RANK_MANTISSA_FIELD_BITS, mantissa);
            rank_put_unsigned(atom, peak_layout.shift_offset, peak_layout.shift_bits,
                              (mantissa != 0ULL) ? (exponent - intensity_floor[spectrum]) : 0u);
        }
    };

    RankMachine match;
    {
        ExactRecordProgram program;
        exact_record_open(&program);
        const unsigned int numerator_field = exact_record_member_field(&program, RANK_MANTISSA_FIELD_BITS, 0u);
        const unsigned int exponent_field =
            exact_record_member_field(&program, RANK_EXPONENT_BITS, peak_layout.exponent_offset);
        const unsigned int intensity_field =
            exact_record_member_field(&program, RANK_MANTISSA_FIELD_BITS, peak_layout.intensity_offset);
        const unsigned int shift_field =
            exact_record_member_field(&program, peak_layout.shift_bits, peak_layout.shift_offset);
        unsigned int fields[RANK_ENVELOPE_FIELDS];
        rank_envelope_fields(&program, &envelope_layout, fields);
        const unsigned int query_n = exact_record_read_unsigned(&program, numerator_field, 0u);
        const unsigned int reference_n = exact_record_read_unsigned(&program, numerator_field, 1u);
        const unsigned int query_d =
            rank_denominator_steps(&program, exact_record_read_unsigned(&program, exponent_field, 0u), two_bits);
        const unsigned int reference_d =
            rank_denominator_steps(&program, exact_record_read_unsigned(&program, exponent_field, 1u), two_bits);
        // e = n_q d_r - n_r d_q against n_r d_q
        const unsigned int referenced = exact_record_product(&program, reference_n, query_d);
        const unsigned int error =
            exact_record_difference(&program, exact_record_product(&program, query_n, reference_d), referenced);
        unsigned int high = 0u;
        unsigned int low = 0u;
        rank_envelope_steps(&program, fields, 2u, error, referenced, &high, &low);
        const unsigned int one = exact_record_constant(&program, 1ULL);
        const unsigned int inside = exact_record_product(&program, exact_record_difference(&program, one, high),
                                                         exact_record_sum(&program, one, low));
        // the weight, I_q I_r = m_q m_r 2^(s_q + s_r) on the two rows' least powers of two, and 1 where it is above
        // zero: the lanes retained
        const unsigned int shifts = exact_record_sum(&program, exact_record_read_unsigned(&program, shift_field, 0u),
                                                     exact_record_read_unsigned(&program, shift_field, 1u));
        unsigned int outputs[2];
        outputs[0] = exact_record_product(
            &program, inside,
            exact_record_product(&program,
                                 exact_record_product(&program,
                                                      exact_record_read_unsigned(&program, intensity_field, 0u),
                                                      exact_record_read_unsigned(&program, intensity_field, 1u)),
                                 exact_record_two_to(&program, shifts, peak_layout.shift_bits + 1u)));
        outputs[1] = exact_record_above(&program, outputs[0], exact_record_constant(&program, 0ULL));
        const unsigned int limbs[ENGINE_RECORD_MEMBERS_MAX] = {peak_layout.limbs, peak_layout.limbs,
                                                               envelope_layout.limbs};
        ok = rank_machine_load(results, "match", &program, outputs, 2u, 3u, limbs, &match);
        exact_record_close(&program);
        if (!ok)
        {
            return 0;
        }
    }
    const RankField weight_field = rank_output(&match, 0u);
    const RankField match_field = rank_output(&match, 1u);
    const unsigned int match_limbs = match.layout.out_limbs;
    rank_line_decimal(results, "  match: program loaded by ", engine_clock_microseconds() - s_rank_started);
    mmgr_line_put(&results->line, " us of the run");
    rank_line_end(results);

    // match: each query's peaks against every peak of every reference spectrum its window names, same mode.
    // The pairs, their (pair, query peak) groups and the retained records grow by the device's verdicts and outlast the
    // stage. Each is a text on the movable tier. Each query's first pair and its count of pairs last the run
    PlatformText pair_query_text;
    PlatformText pair_spectrum_text;
    PlatformText pair_group_first_text;
    PlatformText matched_group_first_text;
    PlatformText matched_text;
    PlatformText *const match_lists[5] = {&pair_query_text, &pair_spectrum_text, &pair_group_first_text,
                                          &matched_group_first_text, &matched_text};
    for (unsigned int list = 0u; list < 5u; list += 1u)
    {
        platform_text_begun(match_lists[list], RANK_LIST_BYTES, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    }
    unsigned long long matched_used = 0ULL;
    unsigned long long group_used = 0ULL;
    unsigned long long pair_used = 0ULL;
    unsigned long long *const query_pair_first =
        (unsigned long long *)rank_cell(query_count + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    unsigned long long *const query_pair_count =
        (unsigned long long *)rank_cell(query_count + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    ok = !rank_cells_refused(results);
    // The formulas inside each window, a copy out of their text on the temporary tier. The match and the lists read it,
    // and it goes back with its text as the run ends.
    // Explicit cast reads the bytes of the copy as the formula numbers that the window stage put
    const unsigned int *const inside = ok ? (const unsigned int *)platform_text_bytes(&inside_text) : EMBED_NULL;
    ok = ok && (inside != EMBED_NULL);
    RankTally match_tally = {0ULL, 0ULL};
    RankMatchDevice match_device;
    ok = ok && rank_match_open(&match_device, envelope_records, envelope_words);
    // The bounds of the stage's cells, by a walk of the spectra that the chunks below take. The most peaks of a query
    // and the most reference spectra of a query. A slice holds one query peak at least, and so no spectrum's peaks pass
    // RANK_CHUNK_LANES
    unsigned long long query_peaks_max = 1ULL;
    unsigned long long reference_most = 1ULL;
    unsigned long long peaks_most = 0ULL;
    for (unsigned long long each = 0ULL; ok && (each < query_count); each += 1ULL)
    {
        const unsigned int spectrum_q = query[each];
        const unsigned long long query_peaks = set.mz.row_start[spectrum_q + 1ULL] - set.mz.row_start[spectrum_q];
        if ((query_peaks == 0ULL) || (inside_count[each] == 0ULL))
        {
            continue;
        }
        query_peaks_max = (query_peaks > query_peaks_max) ? query_peaks : query_peaks_max;
        unsigned long long references = 0ULL;
        for (unsigned long long position = 0ULL; position < inside_count[each]; position += 1ULL)
        {
            const unsigned int named = inside[inside_first[each] + position];
            for (unsigned long long at = formula_structure_first[named]; at < formula_structure_first[named + 1ULL];
                 at += 1ULL)
            {
                const unsigned int structure = formula_structure[at];
                for (unsigned long long spectrum_at = structure_reference_first[structure];
                     spectrum_at < structure_reference_first[structure + 1ULL]; spectrum_at += 1ULL)
                {
                    const unsigned int spectrum = structure_reference[spectrum_at];
                    const unsigned long long peaks = set.mz.row_start[spectrum + 1ULL] - set.mz.row_start[spectrum];
                    const int taken = (mode[spectrum] == mode[spectrum_q]) && (peaks > 0ULL);
                    references += taken ? 1ULL : 0ULL;
                    peaks_most = (taken && (peaks > peaks_most)) ? peaks : peaks_most;
                }
            }
        }
        reference_most = (references > reference_most) ? references : reference_most;
    }
    if (ok && (peaks_most > RANK_CHUNK_LANES))
    {
        rank_line_decimal(results, "  match: a reference spectrum of ", peaks_most);
        rank_line_decimal(results, " peaks passes the chunk of ", RANK_CHUNK_LANES);
        mmgr_line_put(&results->line, " lanes");
        rank_line_end(results);
        ok = 0;
    }
    ok = ok && rank_match_sized(&match_device, query_peaks_max, peak_layout.limbs, match_limbs);
    // The stage's cells on the temporary tier, each at its bound, which the stage gives back newest first. A query's
    // peaks and reference spectra, and a chunk's retained lanes and records
    unsigned int *const query_atoms =
        (unsigned int *)rank_cell(query_peaks_max * peak_layout.limbs, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const query_reference = (unsigned int *)rank_cell(reference_most, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const matched_lanes = (unsigned int *)rank_cell(RANK_CHUNK_LANES, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const matched_records =
        (unsigned int *)rank_cell(RANK_CHUNK_LANES * match_limbs, EMBED_SIZEOF(unsigned int), 1);
    void *const stage_cells[4] = {matched_records, matched_lanes, query_reference, query_atoms};
    ok = ok && !rank_cells_refused(results);
    rank_line_decimal(results, "  match: cells sized for ", query_peaks_max);
    rank_line_decimal(results, " peaks and ", reference_most);
    mmgr_line_put(&results->line, " reference spectra a query");
    rank_line_end(results);
    for (unsigned long long each = 0ULL; ok && (each < query_count); each += 1ULL)
    {
        const unsigned int spectrum_q = query[each];
        const unsigned int query_mode = mode[spectrum_q];
        const unsigned long long query_peaks = set.mz.row_start[spectrum_q + 1ULL] - set.mz.row_start[spectrum_q];
        query_pair_first[each] = pair_used;
        if ((query_peaks == 0ULL) || (inside_count[each] == 0ULL))
        {
            continue;
        }
        EMBED_CALL(memor.set, MemoriaCfg, .dst = query_atoms,
                   .bytes = (embed_word)(query_peaks * peak_layout.limbs * EMBED_SIZEOF(unsigned int)), .val = 0);
        peak_put(spectrum_q, query_atoms);
        ok = rank_match_query(&match_device, query_atoms, (embed_word)(query_peaks * peak_layout.limbs));
        unsigned long long reference_used = 0ULL;
        for (unsigned long long position = 0ULL; ok && (position < inside_count[each]); position += 1ULL)
        {
            const unsigned int named = inside[inside_first[each] + position];
            for (unsigned long long at = formula_structure_first[named]; at < formula_structure_first[named + 1ULL];
                 at += 1ULL)
            {
                const unsigned int structure = formula_structure[at];
                for (unsigned long long spectrum_at = structure_reference_first[structure];
                     spectrum_at < structure_reference_first[structure + 1ULL]; spectrum_at += 1ULL)
                {
                    const unsigned int spectrum = structure_reference[spectrum_at];
                    const unsigned long long peaks = set.mz.row_start[spectrum + 1ULL] - set.mz.row_start[spectrum];
                    if ((mode[spectrum] == query_mode) && (peaks > 0ULL))
                    {
                        query_reference[reference_used] = spectrum;
                        reference_used += 1ULL;
                    }
                }
            }
        }
        // A spectrum's retained lanes are one pair, and a run of one (spectrum, query peak) is one group. The slices of
        // one spectrum go on with its pair and its groups
        unsigned int open_spectrum = RANK_ABSENT;
        unsigned long long open_peak = ~0ULL;
        unsigned long long start = 0ULL;
        while (ok && (start < reference_used))
        {
            // a chunk: reference spectra until their lanes would pass the chunk, at least one
            const unsigned int *const chunk = &query_reference[start];
            unsigned long long chunk_used = 0ULL;
            unsigned long long lanes = 0ULL;
            unsigned long long reference_peaks = 0ULL;
            while ((start + chunk_used) < reference_used)
            {
                const unsigned long long peaks =
                    set.mz.row_start[chunk[chunk_used] + 1ULL] - set.mz.row_start[chunk[chunk_used]];
                if ((chunk_used != 0ULL) && ((lanes + (query_peaks * peaks)) > RANK_CHUNK_LANES))
                {
                    break;
                }
                lanes += query_peaks * peaks;
                reference_peaks += peaks;
                chunk_used += 1ULL;
            }
            start += chunk_used;
            // The query's peaks of a slice: all of them, except where one spectrum's lanes pass the chunk. Then a
            // slice holds as many as fit
            const unsigned long long slice_peaks =
                (lanes > RANK_CHUNK_LANES) ? (RANK_CHUNK_LANES / reference_peaks) : query_peaks;
            // the chunk's peaks, and each spectrum's first lane, first peak and peak count, cells of the temporary tier
            // that the chunk gives back
            unsigned int *const reference_atoms =
                (unsigned int *)rank_cell((reference_peaks * peak_layout.limbs) + 1ULL, EMBED_SIZEOF(unsigned int), 1);
            unsigned long long *const lane_first =
                (unsigned long long *)rank_cell(chunk_used + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
            unsigned int *const atom_first = (unsigned int *)rank_cell(chunk_used, EMBED_SIZEOF(unsigned int), 1);
            unsigned int *const chunk_peaks = (unsigned int *)rank_cell(chunk_used, EMBED_SIZEOF(unsigned int), 1);
            void *const chunk_cells[4] = {chunk_peaks, atom_first, lane_first, reference_atoms};
            ok = !rank_cells_refused(results);
            unsigned long long atom = 0ULL;
            for (unsigned long long local = 0ULL; ok && (local < chunk_used); local += 1ULL)
            {
                const unsigned int spectrum = chunk[local];
                const unsigned long long peaks = set.mz.row_start[spectrum + 1ULL] - set.mz.row_start[spectrum];
                peak_put(spectrum, &reference_atoms[atom * peak_layout.limbs]);
                atom_first[local] = (unsigned int)atom;
                chunk_peaks[local] = (unsigned int)peaks;
                atom += peaks;
            }
            for (unsigned long long query_first = 0ULL; ok && (query_first < query_peaks); query_first += slice_peaks)
            {
                const unsigned long long slice =
                    ((query_peaks - query_first) < slice_peaks) ? (query_peaks - query_first) : slice_peaks;
                unsigned long long lane_at = 0ULL;
                for (unsigned long long local = 0ULL; local < chunk_used; local += 1ULL)
                {
                    lane_first[local] = lane_at;
                    lane_at += slice * chunk_peaks[local];
                }
                lane_first[chunk_used] = lane_at;
                const RankMatchChunk run = {&match,      match_field, reference_atoms, reference_peaks,
                                            lane_first,  atom_first,  chunk_peaks,     (embed_word)chunk_used,
                                            query_first, slice,       RANK_MODES,      query_mode,
                                            lane_at};
                unsigned long long retained = 0ULL;
                ok = rank_match_chunk(results, &match_device, &run, matched_lanes, matched_records, &retained,
                                      &match_tally.microseconds);
                match_tally.lanes += lane_at;
                // each retained lane, least first: its spectrum and query peak from the slice's first lanes
                unsigned long long local = 0ULL;
                for (unsigned long long matched_at = 0ULL; ok && (matched_at < retained); matched_at += 1ULL)
                {
                    const unsigned long long lane_index = matched_lanes[matched_at];
                    while (lane_index >= lane_first[local + 1ULL])
                    {
                        local += 1ULL;
                    }
                    const unsigned int spectrum = chunk[local];
                    const unsigned long long query_peak =
                        query_first + ((lane_index - lane_first[local]) / chunk_peaks[local]);
                    if (spectrum != open_spectrum)
                    {
                        const unsigned int query_at = (unsigned int)each;
                        const unsigned int group_at = (unsigned int)group_used;
                        // Explicit casts read each number as the bytes of its text
                        ok = (mmgr_line_put_n(&pair_query_text.line, (const char *)&query_at, EMBED_SIZEOF(query_at)) ==
                              EMBED_SIZEOF(query_at)) &&
                             (mmgr_line_put_n(&pair_spectrum_text.line, (const char *)&spectrum,
                                              EMBED_SIZEOF(spectrum)) == EMBED_SIZEOF(spectrum)) &&
                             (mmgr_line_put_n(&pair_group_first_text.line, (const char *)&group_at,
                                              EMBED_SIZEOF(group_at)) == EMBED_SIZEOF(group_at));
                        pair_used += 1ULL;
                        query_pair_count[each] += 1ULL;
                        open_spectrum = spectrum;
                        open_peak = ~0ULL;
                    }
                    if (ok && (query_peak != open_peak))
                    {
                        const unsigned int record_at = (unsigned int)(matched_used / match_limbs);
                        // Explicit cast reads the record's number as the bytes of the text
                        ok = mmgr_line_put_n(&matched_group_first_text.line, (const char *)&record_at,
                                             EMBED_SIZEOF(record_at)) == EMBED_SIZEOF(record_at);
                        group_used += 1ULL;
                        open_peak = query_peak;
                    }
                    const embed_word record_bytes = match_limbs * EMBED_SIZEOF(unsigned int);
                    // Explicit cast reads the record as the bytes of the text
                    ok = ok &&
                         (mmgr_line_put_n(&matched_text.line, (const char *)&matched_records[matched_at * match_limbs],
                                          record_bytes) == record_bytes);
                    matched_used += ok ? match_limbs : 0ULL;
                }
            }
            rank_cells_given(chunk_cells, 4u);
        }
    }
    rank_cells_given(stage_cells, 4u);
    rank_match_close(&match_device);
    rank_machine_release(&match);
    for (unsigned int list = 0u; list < 5u; list += 1u)
    {
        if (!mmgr_line_ok(&match_lists[list]->line))
        {
            mmgr_line_put(&results->line, "  a list of the match passed RANK_LIST_BYTES, or the pool refused its text");
            rank_line_end(results);
            ok = 0;
        }
    }
    if (!ok)
    {
        (void)rank_cells_refused(results);
        return 0;
    }
    // The lists, copies out of their texts on the temporary tier for the rest of the run. Each text holds its copy
    // until its end. Explicit casts read the bytes of each copy as the 32-bit numbers and records that the stage put
    const unsigned int *const pair_query = (const unsigned int *)platform_text_bytes(&pair_query_text);
    const unsigned int *const pair_spectrum = (const unsigned int *)platform_text_bytes(&pair_spectrum_text);
    const unsigned int *const pair_group_first = (const unsigned int *)platform_text_bytes(&pair_group_first_text);
    const unsigned int *const matched_group_first =
        (const unsigned int *)platform_text_bytes(&matched_group_first_text);
    const unsigned int *const matched = (const unsigned int *)platform_text_bytes(&matched_text);
    if ((pair_query == EMBED_NULL) || (pair_spectrum == EMBED_NULL) || (pair_group_first == EMBED_NULL) ||
        (matched_group_first == EMBED_NULL) || (matched == EMBED_NULL))
    {
        mmgr_line_put(&results->line, "  the pool refused a copy of a list of the match");
        rank_line_end(results);
        return 0;
    }
    const unsigned long long matched_count = matched_used / match_limbs;
    const unsigned long long pair_count = pair_used;
    const unsigned long long peak_group_count = group_used;
    rank_tally_line(results, "match", &match_tally);
    rank_line_decimal(results, "  match: pairs containing a matched peak ", pair_count);
    rank_line_decimal(results, "; (pair, query peak) groups ", peak_group_count);
    rank_line_decimal(results, "; matched lanes retained ", matched_count);
    rank_line_end(results);

    // peak: each (pair, query peak) group's heaviest weight
    RankMachine value_order;
    ok = rank_value_order_position(results, weight_field, match_limbs, &value_order);
    unsigned long long *const peak_first =
        (unsigned long long *)rank_cell(peak_group_count + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    unsigned long long *const peak_count =
        (unsigned long long *)rank_cell(peak_group_count + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    unsigned int *const matched_entry = (unsigned int *)rank_cell(matched_count + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const peak_winner = (unsigned int *)rank_cell(peak_group_count + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    if (rank_cells_refused(results))
    {
        return 0;
    }
    for (unsigned long long group = 0ULL; group < peak_group_count; group += 1ULL)
    {
        peak_first[group] = matched_group_first[group];
        const unsigned long long past =
            ((group + 1ULL) < peak_group_count) ? matched_group_first[group + 1ULL] : matched_count;
        peak_count[group] = past - peak_first[group];
    }
    for (unsigned long long record = 0ULL; record < matched_count; record += 1ULL)
    {
        matched_entry[record] = (unsigned int)record;
    }
    RankTally peak_tally = {0ULL, 0ULL};
    const RankGroups peak_groups = {peak_first, peak_count, matched_entry, peak_group_count};
    ok = ok && rank_group_best(results, "peak", &value_order, rank_output(&value_order, 0u), matched, matched_count,
                               &peak_groups, peak_winner, &peak_tally.microseconds);
    rank_machine_release(&value_order);
    rank_tally_line(results, "peak tournament", &peak_tally);

    // sum: M per pair, the sum of its query peaks' retained weights
    unsigned long long *const pair_first =
        (unsigned long long *)rank_cell(pair_count + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    unsigned long long *const pair_peaks =
        (unsigned long long *)rank_cell(pair_count + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    if (rank_cells_refused(results))
    {
        return 0;
    }
    for (unsigned long long pair = 0ULL; pair < pair_count; pair += 1ULL)
    {
        pair_first[pair] = pair_group_first[pair];
        const unsigned long long past = ((pair + 1ULL) < pair_count) ? pair_group_first[pair + 1ULL] : peak_group_count;
        pair_peaks[pair] = past - pair_first[pair];
    }
    RankTally weight_tally = {0ULL, 0ULL};
    const RankGroups pair_groups = {pair_first, pair_peaks, peak_winner, pair_count};
    // The sums outlast the call that makes them, in a text on the movable tier. The run reads them through a copy on
    // the temporary tier, which the text holds until its end. Explicit cast reads the bytes of the copy as the records
    // of the sums
    PlatformText weight_text;
    platform_text_begun(&weight_text, RANK_LIST_BYTES, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    RankField weight_sum_field = {0u, 0u};
    unsigned int weight_sum_limbs = 0u;
    ok = ok && rank_group_sum(results, "weight", weight_field, match_limbs, matched, matched_count, &pair_groups,
                              &weight_text, &weight_sum_field, &weight_sum_limbs, &weight_tally.microseconds);
    const unsigned int *const weight_sums = ok ? (const unsigned int *)platform_text_bytes(&weight_text) : EMBED_NULL;
    ok = ok && (weight_sums != EMBED_NULL);
    rank_tally_line(results, "weight sums", &weight_tally);

    // norm: Q and R, the sum of I^2 over each spectrum a pair names.
    // Each pair names two spectra, and so the spectra of the norms number twice the pairs at max
    unsigned int *const norm_of_reference = (unsigned int *)rank_cell(spectra + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const norm_of_query = (unsigned int *)rank_cell(query_count + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const norm_spectrum =
        (unsigned int *)rank_cell((2ULL * pair_count) + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    if (rank_cells_refused(results))
    {
        return 0;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = norm_of_reference,
               .bytes = (embed_word)((spectra + 1ULL) * EMBED_SIZEOF(unsigned int)), .val = 0xFF);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = norm_of_query,
               .bytes = (embed_word)((query_count + 1ULL) * EMBED_SIZEOF(unsigned int)), .val = 0xFF);
    unsigned long long norm_used = 0ULL;
    for (unsigned long long pair = 0ULL; pair < pair_count; pair += 1ULL)
    {
        const unsigned int pair_query_at = pair_query[pair];
        const unsigned int pair_reference = pair_spectrum[pair];
        if (norm_of_query[pair_query_at] == RANK_ABSENT)
        {
            norm_of_query[pair_query_at] = (unsigned int)norm_used;
            norm_spectrum[norm_used] = query[pair_query_at];
            norm_used += 1ULL;
        }
        if (norm_of_reference[pair_reference] == RANK_ABSENT)
        {
            norm_of_reference[pair_reference] = (unsigned int)norm_used;
            norm_spectrum[norm_used] = pair_reference;
            norm_used += 1ULL;
        }
    }
    unsigned long long norm_peaks = 0ULL;
    for (unsigned long long each = 0ULL; each < norm_used; each += 1ULL)
    {
        norm_peaks += set.mz.row_start[norm_spectrum[each] + 1ULL] - set.mz.row_start[norm_spectrum[each]];
    }
    RankMachine norm;
    {
        ExactRecordProgram program;
        exact_record_open(&program);
        // I = m 2^s on the row's least power of two, as the match reads it
        const unsigned int intensity_field =
            exact_record_member_field(&program, RANK_MANTISSA_FIELD_BITS, peak_layout.intensity_offset);
        const unsigned int shift_field =
            exact_record_member_field(&program, peak_layout.shift_bits, peak_layout.shift_offset);
        const unsigned int intensity =
            exact_record_product(&program, exact_record_read_unsigned(&program, intensity_field, 0u),
                                 exact_record_two_to(&program, exact_record_read_unsigned(&program, shift_field, 0u),
                                                     peak_layout.shift_bits));
        unsigned int square = exact_record_product(&program, intensity, intensity);
        const unsigned int limbs[ENGINE_RECORD_MEMBERS_MAX] = {peak_layout.limbs, 0u, 0u};
        ok = ok && rank_machine_load(results, "norm", &program, &square, 1u, 1u, limbs, &norm);
        exact_record_close(&program);
    }
    unsigned int *const norm_atoms =
        (unsigned int *)rank_cell((norm_peaks + 1ULL) * peak_layout.limbs, EMBED_SIZEOF(unsigned int), 1);
    unsigned long long *const norm_first =
        (unsigned long long *)rank_cell(norm_used + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    unsigned long long *const norm_count =
        (unsigned long long *)rank_cell(norm_used + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    unsigned int *const norm_entry = (unsigned int *)rank_cell(norm_peaks + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    if (rank_cells_refused(results))
    {
        return 0;
    }
    unsigned long long norm_atom = 0ULL;
    for (unsigned long long each = 0ULL; each < norm_used; each += 1ULL)
    {
        const unsigned int spectrum = norm_spectrum[each];
        const unsigned long long peaks = set.mz.row_start[spectrum + 1ULL] - set.mz.row_start[spectrum];
        norm_first[each] = norm_atom;
        norm_count[each] = peaks;
        peak_put(spectrum, &norm_atoms[norm_atom * peak_layout.limbs]);
        for (unsigned long long peak = 0ULL; peak < peaks; peak += 1ULL)
        {
            norm_entry[norm_atom + peak] = (unsigned int)(norm_atom + peak);
        }
        norm_atom += peaks;
    }
    const unsigned int norm_limbs = ok ? norm.layout.out_limbs : 1u;
    unsigned int *const norm_squares =
        (unsigned int *)rank_cell((norm_peaks + 1ULL) * norm_limbs, EMBED_SIZEOF(unsigned int), 1);
    ok = ok && !rank_cells_refused(results);
    RankTally square_tally = {norm_peaks, 0ULL};
    const unsigned int *const norm_in[ENGINE_RECORD_MEMBERS_MAX] = {norm_atoms, EMBED_NULL, EMBED_NULL};
    const unsigned long long norm_bodies[ENGINE_RECORD_MEMBERS_MAX] = {norm_peaks, 0ULL, 0ULL};
    ok = ok && rank_sweep(results, "norm", &norm, norm_in, norm_bodies, EMBED_NULL, norm_peaks, norm_squares,
                          &square_tally.microseconds);
    const RankField square_field = ok ? rank_output(&norm, 0u) : RankField{0u, 0u};
    rank_machine_release(&norm);
    RankTally norm_tally = {0ULL, 0ULL};
    const RankGroups norm_groups = {norm_first, norm_count, norm_entry, norm_used};
    // the sums in a text on the movable tier, read through a copy as the weight sums are.
    // Explicit cast reads the bytes of the copy as the records of the sums
    PlatformText norm_text;
    platform_text_begun(&norm_text, RANK_LIST_BYTES, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    RankField norm_sum_field = {0u, 0u};
    unsigned int norm_sum_limbs = 0u;
    ok = ok && rank_group_sum(results, "norm", square_field, norm_limbs, norm_squares, norm_peaks, &norm_groups,
                              &norm_text, &norm_sum_field, &norm_sum_limbs, &norm_tally.microseconds);
    const unsigned int *const norm_sums = ok ? (const unsigned int *)platform_text_bytes(&norm_text) : EMBED_NULL;
    ok = ok && (norm_sums != EMBED_NULL);
    rank_tally_line(results, "norm squares", &square_tally);
    rank_tally_line(results, "norm sums", &norm_tally);

    // score: (M^2, Q R) per pair
    RankMachine score;
    {
        ExactRecordProgram program;
        exact_record_open(&program);
        const unsigned int matched_field =
            exact_record_member_field(&program, weight_sum_field.bits, weight_sum_field.offset);
        const unsigned int norm_field = exact_record_member_field(&program, norm_sum_field.bits, norm_sum_field.offset);
        const unsigned int m = exact_record_read(&program, matched_field, 0u);
        unsigned int outputs[2];
        outputs[0] = exact_record_product(&program, m, m);
        outputs[1] = exact_record_product(&program, exact_record_read(&program, norm_field, 1u),
                                          exact_record_read(&program, norm_field, 2u));
        const unsigned int limbs[ENGINE_RECORD_MEMBERS_MAX] = {weight_sum_limbs, norm_sum_limbs, norm_sum_limbs};
        ok = ok && rank_machine_load(results, "score", &program, outputs, 2u, 3u, limbs, &score);
        exact_record_close(&program);
    }
    const unsigned int score_limbs = ok ? score.layout.out_limbs : 1u;
    unsigned int *const score_index =
        (unsigned int *)rank_cell((3ULL * pair_count) + 3ULL, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const scores =
        (unsigned int *)rank_cell((pair_count + 1ULL) * score_limbs, EMBED_SIZEOF(unsigned int), 1);
    if (rank_cells_refused(results))
    {
        return 0;
    }
    for (unsigned long long pair = 0ULL; pair < pair_count; pair += 1ULL)
    {
        score_index[3ULL * pair] = (unsigned int)pair;
        score_index[(3ULL * pair) + 1ULL] = norm_of_query[pair_query[pair]];
        score_index[(3ULL * pair) + 2ULL] = norm_of_reference[pair_spectrum[pair]];
    }
    RankTally score_tally = {pair_count, 0ULL};
    const unsigned int *const score_in[ENGINE_RECORD_MEMBERS_MAX] = {weight_sums, norm_sums, norm_sums};
    const unsigned long long score_bodies[ENGINE_RECORD_MEMBERS_MAX] = {pair_count + 1ULL, norm_used + 1ULL,
                                                                        norm_used + 1ULL};
    ok = ok && rank_sweep(results, "score", &score, score_in, score_bodies, score_index, pair_count, scores,
                          &score_tally.microseconds);
    const RankField score_numerator = ok ? rank_output(&score, 0u) : RankField{0u, 0u};
    const RankField score_denominator = ok ? rank_output(&score, 1u) : RankField{0u, 0u};
    rank_machine_release(&score);
    rank_tally_line(results, "score", &score_tally);
    RankMachine ratio_order;
    ok = ok && rank_ratio_order_position(results, score_numerator, score_denominator, score_limbs, &ratio_order);
    if (!ok)
    {
        return 0;
    }
    const RankField order_sign = rank_output(&ratio_order, 0u);

    // structure: each (molecule, structure) group's heaviest pair.
    // A group holds a pair at least, and each pair is of one query and so of one molecule. The groups and their entries
    // therefore number the pairs at max
    unsigned int *const structure_group = (unsigned int *)rank_cell(structures + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const group_structure = (unsigned int *)rank_cell(pair_count + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const group_entry = (unsigned int *)rank_cell(pair_count + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    unsigned long long *const molecule_group_first =
        (unsigned long long *)rank_cell(molecule_count + 2ULL, EMBED_SIZEOF(unsigned long long), 1);
    unsigned int *const group_first_list = (unsigned int *)rank_cell(pair_count + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const group_count_list = (unsigned int *)rank_cell(pair_count + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    if (rank_cells_refused(results))
    {
        return 0;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = structure_group,
               .bytes = (embed_word)((structures + 1ULL) * EMBED_SIZEOF(unsigned int)), .val = 0xFF);
    unsigned long long structure_groups_used = 0ULL;
    unsigned long long entry_used = 0ULL;
    for (unsigned long long molecule = 0ULL; molecule < molecule_count; molecule += 1ULL)
    {
        molecule_group_first[molecule] = structure_groups_used;
        const unsigned long long base = structure_groups_used;
        for (unsigned long long at = molecule_query_first[molecule]; at < molecule_query_first[molecule + 1ULL];
             at += 1ULL)
        {
            const unsigned int formula_entry = molecule_query[at];
            for (unsigned long long pair = query_pair_first[formula_entry];
                 pair < (query_pair_first[formula_entry] + query_pair_count[formula_entry]); pair += 1ULL)
            {
                const unsigned int structure = set.text[RANK_KEY][pair_spectrum[pair]];
                if (structure_group[structure] == RANK_ABSENT)
                {
                    structure_group[structure] = (unsigned int)(structure_groups_used - base);
                    group_structure[structure_groups_used] = structure;
                    group_count_list[structure_groups_used] = 0u;
                    structure_groups_used += 1ULL;
                }
                group_count_list[base + structure_group[structure]] += 1u;
            }
        }
        unsigned int running = (unsigned int)entry_used;
        for (unsigned long long group = base; group < structure_groups_used; group += 1ULL)
        {
            group_first_list[group] = running;
            running += group_count_list[group];
        }
        entry_used = running;
        for (unsigned long long group = base; group < structure_groups_used; group += 1ULL)
        {
            group_count_list[group] = 0u;
        }
        for (unsigned long long at = molecule_query_first[molecule]; at < molecule_query_first[molecule + 1ULL];
             at += 1ULL)
        {
            const unsigned int formula_entry = molecule_query[at];
            for (unsigned long long pair = query_pair_first[formula_entry];
                 pair < (query_pair_first[formula_entry] + query_pair_count[formula_entry]); pair += 1ULL)
            {
                const unsigned int structure = set.text[RANK_KEY][pair_spectrum[pair]];
                const unsigned long long group = base + structure_group[structure];
                group_entry[group_first_list[group] + group_count_list[group]] = (unsigned int)pair;
                group_count_list[group] += 1u;
            }
        }
        for (unsigned long long group = base; group < structure_groups_used; group += 1ULL)
        {
            structure_group[group_structure[group]] = RANK_ABSENT;
        }
    }
    molecule_group_first[molecule_count] = structure_groups_used;
    const unsigned long long group_count = structure_groups_used;
    unsigned long long *const structure_first =
        (unsigned long long *)rank_cell(group_count + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    unsigned long long *const structure_count =
        (unsigned long long *)rank_cell(group_count + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    unsigned int *const structure_winner = (unsigned int *)rank_cell(group_count + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    if (rank_cells_refused(results))
    {
        return 0;
    }
    for (unsigned long long group = 0ULL; group < group_count; group += 1ULL)
    {
        structure_first[group] = group_first_list[group];
        structure_count[group] = group_count_list[group];
    }
    RankTally structure_tally = {0ULL, 0ULL};
    const RankGroups structure_groups = {structure_first, structure_count, group_entry, group_count};
    ok = rank_group_best(results, "structure", &ratio_order, order_sign, scores, pair_count, &structure_groups,
                         structure_winner, &structure_tally.microseconds);
    rank_tally_line(results, "structure tournament", &structure_tally);

    // list: per molecule, repeated tournaments over the pairs that its structures' tournaments won, heaviest first
    unsigned long long *const list_first =
        (unsigned long long *)rank_cell(molecule_count + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    unsigned long long *const list_count =
        (unsigned long long *)rank_cell(molecule_count + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    unsigned int *const list_entry = (unsigned int *)rank_cell(group_count + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const list_group = (unsigned int *)rank_cell(group_count + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const list_winner = (unsigned int *)rank_cell(molecule_count + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const chosen =
        (unsigned int *)rank_cell((molecule_count * RANK_LIST_MAX) + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const chosen_count = (unsigned int *)rank_cell(molecule_count + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    if (rank_cells_refused(results))
    {
        return 0;
    }
    for (unsigned long long molecule = 0ULL; molecule < molecule_count; molecule += 1ULL)
    {
        list_first[molecule] = molecule_group_first[molecule];
        list_count[molecule] = molecule_group_first[molecule + 1ULL] - molecule_group_first[molecule];
        for (unsigned long long group = molecule_group_first[molecule]; group < molecule_group_first[molecule + 1ULL];
             group += 1ULL)
        {
            list_entry[group] = structure_winner[group];
            list_group[group] = (unsigned int)group;
        }
    }
    RankTally list_tally = {0ULL, 0ULL};
    for (unsigned int pick = 0u; ok && (pick < RANK_LIST_MAX); pick += 1u)
    {
        const RankGroups list_groups = {list_first, list_count, list_entry, molecule_count};
        ok = rank_group_best(results, "list", &ratio_order, order_sign, scores, pair_count, &list_groups, list_winner,
                             &list_tally.microseconds);
        for (unsigned long long molecule = 0ULL; ok && (molecule < molecule_count); molecule += 1ULL)
        {
            if (list_winner[molecule] == RANK_ABSENT)
            {
                continue;
            }
            const unsigned long long base = list_first[molecule];
            unsigned long long at = 0ULL;
            while (list_entry[base + at] != list_winner[molecule])
            {
                at += 1ULL;
            }
            chosen[(molecule * RANK_LIST_MAX) + chosen_count[molecule]] = list_group[base + at];
            chosen_count[molecule] += 1u;
            for (unsigned long long move = at; (move + 1ULL) < list_count[molecule]; move += 1ULL)
            {
                list_entry[base + move] = list_entry[base + move + 1ULL];
                list_group[base + move] = list_group[base + move + 1ULL];
            }
            list_count[molecule] -= 1ULL;
        }
    }
    rank_machine_release(&ratio_order);
    rank_tally_line(results, "list tournaments", &list_tally);
    if (!ok)
    {
        return 0;
    }

    // each molecule's list: the chosen structures, then its unscored candidates in structure order, to 25. In validate
    // the answer's place in it. In test the list's SMILES, each structure's from its first reference spectrum that
    // contains one, written as the molecule's line of the submission
    PlatformFile *submission = EMBED_NULL;
    const unsigned long long molecule_names = set.strings[RANK_MOLECULE].count;
    unsigned int *const structure_smiles = (unsigned int *)rank_cell(structures + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    unsigned char *const molecule_written = (unsigned char *)rank_cell(molecule_names + 1ULL, 1u, 1);
    // each structure's mark, and a molecule's candidates, each structure once, and the room their sort takes
    unsigned char *const structure_mark = (unsigned char *)rank_cell(structures + 1ULL, 1u, 1);
    unsigned int *const candidate = (unsigned int *)rank_cell(structures + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const candidate_room = (unsigned int *)rank_cell(structures + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    if (rank_cells_refused(results))
    {
        return 0;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = structure_smiles,
               .bytes = (embed_word)((structures + 1ULL) * EMBED_SIZEOF(unsigned int)), .val = 0xFF);
    for (unsigned long long spectrum = 0ULL; spectrum < spectra; spectrum += 1ULL)
    {
        const unsigned int structure = set.text[RANK_KEY][spectrum];
        if (reference[spectrum] && (structure_smiles[structure] == RANK_ABSENT))
        {
            structure_smiles[structure] = set.text[RANK_SMILES][spectrum];
        }
    }
    // Explicit cast reads the graph stage's text as its bytes, whole and no longer put to
    const char *const graph_bytes = platform_text_bytes(&graph_text);
    if (test)
    {
        submission =
            (engine_directories_make(submission_path, 0) != 0) ? platform_file_open(submission_path, "wb") : EMBED_NULL;
        if (submission == EMBED_NULL)
        {
            mmgr_line_put(&results->line, "  the submission did not open: ");
            mmgr_line_put(&results->line, submission_path);
            rank_line_end(results);
            return 0;
        }
        {
            mmgr_line_put(platform_file_line(submission), "molecule_id,smiles\n");
        }
    }
    unsigned long long given_none = 0ULL;
    unsigned long long rank_counts[RANK_LIST_MAX + 1u];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = rank_counts, .bytes = EMBED_SIZEOF(rank_counts), .val = 0);
    unsigned long long truth_no_reference = 0ULL;
    unsigned long long truth_outside = 0ULL;
    unsigned long long truth_unscored = 0ULL;
    unsigned long long truth_isomer = 0ULL;
    unsigned long long merge_counts[RANK_MERGES][RANK_LIST_MAX + 1u];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = merge_counts, .bytes = EMBED_SIZEOF(merge_counts), .val = 0);
    unsigned long long pool_refused = 0ULL;
    unsigned long long graph_listed = 0ULL;
    for (unsigned long long molecule = 0ULL; molecule < molecule_count; molecule += 1ULL)
    {
        unsigned long long candidate_count = 0ULL;
        for (unsigned long long at = molecule_query_first[molecule]; at < molecule_query_first[molecule + 1ULL];
             at += 1ULL)
        {
            const unsigned int formula_entry = molecule_query[at];
            for (unsigned long long position = 0ULL; position < inside_count[formula_entry]; position += 1ULL)
            {
                const unsigned int named = inside[inside_first[formula_entry] + position];
                for (unsigned long long each = formula_structure_first[named];
                     each < formula_structure_first[named + 1ULL]; each += 1ULL)
                {
                    const unsigned int structure = formula_structure[each];
                    if (structure_mark[structure] == 0u)
                    {
                        structure_mark[structure] = 1u;
                        candidate[candidate_count] = structure;
                        candidate_count += 1ULL;
                    }
                }
            }
        }
        EMBED_CALL(memor.sort, MemoriaCfg, .dst = candidate, .bytes = EMBED_SIZEOF(unsigned int),
                   .scratch = candidate_room, .count = candidate_count, .order = rank_number_order);
        unsigned int list[RANK_LIST_MAX];
        unsigned int listed = 0u;
        for (unsigned int place = 0u; place < chosen_count[molecule]; place += 1u)
        {
            const unsigned int structure = group_structure[chosen[(molecule * RANK_LIST_MAX) + place]];
            list[listed] = structure;
            listed += 1u;
            structure_mark[structure] = 2u;
        }
        for (unsigned long long group = molecule_group_first[molecule]; group < molecule_group_first[molecule + 1ULL];
             group += 1ULL)
        {
            structure_mark[group_structure[group]] = 2u;
        }
        for (unsigned long long each = 0ULL; (each < candidate_count) && (listed < RANK_LIST_MAX); each += 1ULL)
        {
            if (structure_mark[candidate[each]] == 1u)
            {
                list[listed] = candidate[each];
                listed += 1u;
            }
        }
        // The molecule's pool: the matching list's structures, then each of its queries' candidates from the graph
        // stage. Then each order of the two
        rank_graph_pool_opened();
        unsigned int matched_entry[RANK_LIST_MAX];
        for (unsigned int at = 0u; at < listed; at += 1u)
        {
            const unsigned int smiles = structure_smiles[list[at]];
            unsigned int length = 0u;
            const char *const text =
                (smiles != RANK_ABSENT) ? rank_text(&set, RANK_SMILES, smiles, &length) : EMBED_NULL;
            matched_entry[at] = (text != EMBED_NULL) ? rank_graph_pool_put(text, length, 1, 0u) : RANK_ABSENT;
        }
        for (unsigned long long at = molecule_query_first[molecule]; at < molecule_query_first[molecule + 1ULL];
             at += 1ULL)
        {
            const unsigned int each = molecule_query[at];
            for (unsigned int place = 0u; place < graph_count[each]; place += 1u)
            {
                const char *const text =
                    &graph_bytes[graph_offset[((unsigned long long)each * RANK_GRAPH_POOL_MAX) + place]];
                // a SMILES of the graph stage is below RANK_GRAPH_SMILES_BYTES, and so its length fits unsigned int
                const unsigned int length =
                    (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = RANK_GRAPH_SMILES_BYTES);
                pool_refused += (rank_graph_pool_put(text, length, 0, place) == RANK_ABSENT) ? 1ULL : 0ULL;
            }
        }
        unsigned int graph_entry[RANK_GRAPH_POOL_MAX];
        const unsigned int graph_entries = rank_graph_pool_ranked(graph_entry);
        graph_listed += (graph_entries != 0u) ? 1ULL : 0ULL;
        const unsigned int chosen_listed = (chosen_count[molecule] < listed) ? chosen_count[molecule] : listed;
        const RankMergeRun chosen_run = {matched_entry, chosen_listed};
        const RankMergeRun unscored_run = {&matched_entry[chosen_listed], listed - chosen_listed};
        const RankMergeRun graph_run = {graph_entry, graph_entries};
        unsigned int merged[RANK_MERGES][RANK_LIST_MAX];
        unsigned int merged_count[RANK_MERGES];
        for (unsigned int order = 0u; order < RANK_MERGES; order += 1u)
        {
            merged_count[order] = rank_merged(order, &chosen_run, &unscored_run, &graph_run, merged[order]);
        }
        if (!test)
        {
            // The answer's entry in the pool: the entry of its structure where the matching list holds it, as the
            // matching ranker places it, and else the entry of its graph. Then its place in each order
            unsigned int answer_entry = RANK_ABSENT;
            for (unsigned int at = 0u; at < listed; at += 1u)
            {
                answer_entry = ((answer_entry == RANK_ABSENT) && (list[at] == molecule_name[molecule]))
                                   ? matched_entry[at]
                                   : answer_entry;
            }
            const unsigned int answer_smiles =
                set.text[RANK_SMILES][query[molecule_query[molecule_query_first[molecule]]]];
            unsigned int answer_length = 0u;
            const char *const answer_text = ((answer_entry == RANK_ABSENT) && (answer_smiles != RANK_ABSENT))
                                                ? rank_text(&set, RANK_SMILES, answer_smiles, &answer_length)
                                                : EMBED_NULL;
            answer_entry =
                (answer_text != EMBED_NULL) ? rank_graph_pool_found(answer_text, answer_length) : answer_entry;
            for (unsigned int order = 0u; order < RANK_MERGES; order += 1u)
            {
                unsigned int place = 0u;
                for (unsigned int at = 0u; at < merged_count[order]; at += 1u)
                {
                    place = ((place == 0u) && (answer_entry != RANK_ABSENT) && (merged[order][at] == answer_entry))
                                ? (at + 1u)
                                : place;
                }
                merge_counts[order][place] += 1ULL;
            }
        }
        if (test)
        {
            // the molecule's id, then the SMILES of its list in the submitted order joined by ';', or C where it lists
            // none
            unsigned int written = 0u;
            {
                mmgr_line_put(platform_file_line(submission),
                              rank_string(&set, RANK_MOLECULE, molecule_name[molecule]));
                mmgr_line_put(platform_file_line(submission), ",");
            }
            for (unsigned int at = 0u; at < merged_count[RANK_MERGE_SUBMITTED]; at += 1u)
            {
                unsigned int length = 0u;
                const char *const smiles = rank_graph_pool_smiles(merged[RANK_MERGE_SUBMITTED][at], &length);
                mmgr_line_put(platform_file_line(submission), (written == 0u) ? "" : ";");
                (void)mmgr_line_put_n(platform_file_line(submission), smiles, length);
                written += 1u;
            }
            {
                mmgr_line_put(platform_file_line(submission), (written == 0u) ? "C" : "");
                mmgr_line_put(platform_file_line(submission), "\n");
            }
            given_none += (written == 0u) ? 1ULL : 0ULL;
            molecule_written[molecule_name[molecule]] = 1u;
        }
        else
        {
            const unsigned int truth = molecule_name[molecule];
            unsigned int place = 0u;
            for (unsigned int at = 0u; at < listed; at += 1u)
            {
                place = ((place == 0u) && (list[at] == truth)) ? (at + 1u) : place;
            }
            rank_counts[place] += 1ULL;
            const int has_reference = structure_reference_first[truth + 1ULL] != structure_reference_first[truth];
            const int is_candidate = rank_number_found(candidate, candidate_count, truth);
            int is_scored = 0;
            for (unsigned long long group = molecule_group_first[molecule];
                 group < molecule_group_first[molecule + 1ULL]; group += 1ULL)
            {
                is_scored = is_scored || (group_structure[group] == truth);
            }
            truth_no_reference += has_reference ? 0ULL : 1ULL;
            truth_outside += (has_reference && !is_candidate) ? 1ULL : 0ULL;
            truth_unscored += (is_candidate && !is_scored) ? 1ULL : 0ULL;
            // A miss, the answer past place 1. Its cause, and the structure the list puts first, each's cosine
            // squared in parts per million and whether the two share a formula
            if (place != 1u)
            {
                unsigned int truth_group = RANK_ABSENT;
                for (unsigned long long group = molecule_group_first[molecule];
                     group < molecule_group_first[molecule + 1ULL]; group += 1ULL)
                {
                    truth_group = (group_structure[group] == truth) ? (unsigned int)group : truth_group;
                }
                mmgr_line_put(&results->line, "  miss ");
                mmgr_line_put(&results->line, rank_string(&set, RANK_KEY, truth));
                if (place == 0u)
                {
                    mmgr_line_put(&results->line, " not listed: ");
                }
                else
                {
                    rank_line_decimal(results, " place ", place);
                    mmgr_line_put(&results->line, ": ");
                }
                mmgr_line_put(&results->line, !has_reference  ? "no reference spectrum"
                                              : !is_candidate ? "formula outside every window"
                                              : !is_scored    ? "no matched peak"
                                                              : "outranked");
                if (chosen_count[molecule] != 0u)
                {
                    const unsigned int first_group = chosen[(molecule * RANK_LIST_MAX)];
                    const unsigned int first = group_structure[first_group];
                    const int same_formula = formula_text_of_structure[first] == formula_text_of_structure[truth];
                    mmgr_line_put(&results->line, "; first ");
                    mmgr_line_put(&results->line, rank_string(&set, RANK_KEY, first));
                    rank_line_decimal(results, " cos2 ",
                                      rank_score_ppm(&scores[(embed_word)structure_winner[first_group] * score_limbs],
                                                     score_numerator, score_denominator));
                    if (truth_group != RANK_ABSENT)
                    {
                        rank_line_decimal(
                            results, ", answer cos2 ",
                            rank_score_ppm(&scores[(embed_word)structure_winner[truth_group] * score_limbs],
                                           score_numerator, score_denominator));
                    }
                    mmgr_line_put(&results->line, same_formula ? ", same formula" : ", another formula");
                    truth_isomer += (is_scored && same_formula) ? 1ULL : 0ULL;
                }
                rank_line_decimal(results, "; candidates ", candidate_count);
                rank_line_end(results);
            }
        }
        for (unsigned long long each = 0ULL; each < candidate_count; each += 1ULL)
        {
            structure_mark[candidate[each]] = 0u;
        }
        for (unsigned long long group = molecule_group_first[molecule]; group < molecule_group_first[molecule + 1ULL];
             group += 1ULL)
        {
            structure_mark[group_structure[group]] = 0u;
        }
    }
    int finished = 1;
    if (test)
    {
        // a test molecule with no query of a known mode lists none: given C
        unsigned long long unranked = 0ULL;
        for (unsigned long long spectrum = set_spectra; spectrum < spectra; spectrum += 1ULL)
        {
            const unsigned int name = set.text[RANK_MOLECULE][spectrum];
            if ((name != RANK_ABSENT) && (molecule_written[name] == 0u))
            {
                {
                    mmgr_line_put(platform_file_line(submission), rank_string(&set, RANK_MOLECULE, name));
                    mmgr_line_put(platform_file_line(submission), ",C\n");
                }
                molecule_written[name] = 1u;
                unranked += 1ULL;
            }
        }
        const int closed = platform_file_close(submission) == 0;
        mmgr_line_put(&results->line, "  submission ");
        mmgr_line_put(&results->line, submission_path);
        rank_line_decimal(results, ": molecules ", molecule_count + unranked);
        rank_line_decimal(results, "; with no candidate, given C, ", given_none);
        rank_line_decimal(results, "; with no query of a known mode, given C, ", unranked);
        rank_line_decimal(results, "; with a candidate of the graph stage ", graph_listed);
        rank_line_decimal(results, "; candidates the pool refused ", pool_refused);
        rank_line_end(results);
        sim_check(results, closed, "the submission is written");
        finished = closed;
    }
    else
    {
        rank_line_decimal(results, "  answers: molecules ", molecule_count);
        rank_line_decimal(results, "; with no reference spectrum ", truth_no_reference);
        rank_line_decimal(results, "; formula outside every window ", truth_outside);
        rank_line_decimal(results, "; candidate with no matched peak ", truth_unscored);
        rank_line_decimal(results, "; scored and outranked by a structure of its formula ", truth_isomer);
        rank_line_end(results);
        mmgr_line_put(&results->line, "  answers at each place, 1 to 25, then not listed:");
        for (unsigned int place = 1u; place <= RANK_LIST_MAX; place += 1u)
        {
            rank_line_decimal(results, " ", rank_counts[place]);
        }
        rank_line_decimal(results, "; ", rank_counts[0]);
        rank_line_end(results);
        // MRR@25 = sum count_k / k over the molecules: each count_k times lcm(1..25) / k summed, over lcm(1..25) times
        // the molecules, read in parts per million
        unsigned long long numerator = 0ULL;
        unsigned long long common = 1ULL;
        for (unsigned int place = 1u; place <= RANK_LIST_MAX; place += 1u)
        {
            unsigned long long a = common;
            unsigned long long b = place;
            while (b != 0ULL)
            {
                const unsigned long long r = a % b;
                a = b;
                b = r;
            }
            common = (common / a) * place;
        }
        for (unsigned int place = 1u; place <= RANK_LIST_MAX; place += 1u)
        {
            numerator += rank_counts[place] * (common / place);
        }
        const unsigned long long parts =
            (molecule_count != 0ULL) ? ((numerator * 1000000ULL) / (common * molecule_count)) : 0ULL;
        rank_line_decimal(results, "  MRR@25: ", parts);
        mmgr_line_put(&results->line, " parts per million, floored");
        rank_line_end(results);
        rank_line_decimal(results, "  merged: molecules with a candidate of the graph stage ", graph_listed);
        rank_line_decimal(results, "; candidates the pool refused ", pool_refused);
        rank_line_end(results);
        for (unsigned int order = 0u; order < RANK_MERGES; order += 1u)
        {
            unsigned long long in_list = 0ULL;
            for (unsigned int place = 1u; place <= RANK_LIST_MAX; place += 1u)
            {
                in_list += merge_counts[order][place];
            }
            mmgr_line_put(&results->line, "  merged, ");
            mmgr_line_put(&results->line, s_rank_merge_name[order]);
            rank_line_decimal(results, ": first ", merge_counts[order][1]);
            rank_line_decimal(results, ", in the first 25 ", in_list);
            rank_line_decimal(results, "; MRR@25 ", rank_places_ppm(merge_counts[order], molecule_count));
            mmgr_line_put(&results->line, " ppm");
            rank_line_end(results);
        }
    }
    // The run's cells given back, the newest first. Each text ends where its copy lies among them, and its copy goes
    // back with its end
    void *const score_cells[] = {
        candidate_room,   candidate,       structure_mark,  molecule_written, structure_smiles, chosen_count,
        chosen,           list_winner,     list_group,      list_entry,       list_count,       list_first,
        structure_winner, structure_count, structure_first, group_count_list, group_first_list, molecule_group_first,
        group_entry,      group_structure, structure_group, scores,           score_index};
    rank_cells_given(score_cells, (unsigned int)(EMBED_SIZEOF(score_cells) / EMBED_SIZEOF(score_cells[0])));
    platform_text_ended(&norm_text);
    void *const norm_cells[] = {norm_squares, norm_entry,    norm_count,    norm_first,
                                norm_atoms,   norm_spectrum, norm_of_query, norm_of_reference};
    rank_cells_given(norm_cells, (unsigned int)(EMBED_SIZEOF(norm_cells) / EMBED_SIZEOF(norm_cells[0])));
    platform_text_ended(&weight_text);
    void *const peak_cells[] = {pair_peaks, pair_first, peak_winner, matched_entry, peak_count, peak_first};
    rank_cells_given(peak_cells, (unsigned int)(EMBED_SIZEOF(peak_cells) / EMBED_SIZEOF(peak_cells[0])));
    for (unsigned int list = 5u; list > 0u; list -= 1u)
    {
        platform_text_ended(match_lists[list - 1u]);
    }
    platform_text_ended(&graph_text);
    rank_cell_released(graph_count);
    rank_cell_released(graph_offset);
    platform_text_ended(&inside_text);
    void *const run_cells[] = {query_pair_count,
                               query_pair_first,
                               window_query,
                               window_atoms,
                               ion_records,
                               ion_atoms,
                               inside_count,
                               inside_first,
                               formula_structure,
                               formula_structure_first,
                               formula_text,
                               formula,
                               window_of_text,
                               formula_text_of_structure,
                               formula_of_structure,
                               query_adduct,
                               adduct,
                               molecule_query,
                               molecule_query_first,
                               molecule_name,
                               molecule_of_name,
                               query,
                               structure_reference,
                               structure_reference_first,
                               reference,
                               is_query,
                               mode,
                               intensity_floor,
                               envelope_records};
    rank_cells_given(run_cells, (unsigned int)(EMBED_SIZEOF(run_cells) / EMBED_SIZEOF(run_cells[0])));
    return finished;
}

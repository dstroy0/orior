// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "cycle.h"
#include "../../../../../includes/base/exact_types/integers/exact_integer.h"
#include "embed_types.h"

#include "../../../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"

_Static_assert(ORIOR_EXACT_LIMBS >= 2u, "cycle: a record constant is 64 bits and needs two limbs");

#define CYCLE_CHECK(condition_, evacaddr_, error_, type_)                                                              \
    engine_error_check((condition_), (type_), ENGINE_MODULE_CYCLE, (unsigned int)__LINE__, (const void *)(evacaddr_),  \
                       (error_))

// the owner that the cells of the host route count to
#define CYCLE_PLACE ((unsigned int)platform_place_g_engine_owner)

static int cycle_host_fits(const OriorExactInteger *value, unsigned int limbs)
{
    for (unsigned int at = limbs; at < ORIOR_EXACT_LIMBS; at += 1u)
    {
        if (value->limb[at] != 0u)
        {
            return 0;
        }
    }
    return 1;
}

static void cycle_host_settle(OriorExactInteger *value, embed_i32 sign)
{
    int zero = 1;
    for (unsigned int at = 0u; at < ORIOR_EXACT_LIMBS; at += 1u)
    {
        zero = zero && (value->limb[at] == 0u);
    }
    value->sign = zero ? 0 : sign;
}

static unsigned int cycle_host_limb(const unsigned int *value, unsigned int limbs, unsigned int at)
{
    return (at < limbs) ? value[at] : 0u;
}

static void cycle_host_field(const unsigned int *atom, unsigned int in_limbs, unsigned int offset, unsigned int bits,
                             unsigned int limbs, OriorExactInteger *value)
{
    orior_exact_zero(value);
    for (unsigned int limb = 0u; limb < limbs; limb += 1u)
    {
        const unsigned int bit = offset + (32u * limb);
        const unsigned int word = bit / 32u;
        const unsigned int shift = bit % 32u;
        unsigned int gathered = cycle_host_limb(atom, in_limbs, word) >> shift;
        if (shift != 0u)
        {
            gathered |= cycle_host_limb(atom, in_limbs, word + 1u) << (32u - shift);
        }
        const unsigned int left = bits - (32u * limb);
        value->limb[limb] = (left < 32u) ? (gathered & ((1u << left) - 1u)) : gathered;
    }
    cycle_host_settle(value, 1);
}

static int cycle_host_ladder(const OriorExactInteger *numerator, const OriorExactInteger *denominator,
                             unsigned int *band)
{
    OriorExactInteger magnitude = *numerator;
    magnitude.sign = (numerator->sign != 0) ? 1 : 0;
    unsigned long long lower = 0ULL;
    unsigned long long upper = 1ULL;
    unsigned int counted = 0u;
    int below = 1;
    for (unsigned int rung = 1u; (below != 0) && (rung < ENGINE_GOLDEN_RUNGS); rung += 1u)
    {
        OriorExactInteger step;
        OriorExactInteger reached;
        orior_exact_zero(&step);
        step.limb[0] = (embed_u32)(upper & 0xFFFFFFFFULL);
        step.limb[1] = (embed_u32)(upper >> 32u);
        cycle_host_settle(&step, 1);
        if (orior_exact_multiply(&step, denominator, &reached) != ORIOR_EXACT_OK)
        {
            return 0;
        }
        below = (orior_exact_compare(&reached, &magnitude) <= 0) ? 1 : 0;
        counted += (unsigned int)below;
        const unsigned long long next = lower + upper;
        lower = upper;
        upper = next;
    }
    *band = counted;
    return 1;
}

// limb `at` of the two's complement of an integer, as the cycle_record_complement of the device does it. `carry` starts
// at 1, and the walk takes the limbs from the lowest up
static embed_u32 cycle_host_complement(const OriorExactInteger *value, unsigned int at, unsigned long long *carry)
{
    if (value->sign >= 0)
    {
        return value->limb[at];
    }
    const unsigned long long total = (unsigned long long)(~value->limb[at] & 0xFFFFFFFFu) + *carry;
    *carry = total >> 32u;
    return (embed_u32)(total & 0xFFFFFFFFULL);
}

// the low `limbs` of a two's complement read back as a magnitude, masked to `bits`, and settled with `negative`
static void cycle_host_uncomplement(OriorExactInteger *value, unsigned int limbs, unsigned int bits, int negative)
{
    unsigned long long carry = 1ULL;
    for (unsigned int at = 0u; (negative != 0) && (at < limbs); at += 1u)
    {
        const unsigned long long total = (unsigned long long)(~value->limb[at] & 0xFFFFFFFFu) + carry;
        value->limb[at] = (embed_u32)(total & 0xFFFFFFFFULL);
        carry = total >> 32u;
    }
    const unsigned int top_bits = bits - (32u * (limbs - 1u));
    value->limb[limbs - 1u] &= (top_bits < 32u) ? ((1u << top_bits) - 1u) : 0xFFFFFFFFu;
    cycle_host_settle(value, (negative != 0) ? -1 : 1);
}

// the xor or the and over the limbs of the step, as the cycle_record_bitwise of the device. Its sign is that of the
// operands: the xor is negative where exactly one is, and the and where both are
static void cycle_host_bitwise(const DeviceRecordStep *step, const OriorExactInteger *left,
                               const OriorExactInteger *right, OriorExactInteger *value)
{
    OriorExactInteger result;
    orior_exact_zero(&result);
    unsigned long long left_carry = 1ULL;
    unsigned long long right_carry = 1ULL;
    for (unsigned int at = 0u; at < step->limbs; at += 1u)
    {
        const embed_u32 one = cycle_host_complement(left, at, &left_carry);
        const embed_u32 other = cycle_host_complement(right, at, &right_carry);
        result.limb[at] = (step->operation == ENGINE_RECORD_XOR) ? (one ^ other) : (one & other);
    }
    const int left_negative = (left->sign < 0) ? 1 : 0;
    const int right_negative = (right->sign < 0) ? 1 : 0;
    const int negative =
        (step->operation == ENGINE_RECORD_XOR) ? (left_negative ^ right_negative) : (left_negative & right_negative);
    cycle_host_uncomplement(&result, step->limbs, 32u * step->limbs, negative);
    *value = result;
}

// the two's complement wrap to the step's wrap_bits, as the device's cycle_record_wrap
static void cycle_host_wrap(const DeviceRecordStep *step, const OriorExactInteger *source, OriorExactInteger *value)
{
    if (step->wrap_bits > (32u * step->limbs))
    {
        *value = *source;
        return;
    }
    OriorExactInteger result;
    orior_exact_zero(&result);
    unsigned long long carry = 1ULL;
    for (unsigned int at = 0u; at < step->limbs; at += 1u)
    {
        result.limb[at] = cycle_host_complement(source, at, &carry);
    }
    const unsigned int top_bits = step->wrap_bits - (32u * (step->limbs - 1u));
    result.limb[step->limbs - 1u] &= (top_bits < 32u) ? ((1u << top_bits) - 1u) : 0xFFFFFFFFu;
    const unsigned int top = step->wrap_bits - 1u;
    const int negative = (((result.limb[top / 32u] >> (top % 32u)) & 1u) != 0u) ? 1 : 0;
    cycle_host_uncomplement(&result, step->limbs, step->wrap_bits, negative);
    *value = result;
}

static void cycle_host_put(unsigned int *record, unsigned int offset, unsigned int bits, const OriorExactInteger *value)
{
    unsigned int carry = 1u;
    for (unsigned int bit = 0u; bit < bits; bit += 1u)
    {
        const unsigned int bit_value =
            (bit < (32u * ORIOR_EXACT_LIMBS)) ? ((value->limb[bit / 32u] >> (bit % 32u)) & 1u) : 0u;
        unsigned int written = bit_value;
        if (value->sign < 0)
        {
            const unsigned int flipped = (bit_value ^ 1u) + carry;
            written = flipped & 1u;
            carry = flipped >> 1u;
        }
        const unsigned int to = offset + bit;
        record[to / 32u] |= written << (to % 32u);
    }
}

static int cycle_host_step(const DeviceRecordStep *step, const unsigned int *atom, unsigned int in_limbs,
                           const OriorExactInteger *file, const unsigned int *tables, unsigned long long lane,
                           OriorExactInteger *value)
{
    if (step->operation == ENGINE_RECORD_LANE)
    {
        orior_exact_zero(value);
        value->limb[0] = (embed_u32)(lane & 0xFFFFFFFFULL);
        value->limb[1] = (embed_u32)(lane >> 32u);
        cycle_host_settle(value, 1);
        return 1;
    }
    if (step->operation == ENGINE_RECORD_FIELD)
    {
        cycle_host_field(atom, in_limbs, step->left, step->right, step->limbs, value);
        return 1;
    }
    if (step->operation == ENGINE_RECORD_FIELD_SIGNED)
    {
        cycle_host_field(atom, in_limbs, step->left, step->right, step->limbs, value);
        const unsigned int top = step->right - 1u;
        const int negative = (((value->limb[top / 32u] >> (top % 32u)) & 1u) != 0u) ? 1 : 0;
        unsigned long long carry = 1ULL;
        for (unsigned int at = 0u; (negative != 0) && (at < step->limbs); at += 1u)
        {
            const unsigned long long total = (unsigned long long)(~value->limb[at] & 0xFFFFFFFFu) + carry;
            value->limb[at] = (embed_u32)(total & 0xFFFFFFFFULL);
            carry = total >> 32u;
        }
        const unsigned int left = step->right - (32u * (step->limbs - 1u));
        value->limb[step->limbs - 1u] &= (left < 32u) ? ((1u << left) - 1u) : 0xFFFFFFFFu;
        cycle_host_settle(value, (negative != 0) ? -1 : 1);
        return 1;
    }
    if (step->operation == ENGINE_RECORD_CONSTANT)
    {
        orior_exact_zero(value);
        value->limb[0] = step->left;
        value->limb[1] = (step->limbs > 1u) ? step->right : 0u;
        cycle_host_settle(value, 1);
        return 1;
    }
    if (step->operation == ENGINE_RECORD_TABLE)
    {
        const OriorExactInteger *const source = &file[step->left];
        const unsigned int index =
            (step->index_bits >= 32u) ? source->limb[0] : (source->limb[0] & ((1u << step->index_bits) - 1u));
        orior_exact_zero(value);
        const unsigned int *const entry = &tables[step->table_offset + (index * step->limbs)];
        for (unsigned int limb = 0u; limb < step->limbs; limb += 1u)
        {
            value->limb[limb] = entry[limb];
        }
        cycle_host_settle(value, 1);
        return 1;
    }
    const OriorExactInteger *const left = &file[step->left];
    const OriorExactInteger *const right = &file[step->right];
    if (step->operation == ENGINE_RECORD_PRODUCT)
    {
        return orior_exact_multiply(left, right, value) == ORIOR_EXACT_OK;
    }
    if (step->operation == ENGINE_RECORD_SUM)
    {
        return orior_exact_add(left, right, value) == ORIOR_EXACT_OK;
    }
    if (step->operation == ENGINE_RECORD_DIFFERENCE)
    {
        return orior_exact_subtract(left, right, value) == ORIOR_EXACT_OK;
    }
    if (step->operation == ENGINE_RECORD_ABSOLUTE)
    {
        *value = *left;
        value->sign = (left->sign != 0) ? 1 : 0;
        return 1;
    }
    if (step->operation == ENGINE_RECORD_COMPARE)
    {
        const int order = orior_exact_compare(left, right);
        orior_exact_zero(value);
        value->limb[0] = (order != 0) ? 1u : 0u;
        value->sign = order;
        return 1;
    }
    if (step->operation == ENGINE_RECORD_QUOTIENT)
    {
        OriorExactInteger rest;
        return orior_exact_divide(left, right, value, &rest) == ORIOR_EXACT_OK;
    }
    if (step->operation == ENGINE_RECORD_REMAINDER)
    {
        OriorExactInteger integer_part;
        return orior_exact_divide(left, right, &integer_part, value) == ORIOR_EXACT_OK;
    }
    if (step->operation == ENGINE_RECORD_GCD)
    {
        return orior_exact_gcd(left, right, value) == ORIOR_EXACT_OK;
    }
    if (step->operation == ENGINE_RECORD_EXACT_QUOTIENT)
    {
        return orior_exact_divide_exact(left, right, value) == ORIOR_EXACT_OK;
    }
    if ((step->operation == ENGINE_RECORD_XOR) || (step->operation == ENGINE_RECORD_AND))
    {
        cycle_host_bitwise(step, left, right, value);
        return 1;
    }
    if (step->operation == ENGINE_RECORD_WRAP)
    {
        cycle_host_wrap(step, left, value);
        return 1;
    }
    if ((step->operation == ENGINE_RECORD_LADDER) && (right->sign > 0))
    {
        unsigned int band = 0u;
        if (cycle_host_ladder(left, right, &band) == 0)
        {
            return 0;
        }
        orior_exact_zero(value);
        value->limb[0] = band;
        cycle_host_settle(value, left->sign);
        return 1;
    }
    return 0;
}

long cycle_record_run_host(const CycleRecordHostRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return CYCLE_ERROR;
    }
    EngineError *const error = request->error;
    const EngineRecordLayout *const layout = request->layout;
    if (!CYCLE_CHECK((layout != EMBED_NULL) && (request->out != EMBED_NULL), request, error, ENGINE_ERROR_REQUEST) ||
        !CYCLE_CHECK((layout->steps != 0u) && (layout->out_limbs != 0u) && (layout->members != 0u) &&
                         (layout->members <= ENGINE_RECORD_MEMBERS_MAX),
                     layout, error, ENGINE_ERROR_REQUEST))
    {
        return CYCLE_ERROR;
    }
    for (unsigned int member = 0u; member < layout->members; member += 1u)
    {
        // with no index, lane i reads record i of a member, or its one record where it has one
        if (!CYCLE_CHECK((request->in[member] != EMBED_NULL) && (request->bodies[member] != 0ULL) &&
                             ((request->index != EMBED_NULL) ||
                              (request->first + request->count <= request->bodies[member]) ||
                              (request->bodies[member] == 1ULL)),
                         &request->in[member], error, ENGINE_ERROR_REQUEST))
        {
            return CYCLE_ERROR;
        }
    }
    for (unsigned int at = 0u; at < layout->steps; at += 1u)
    {
        // the exact integer of the host cannot hold a step wider than it. A step of no limbs has no top limb to mask.
        // The run refuses it, as it refuses no steps or no out limbs
        if (!CYCLE_CHECK((layout->step_table[at].limbs != 0u) && (layout->step_table[at].limbs <= ORIOR_EXACT_LIMBS),
                         &layout->step_table[at], error, ENGINE_ERROR_REQUEST))
        {
            return CYCLE_ERROR;
        }
    }
    // the register file of the run, ephemeral work that goes back before the run returns
    OriorExactInteger *const file = (OriorExactInteger *)platform_cell_taken(
        (unsigned long long)layout->steps * EMBED_SIZEOF(OriorExactInteger), CYCLE_PLACE, PLATFORM_TIER_TEMPORARY);
    if (!CYCLE_CHECK(file != EMBED_NULL, layout, error, ENGINE_ERROR_RESOURCE))
    {
        return CYCLE_ERROR;
    }
    int ok = 1;
    for (unsigned long long written = 0ULL; ok && (written < request->count); written += 1ULL)
    {
        const unsigned long long lane = request->first + written;
        const unsigned int *atom[ENGINE_RECORD_MEMBERS_MAX];
        for (unsigned int member = 0u; member < layout->members; member += 1u)
        {
            const unsigned long long body = (request->index != EMBED_NULL)
                                                ? (unsigned long long)request->index[(lane * layout->members) + member]
                                                : ((request->bodies[member] == 1ULL) ? 0ULL : lane);
            // a lane whose index names a record past its member errors on the run, as the device's errored count does
            ok = ok &&
                 CYCLE_CHECK(body < request->bodies[member], &request->bodies[member], error, ENGINE_ERROR_REQUEST);
            atom[member] = &request->in[member][(ok ? body : 0ULL) * layout->in_limbs[member]];
        }
        unsigned int *const record = &request->out[written * layout->out_limbs];
        memor.set(&(MemoriaCfg){
            .dst = record, .bytes = (embed_word)layout->out_limbs * EMBED_SIZEOF(unsigned int), .val = 0u});
        for (unsigned int at = 0u; ok && (at < layout->steps); at += 1u)
        {
            const DeviceRecordStep *const step = &layout->step_table[at];
            // an errored lane (a zero divisor, an inexact quotient) errors on the run, as the device's errored count
            // does
            ok = CYCLE_CHECK(cycle_host_step(step, atom[step->member], layout->in_limbs[step->member], file,
                                             layout->table_values, lane, &file[at]),
                             step, error, ENGINE_ERROR_REQUEST) &&
                 CYCLE_CHECK(cycle_host_fits(&file[at], step->limbs), step, error, ENGINE_ERROR_REQUEST);
            if (ok && (step->out_bits != 0u))
            {
                cycle_host_put(record, step->out_offset, step->out_bits, &file[at]);
            }
        }
    }
    platform_cell_released(file, CYCLE_PLACE);
    return ok ? (long)request->count : CYCLE_ERROR;
}

// 1 where a record's `bits` bits at `offset` are not all zero, as the device's cycle_latch_valid
static int cycle_host_latch_valid(const unsigned int *record, unsigned int offset, unsigned int bits)
{
    unsigned int set_bits = 0u;
    for (unsigned int bit = offset; bit < (offset + bits);)
    {
        const unsigned int shift = bit % 32u;
        const unsigned int left = offset + bits - bit;
        const unsigned int taken = (left < (32u - shift)) ? left : (32u - shift);
        const unsigned int mask = (taken == 32u) ? 0xFFFFFFFFu : (((1u << taken) - 1u) << shift);
        set_bits |= record[bit / 32u] & mask;
        bit += taken;
    }
    return (set_bits != 0u) ? 1 : 0;
}

long cycle_record_latch_host(const CycleRecordLatchRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return CYCLE_ERROR;
    }
    EngineError *const error = request->error;
    if (!CYCLE_CHECK((request->records != EMBED_NULL) && (request->first != EMBED_NULL) && (request->count != 0ULL) &&
                         (request->out_limbs != 0u) && (request->bits != 0u) &&
                         (((unsigned long long)request->offset + request->bits) <=
                          (32ULL * (unsigned long long)request->out_limbs)),
                     request, error, ENGINE_ERROR_REQUEST))
    {
        return CYCLE_ERROR;
    }
    unsigned long long first = CYCLE_LATCH_NONE;
    for (unsigned long long lane = 0ULL; (first == CYCLE_LATCH_NONE) && (lane < request->count); lane += 1ULL)
    {
        const unsigned int *const record = &request->records[lane * request->out_limbs];
        first = cycle_host_latch_valid(record, request->offset, request->bits) ? lane : CYCLE_LATCH_NONE;
    }
    *request->first = first;
    return (long)request->count;
}

// the bits a count needs: 0 for 0
static unsigned int cycle_host_bit_length(unsigned long long value)
{
    unsigned int length = 0u;
    while (value != 0ULL)
    {
        length += 1u;
        value >>= 1u;
    }
    return length;
}

// 1 where a sum request is whole. It names records and sums, and a whole number of runs of at max 2^32 records. The
// field lies inside its record, and the sums are wide enough for the field and the count of the run beside it. Both
// routes call this
int cycle_record_sum_valid(const CycleRecordSumRequest *request)
{
    return (request->records != EMBED_NULL) && (request->sums != EMBED_NULL) && (request->count != 0ULL) &&
           (request->group != 0ULL) && (request->group <= (1ULL << 32u)) &&
           ((request->count % request->group) == 0ULL) && (request->out_limbs != 0u) && (request->bits != 0u) &&
           (((unsigned long long)request->offset + request->bits) <=
            (32ULL * (unsigned long long)request->out_limbs)) &&
           ((32ULL * (unsigned long long)request->sum_limbs) >=
            ((unsigned long long)request->bits + cycle_host_bit_length(request->group)));
}

// a record's field at `offset`, `bits` wide, as two's complement sign-extended into `limbs` limbs
static void cycle_host_sum_field(const unsigned int *record, unsigned int offset, unsigned int bits,
                                 unsigned int *value, unsigned int limbs)
{
    memor.set(&(MemoriaCfg){.dst = value, .bytes = limbs * EMBED_SIZEOF(unsigned int), .val = 0u});
    for (unsigned int bit = 0u; bit < bits; bit += 1u)
    {
        const unsigned int from = offset + bit;
        value[bit / 32u] |= ((record[from / 32u] >> (from % 32u)) & 1u) << (bit % 32u);
    }
    const unsigned int top = offset + bits - 1u;
    const unsigned int negative = (record[top / 32u] >> (top % 32u)) & 1u;
    for (unsigned int bit = bits; (negative != 0u) && (bit < (32u * limbs)); bit += 1u)
    {
        value[bit / 32u] |= 1u << (bit % 32u);
    }
}

long cycle_record_sum_host(const CycleRecordSumRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return CYCLE_ERROR;
    }
    EngineError *const error = request->error;
    if (!CYCLE_CHECK(cycle_record_sum_valid(request), request, error, ENGINE_ERROR_REQUEST))
    {
        return CYCLE_ERROR;
    }
    const unsigned int limbs = request->sum_limbs;
    unsigned int *const value = (unsigned int *)platform_cell_taken(
        (unsigned long long)limbs * EMBED_SIZEOF(unsigned int), CYCLE_PLACE, PLATFORM_TIER_TEMPORARY);
    if (!CYCLE_CHECK(value != EMBED_NULL, request, error, ENGINE_ERROR_RESOURCE))
    {
        return CYCLE_ERROR;
    }
    const unsigned long long runs = request->count / request->group;
    for (unsigned long long run = 0ULL; run < runs; run += 1ULL)
    {
        unsigned int *const sum = &request->sums[run * limbs];
        memor.set(&(MemoriaCfg){.dst = sum, .bytes = limbs * EMBED_SIZEOF(unsigned int), .val = 0u});
        for (unsigned long long lane = run * request->group; lane < ((run + 1ULL) * request->group); lane += 1ULL)
        {
            cycle_host_sum_field(&request->records[lane * request->out_limbs], request->offset, request->bits, value,
                                 limbs);
            unsigned long long carry = 0ULL;
            for (unsigned int limb = 0u; limb < limbs; limb += 1u)
            {
                carry += (unsigned long long)sum[limb] + value[limb];
                sum[limb] = (unsigned int)carry;
                carry >>= 32u;
            }
        }
    }
    platform_cell_released(value, CYCLE_PLACE);
    return (long)request->count;
}

// 1 where a sort request is whole. It names records and an order, a whole number of runs, and at max 2^32 records, and
// so every lane is a 32-bit index. The field lies inside its record. Both routes call this
int cycle_record_sort_valid(const CycleRecordSortRequest *request)
{
    return (request->records != EMBED_NULL) && (request->order != EMBED_NULL) && (request->count != 0ULL) &&
           (request->count <= (1ULL << 32u)) && (request->group != 0ULL) &&
           ((request->count % request->group) == 0ULL) && (request->out_limbs != 0u) && (request->bits != 0u) &&
           (((unsigned long long)request->offset + request->bits) <= (32ULL * (unsigned long long)request->out_limbs));
}

// the order of two records' fields read as magnitudes, limb by limb from the top: -1, 0 or 1
static int cycle_host_sort_order(const CycleRecordSortRequest *request, unsigned int one, unsigned int other)
{
    const unsigned int limbs = (request->bits + 31u) / 32u;
    const unsigned int *const first = &request->records[(unsigned long long)one * request->out_limbs];
    const unsigned int *const second = &request->records[(unsigned long long)other * request->out_limbs];
    for (unsigned int limb = limbs; limb > 0u; limb -= 1u)
    {
        unsigned int left = 0u;
        unsigned int right = 0u;
        for (unsigned int bit = 32u * (limb - 1u); (bit < (32u * limb)) && (bit < request->bits); bit += 1u)
        {
            const unsigned int from = request->offset + bit;
            left |= ((first[from / 32u] >> (from % 32u)) & 1u) << (bit % 32u);
            right |= ((second[from / 32u] >> (from % 32u)) & 1u) << (bit % 32u);
        }
        if (left != right)
        {
            return (left > right) ? 1 : -1;
        }
    }
    return 0;
}

long cycle_record_sort_host(const CycleRecordSortRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return CYCLE_ERROR;
    }
    EngineError *const error = request->error;
    if (!CYCLE_CHECK(cycle_record_sort_valid(request), request, error, ENGINE_ERROR_REQUEST))
    {
        return CYCLE_ERROR;
    }
    // a run of at max 2^32 records goes into host memory, its count below MMGR_WORD_MAX
    unsigned int *const spare = (unsigned int *)platform_cell_taken(request->group * EMBED_SIZEOF(unsigned int),
                                                                    CYCLE_PLACE, PLATFORM_TIER_TEMPORARY);
    if (!CYCLE_CHECK(spare != EMBED_NULL, request, error, ENGINE_ERROR_RESOURCE))
    {
        return CYCLE_ERROR;
    }
    const unsigned long long runs = request->count / request->group;
    const unsigned long long group = request->group;
    for (unsigned long long run = 0ULL; run < runs; run += 1ULL)
    {
        unsigned int *const order = &request->order[run * group];
        for (unsigned long long at = 0ULL; at < group; at += 1ULL)
        {
            // every lane is below 2^32
            order[at] = (unsigned int)((run * group) + at);
        }
        // bottom-up merges of widening spans; a record from the left span goes first unless the right one's field is
        // less. Equal fields preserve their lanes' order
        for (unsigned long long span = 1ULL; span < group; span *= 2ULL)
        {
            for (unsigned long long start = 0ULL; start < group; start += 2ULL * span)
            {
                const unsigned long long middle = ((start + span) < group) ? (start + span) : group;
                const unsigned long long end = ((start + (2ULL * span)) < group) ? (start + (2ULL * span)) : group;
                unsigned long long left = start;
                unsigned long long right = middle;
                for (unsigned long long out = start; out < end; out += 1ULL)
                {
                    const int take_right =
                        (left >= middle) ||
                        ((right < end) && (cycle_host_sort_order(request, order[right], order[left]) < 0));
                    spare[out] = take_right ? order[right++] : order[left++];
                }
            }
            memor.cpy(
                &(MemoriaCfg){.dst = order, .src = spare, .bytes = (embed_word)group * EMBED_SIZEOF(unsigned int)});
        }
    }
    platform_cell_released(spare, CYCLE_PLACE);
    return (long)request->count;
}

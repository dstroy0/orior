
// exact_integer_limbs.c: limb arithmetic, products, Karatsuba and the Fermat ring
#include "embed_types.h"
#include "exact_integer_internal.h"

embed_u32 limbs_add(embed_u32 *result, const embed_u32 *left, const embed_u32 *right, size_t count)
{
    embed_u64 carry = 0u;
    for (size_t at = 0u; at < count; at++)
    {
        const embed_u64 total = (embed_u64)left[at] + (embed_u64)right[at] + carry;
        result[at] = (embed_u32)(total & LIMB_MASK);
        carry = total >> LIMB_BITS;
    }
    // the carry out of the top limb is 0 or 1
    return (embed_u32)carry;
}

embed_u32 limbs_subtract(embed_u32 *result, const embed_u32 *left, const embed_u32 *right, size_t count)
{
    embed_u64 borrow = 0u;
    for (size_t at = 0u; at < count; at++)
    {
        const embed_u64 total = LIMB_BASE + (embed_u64)left[at] - (embed_u64)right[at] - borrow;
        result[at] = (embed_u32)(total & LIMB_MASK);
        borrow = (total < LIMB_BASE) ? 1u : 0u;
    }
    // the borrow out of the top limb is 0 or 1
    return (embed_u32)borrow;
}

// value += added, the carry run up through the rest of value; returns the carry out of value's top
embed_u32 limbs_accumulate(embed_u32 *value, size_t count, const embed_u32 *added, size_t added_count)
{
    embed_u64 carry = 0u;
    size_t at = 0u;
    for (; at < added_count; at++)
    {
        const embed_u64 total = (embed_u64)value[at] + (embed_u64)added[at] + carry;
        value[at] = (embed_u32)(total & LIMB_MASK);
        carry = total >> LIMB_BITS;
    }
    for (; (at < count) && (carry != 0u); at++)
    {
        const embed_u64 total = (embed_u64)value[at] + carry;
        value[at] = (embed_u32)(total & LIMB_MASK);
        carry = total >> LIMB_BITS;
    }
    // the carry out of the top limb is 0 or 1
    return (embed_u32)carry;
}

// value -= taken, the borrow run up through the rest of value; returns the borrow out of value's top
embed_u32 limbs_deduct(embed_u32 *value, size_t count, const embed_u32 *taken, size_t taken_count)
{
    embed_u64 borrow = 0u;
    size_t at = 0u;
    for (; at < taken_count; at++)
    {
        const embed_u64 total = LIMB_BASE + (embed_u64)value[at] - (embed_u64)taken[at] - borrow;
        value[at] = (embed_u32)(total & LIMB_MASK);
        borrow = (total < LIMB_BASE) ? 1u : 0u;
    }
    for (; (at < count) && (borrow != 0u); at++)
    {
        const embed_u64 total = LIMB_BASE + (embed_u64)value[at] - borrow;
        value[at] = (embed_u32)(total & LIMB_MASK);
        borrow = (total < LIMB_BASE) ? 1u : 0u;
    }
    // the borrow out of the top limb is 0 or 1
    return (embed_u32)borrow;
}

void limbs_long_product(embed_u32 *result, const embed_u32 *left, size_t left_count, const embed_u32 *right,
                        size_t right_count)
{
    memor.set(&(MemoriaCfg){.dst = result, .bytes = (left_count + right_count) * sizeof(result[0]), .val = 0u});
    for (size_t low = 0u; low < left_count; low++)
    {
        if (left[low] == 0u)
        {
            continue;
        }
        embed_u64 carry = 0u;
        for (size_t high = 0u; high < right_count; high++)
        {
            const embed_u64 total =
                ((embed_u64)left[low] * (embed_u64)right[high]) + (embed_u64)result[low + high] + carry;
            result[low + high] = (embed_u32)(total & LIMB_MASK);
            carry = total >> LIMB_BITS;
        }
        // The carry of the row lands on the limb just above it, which no earlier row reached.
        // Row low - 1 wrote up to index low - 1 + right_count and no further. The largest total above is
        // (2^32 - 1)^2 + 2 * (2^32 - 1), exactly 2^64 - 1, and its high half fits one limb.
        result[low + right_count] = (embed_u32)carry;
    }
}

// Karatsuba on two equal lengths. Let a = a1 B + a0 and b = b1 B + b0. The three products a0 b0, a1 b1 and
// (a0 + a1)(b0 + b1) give the middle term as the third less the first two
static int limbs_karatsuba(embed_u32 *result, const embed_u32 *left, const embed_u32 *right, size_t count)
{
    const size_t low = count / 2u;
    const size_t high = count - low;
    if ((limbs_product(result, left, low, right, low) == 0) ||
        (limbs_product(&result[2u * low], &left[low], high, &right[low], high) == 0))
    {
        return 0;
    }
    embed_u32 *const work = exact_work_taken(4u * (high + 1u), 0);
    if (work == NULL)
    {
        return 0;
    }
    embed_u32 *const left_sum = work;
    embed_u32 *const right_sum = &work[high + 1u];
    embed_u32 *const middle = &work[2u * (high + 1u)];
    memor.cpy(&(MemoriaCfg){.dst = left_sum, .src = &left[low], .bytes = high * sizeof(embed_u32)});
    memor.cpy(&(MemoriaCfg){.dst = right_sum, .src = &right[low], .bytes = high * sizeof(embed_u32)});
    left_sum[high] = limbs_accumulate(left_sum, high, left, low);
    right_sum[high] = limbs_accumulate(right_sum, high, right, low);
    if (limbs_product(middle, left_sum, high + 1u, right_sum, high + 1u) == 0)
    {
        exact_work_released(work);
        return 0;
    }
    (void)limbs_deduct(middle, 2u * (high + 1u), result, 2u * low);
    (void)limbs_deduct(middle, 2u * (high + 1u), &result[2u * low], 2u * high);
    // a0 b1 + a1 b0 sits inside the product's limbs above low; the middle's limbs past them are zero
    const size_t remaining = (2u * count) - low;
    const size_t middle_count = (2u * (high + 1u) < remaining) ? (2u * (high + 1u)) : remaining;
    (void)limbs_accumulate(&result[low], remaining, middle, middle_count);
    exact_work_released(work);
    return 1;
}

// result[0, left_count + right_count) = left . right by the rung that fits. That is long multiplication below the
// Karatsuba width, Karatsuba on equal lengths, and slices of the longer operand else. 0 when the allocation of the
// workspace fails
int limbs_product(embed_u32 *result, const embed_u32 *left, size_t left_count, const embed_u32 *right,
                  size_t right_count)
{
    if (left_count < right_count)
    {
        const embed_u32 *const swap = left;
        left = right;
        right = swap;
        const size_t count_swap = left_count;
        left_count = right_count;
        right_count = count_swap;
    }
    if (right_count < (size_t)ORIOR_EXACT_KARATSUBA_LIMBS)
    {
        limbs_long_product(result, left, left_count, right, right_count);
        return 1;
    }
    if (left_count == right_count)
    {
        return limbs_karatsuba(result, left, right, left_count);
    }
    embed_u32 *const slice = exact_work_taken(2u * right_count, 0);
    if (slice == NULL)
    {
        return 0;
    }
    memor.set(&(MemoriaCfg){.dst = result, .bytes = (left_count + right_count) * sizeof(embed_u32), .val = 0u});
    for (size_t start = 0u; start < left_count; start += right_count)
    {
        const size_t piece = ((left_count - start) < right_count) ? (left_count - start) : right_count;
        if (limbs_product(slice, &left[start], piece, right, right_count) == 0)
        {
            exact_work_released(slice);
            return 0;
        }
        (void)limbs_accumulate(&result[start], (left_count + right_count) - start, slice, piece + right_count);
    }
    exact_work_released(slice);
    return 1;
}

unsigned int bits_ceiling_log(size_t value)
{
    unsigned int power = 0u;
    while (((size_t)1u << power) < value)
    {
        power++;
    }
    return power;
}

// the top word folded back: 2^n = -1
static void fermat_settle(embed_u32 *value, size_t limbs)
{
    const embed_u32 top = value[limbs];
    value[limbs] = 0u;
    embed_u64 borrow = top;
    for (size_t at = 0u; (at < limbs) && (borrow != 0u); at++)
    {
        const embed_u64 total = LIMB_BASE + (embed_u64)value[at] - borrow;
        value[at] = (embed_u32)(total & LIMB_MASK);
        borrow = (total < LIMB_BASE) ? 1u : 0u;
    }
    if (borrow != 0u)
    {
        // below zero by less than 2^n. An add of 2^n + 1 adds one to the wrapped words, and the carry out gives 2^n
        embed_u32 one = 1u;
        value[limbs] = limbs_accumulate(value, limbs, &one, 1u);
    }
}

void fermat_add(embed_u32 *result, const embed_u32 *left, const embed_u32 *right, size_t limbs)
{
    (void)limbs_add(result, left, right, limbs + 1u);
    fermat_settle(result, limbs);
}

// a wrapped difference comes back with an add of 2^n + 1, because the wrap of the words cancels
static void fermat_mend(embed_u32 *value, size_t limbs)
{
    embed_u32 one = 1u;
    (void)limbs_accumulate(value, limbs + 1u, &one, 1u);
    value[limbs] += 1u;
}

void fermat_subtract(embed_u32 *result, const embed_u32 *left, const embed_u32 *right, size_t limbs)
{
    if (limbs_subtract(result, left, right, limbs + 1u) != 0u)
    {
        fermat_mend(result, limbs);
    }
}

void fermat_negate(embed_u32 *value, size_t limbs)
{
    embed_u64 borrow = 0u;
    for (size_t at = 0u; at <= limbs; at++)
    {
        const embed_u64 total = LIMB_BASE - (embed_u64)value[at] - borrow;
        value[at] = (embed_u32)(total & LIMB_MASK);
        borrow = (total < LIMB_BASE) ? 1u : 0u;
    }
    if (borrow != 0u)
    {
        fermat_mend(value, limbs);
    }
}

// result = value . 2^shift modulo 2^n + 1, by a shift and a fold; scratch contains 2 limbs + 2 words
void fermat_shift(embed_u32 *result, const embed_u32 *value, size_t shift, size_t limbs, embed_u32 *scratch)
{
    const size_t bits = limbs * LIMB_BITS;
    shift %= 2u * bits;
    const int negated = (shift >= bits);
    shift = negated ? (shift - bits) : shift;
    const size_t limb_shift = shift / LIMB_BITS;
    const unsigned int part = (unsigned int)(shift % LIMB_BITS);
    memor.set(&(MemoriaCfg){.dst = scratch, .bytes = ((2u * limbs) + 2u) * sizeof(embed_u32), .val = 0u});
    for (size_t at = 0u; at <= limbs; at++)
    {
        scratch[at + limb_shift] |= value[at] << part;
        if (part != 0u)
        {
            scratch[at + limb_shift + 1u] |= value[at] >> (LIMB_BITS - part);
        }
    }
    // value . 2^shift < 2^(2n). The part above n is below 2^n and its top word is zero
    memor.cpy(&(MemoriaCfg){.dst = result, .src = scratch, .bytes = limbs * sizeof(embed_u32)});
    result[limbs] = 0u;
    fermat_subtract(result, result, &scratch[limbs], limbs);
    if (negated)
    {
        fermat_negate(result, limbs);
    }
}

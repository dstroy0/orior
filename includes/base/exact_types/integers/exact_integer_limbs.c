
// exact_integer_limbs.c: limb arithmetic, products, Karatsuba and the Fermat ring
#include "embed_types.h"
#include "exact_integer_internal.h"

embed_u32 limbs_add(embed_u32 *result, const embed_u32 *left, const embed_u32 *right, embed_word count)
{
    embed_u64 carry = 0u;
    for (embed_word at = 0u; at < count; at++)
    {
        const embed_u64 total = (embed_u64)left[at] + (embed_u64)right[at] + carry;
        result[at] = (embed_u32)(total & LIMB_MASK);
        carry = total >> LIMB_BITS;
    }
    // the carry out of the top limb is 0 or 1
    return (embed_u32)carry;
}

embed_u32 limbs_subtract(embed_u32 *result, const embed_u32 *left, const embed_u32 *right, embed_word count)
{
    embed_u64 borrow = 0u;
    for (embed_word at = 0u; at < count; at++)
    {
        const embed_u64 total = LIMB_BASE + (embed_u64)left[at] - (embed_u64)right[at] - borrow;
        result[at] = (embed_u32)(total & LIMB_MASK);
        borrow = (total < LIMB_BASE) ? 1u : 0u;
    }
    // the borrow out of the top limb is 0 or 1
    return (embed_u32)borrow;
}

// value += added, the carry run up through the rest of value; returns the carry out of value's top
embed_u32 limbs_accumulate(embed_u32 *value, embed_word count, const embed_u32 *added, embed_word added_count)
{
    embed_u64 carry = 0u;
    embed_word at = 0u;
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
embed_u32 limbs_deduct(embed_u32 *value, embed_word count, const embed_u32 *taken, embed_word taken_count)
{
    embed_u64 borrow = 0u;
    embed_word at = 0u;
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

// result[0, left_count + right_count) = left . right, a column at a time. Column k sums each left[i] right[k - i] into
// an accumulator of two words, `low` and `high`, the value high 2^64 + low. Each product is at most 2^64 - 2^33 + 1,
// and a column holds at most the shorter count of them. Thus `high` counts at most that many carries out of `low`, and
// the accumulator holds the column's exact sum. After each column the low limb goes out and the rest carries into the
// next. The sum is the same integer as row by row, and the loop writes each limb of the result once
void limbs_long_product(embed_u32 *result, const embed_u32 *left, embed_word left_count, const embed_u32 *right,
                        embed_word right_count)
{
    const embed_word columns = left_count + right_count;
    if ((left_count == 0u) || (right_count == 0u))
    {
        memor.set(&(MemoriaCfg){.dst = result, .bytes = columns * EMBED_SIZEOF(result[0]), .val = 0u});
        return;
    }
    embed_u64 low = 0u;
    embed_u64 high = 0u;
    // the top column, left_count + right_count - 1, holds no product: only the carry of the columns below it
    for (embed_word column = 0u; (column + 1u) < columns; column++)
    {
        const embed_word first = (column < right_count) ? 0u : (column - right_count + 1u);
        const embed_word last = (column < left_count) ? column : (left_count - 1u);
        for (embed_word at = first; at <= last; at++)
        {
            const embed_u64 product = (embed_u64)left[at] * (embed_u64)right[column - at];
            low += product;
            high += (low < product) ? 1u : 0u;
        }
        result[column] = (embed_u32)(low & LIMB_MASK);
        low = (low >> LIMB_BITS) | ((high & LIMB_MASK) << LIMB_BITS);
        high >>= LIMB_BITS;
    }
    // the product is under 2^(32 columns), and what carries into the top column fits one limb
    result[columns - 1u] = (embed_u32)(low & LIMB_MASK);
}

// The limbs of workspace that the product of these lengths carves, by the same steps as limbs_product_in. Karatsuba
// takes 4 (high + 1) for its sums and middle, and its three products run after it one at a time. A product by slices
// takes 2 right_count for a slice, and its pieces run after it one at a time
static embed_word limbs_product_work(embed_word left_count, embed_word right_count)
{
    if (left_count < right_count)
    {
        const embed_word swap = left_count;
        left_count = right_count;
        right_count = swap;
    }
    if (right_count < (embed_word)ORIOR_EXACT_KARATSUBA_LIMBS)
    {
        return 0u;
    }
    if (left_count == right_count)
    {
        const embed_word low = left_count / 2u;
        const embed_word high = left_count - low;
        const embed_word halves = limbs_product_work(low, low);
        const embed_word highs = limbs_product_work(high, high);
        const embed_word middles = limbs_product_work(high + 1u, high + 1u);
        const embed_word most =
            (halves > highs) ? ((halves > middles) ? halves : middles) : ((highs > middles) ? highs : middles);
        return (4u * (high + 1u)) + most;
    }
    const embed_word remainder = left_count % right_count;
    const embed_word whole = limbs_product_work(right_count, right_count);
    const embed_word last = (remainder == 0u) ? 0u : limbs_product_work(remainder, right_count);
    return (2u * right_count) + ((whole > last) ? whole : last);
}

static void limbs_product_in(embed_u32 *result, const embed_u32 *left, embed_word left_count, const embed_u32 *right,
                             embed_word right_count, embed_u32 *work);

// Karatsuba on two equal lengths. Let a = a1 B + a0 and b = b1 B + b0. The three products a0 b0, a1 b1 and
// (a0 + a1)(b0 + b1) give the middle term as the third less the first two. Its sums and middle are the first
// 4 (high + 1) limbs of `work`, and its products take the rest
static void limbs_karatsuba_in(embed_u32 *result, const embed_u32 *left, const embed_u32 *right, embed_word count,
                               embed_u32 *work)
{
    const embed_word low = count / 2u;
    const embed_word high = count - low;
    embed_u32 *const rest = &work[4u * (high + 1u)];
    limbs_product_in(result, left, low, right, low, rest);
    limbs_product_in(&result[2u * low], &left[low], high, &right[low], high, rest);
    embed_u32 *const left_sum = work;
    embed_u32 *const right_sum = &work[high + 1u];
    embed_u32 *const middle = &work[2u * (high + 1u)];
    memor.cpy(&(MemoriaCfg){.dst = left_sum, .src = &left[low], .bytes = high * EMBED_SIZEOF(embed_u32)});
    memor.cpy(&(MemoriaCfg){.dst = right_sum, .src = &right[low], .bytes = high * EMBED_SIZEOF(embed_u32)});
    left_sum[high] = limbs_accumulate(left_sum, high, left, low); // NOSONAR
    right_sum[high] = limbs_accumulate(right_sum, high, right, low);
    limbs_product_in(middle, left_sum, high + 1u, right_sum, high + 1u, rest);
    (void)limbs_deduct(middle, 2u * (high + 1u), result, 2u * low);
    (void)limbs_deduct(middle, 2u * (high + 1u), &result[2u * low], 2u * high);
    // a0 b1 + a1 b0 sits inside the product's limbs above low; the middle's limbs past them are zero
    const embed_word remaining = (2u * count) - low;
    const embed_word middle_count = (2u * (high + 1u) < remaining) ? (2u * (high + 1u)) : remaining;
    (void)limbs_accumulate(&result[low], remaining, middle, middle_count);
}

// The product by the rung that fits, its workspace carved from `work`, which holds limbs_product_work of the lengths.
// That is long multiplication below the Karatsuba width, Karatsuba on equal lengths, and slices of the longer operand
// else
static void limbs_product_in(embed_u32 *result, const embed_u32 *left, embed_word left_count, const embed_u32 *right,
                             embed_word right_count, embed_u32 *work)
{
    if (left_count < right_count)
    {
        const embed_u32 *const swap = left;
        left = right;
        right = swap;
        const embed_word count_swap = left_count;
        left_count = right_count;
        right_count = count_swap;
    }
    if (right_count < (embed_word)ORIOR_EXACT_KARATSUBA_LIMBS)
    {
        limbs_long_product(result, left, left_count, right, right_count);
        return;
    }
    if (left_count == right_count)
    {
        limbs_karatsuba_in(result, left, right, left_count, work);
        return;
    }
    embed_u32 *const slice = work;
    embed_u32 *const rest = &work[2u * right_count];
    memor.set(&(MemoriaCfg){.dst = result, .bytes = (left_count + right_count) * EMBED_SIZEOF(embed_u32), .val = 0u});
    for (embed_word start = 0u; start < left_count; start += right_count)
    {
        const embed_word piece = ((left_count - start) < right_count) ? (left_count - start) : right_count;
        limbs_product_in(slice, &left[start], piece, right, right_count, rest);
        (void)limbs_accumulate(&result[start], (left_count + right_count) - start, slice, piece + right_count);
    }
}

// result[0, left_count + right_count) = left . right by the rung that fits. The workspace of every rung below it is one
// cell, taken once. A take of the pool at each step of Karatsuba cost more than the step's arithmetic. 0 when the
// allocation of the workspace fails
int limbs_product(embed_u32 *result, const embed_u32 *left, embed_word left_count, const embed_u32 *right,
                  embed_word right_count)
{
    const embed_word needed = limbs_product_work(left_count, right_count);
    embed_u32 *const work = (needed == 0u) ? EMBED_NULL : exact_work_taken(needed, 0);
    if ((needed != 0u) && (work == EMBED_NULL))
    {
        return 0;
    }
    limbs_product_in(result, left, left_count, right, right_count, work);
    exact_work_released(work);
    return 1;
}

unsigned int bits_ceiling_log(embed_word value)
{
    unsigned int power = 0u;
    while (((embed_word)1u << power) < value)
    {
        power++;
    }
    return power;
}

// the top word folded back: 2^n = -1
static void fermat_settle(embed_u32 *value, embed_word limbs)
{
    const embed_u32 top = value[limbs];
    value[limbs] = 0u;
    embed_u64 borrow = top;
    for (embed_word at = 0u; (at < limbs) && (borrow != 0u); at++)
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

void fermat_add(embed_u32 *result, const embed_u32 *left, const embed_u32 *right, embed_word limbs)
{
    (void)limbs_add(result, left, right, limbs + 1u);
    fermat_settle(result, limbs);
}

// a wrapped difference comes back with an add of 2^n + 1, because the wrap of the words cancels
static void fermat_mend(embed_u32 *value, embed_word limbs)
{
    embed_u32 one = 1u;
    (void)limbs_accumulate(value, limbs + 1u, &one, 1u);
    value[limbs] += 1u;
}

void fermat_subtract(embed_u32 *result, const embed_u32 *left, const embed_u32 *right, embed_word limbs)
{
    if (limbs_subtract(result, left, right, limbs + 1u) != 0u)
    {
        fermat_mend(result, limbs);
    }
}

void fermat_negate(embed_u32 *value, embed_word limbs)
{
    embed_u64 borrow = 0u;
    for (embed_word at = 0u; at <= limbs; at++)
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
void fermat_shift(embed_u32 *result, const embed_u32 *value, embed_word shift, embed_word limbs, embed_u32 *scratch)
{
    const embed_word bits = limbs * LIMB_BITS;
    shift %= 2u * bits;
    const int negated = (shift >= bits);
    shift = negated ? (shift - bits) : shift;
    const embed_word limb_shift = shift / LIMB_BITS;
    const unsigned int part = (unsigned int)(shift % LIMB_BITS);
    memor.set(&(MemoriaCfg){.dst = scratch, .bytes = ((2u * limbs) + 2u) * EMBED_SIZEOF(embed_u32), .val = 0u});
    for (embed_word at = 0u; at <= limbs; at++)
    {
        scratch[at + limb_shift] |= value[at] << part;
        if (part != 0u)
        {
            scratch[at + limb_shift + 1u] |= value[at] >> (LIMB_BITS - part);
        }
    }
    // value . 2^shift < 2^(2n). The part above n is below 2^n and its top word is zero
    memor.cpy(&(MemoriaCfg){.dst = result, .src = scratch, .bytes = limbs * EMBED_SIZEOF(embed_u32)});
    result[limbs] = 0u;
    fermat_subtract(result, result, &scratch[limbs], limbs);
    if (negated)
    {
        fermat_negate(result, limbs);
    }
}


// exact_integer_divide.c: long and Newton division
#include "embed_types.h"
#include "exact_integer_internal.h"

unsigned int limb_leading_zeros(embed_u32 word)
{
    unsigned int zeros = 0u;
    while ((word & 0x80000000u) == 0u)
    {
        zeros++;
        word <<= 1u;
    }
    return zeros;
}

embed_word limbs_used(const embed_u32 *value, embed_word count)
{
    while ((count > 0u) && (value[count - 1u] == 0u))
    {
        count--;
    }
    return count;
}

// the order of two magnitudes of the given used lengths, their top limbs nonzero
static int limbs_compare(const embed_u32 *left, embed_word left_used, const embed_u32 *right, embed_word right_used)
{
    if (left_used != right_used)
    {
        return (left_used < right_used) ? -1 : 1;
    }
    for (embed_word at = left_used; at > 0u; at--)
    {
        if (left[at - 1u] != right[at - 1u])
        {
            return (left[at - 1u] < right[at - 1u]) ? -1 : 1;
        }
    }
    return 0;
}

// Knuth's algorithm D in base 2^32 on operands of any length. The top two limbs of the current remainder over the
// normalized top limb of the divisor estimate each quotient limb. The estimate is at max two high. The borrow of the
// multiply-subtract tells when to add the divisor back.
//
// The operand top has `top_used` limbs, and bottom has `bottom_used`, with its top limb nonzero. The quotient takes
// `top_used - bottom_used + 1` limbs and rest takes `bottom_used`, both written in full. The work holds
// `top_used + bottom_used + 1` words
static void limbs_divide(const embed_u32 *top, embed_word top_used, const embed_u32 *bottom, embed_word bottom_used,
                         embed_u32 *quotient, embed_u32 *rest, embed_u32 *work)
{
    top_used = limbs_used(top, top_used);
    if (limbs_compare(top, top_used, bottom, bottom_used) < 0)
    {
        if (top_used >= bottom_used)
        {
            memor.set(&(MemoriaCfg){
                .dst = quotient, .bytes = ((top_used - bottom_used) + 1u) * EMBED_SIZEOF(embed_u32), .val = 0u});
        }
        memor.set(&(MemoriaCfg){.dst = rest, .bytes = bottom_used * EMBED_SIZEOF(embed_u32), .val = 0u});
        memor.cpy(&(MemoriaCfg){.dst = rest, .src = top, .bytes = top_used * EMBED_SIZEOF(embed_u32)});
        return;
    }
    memor.set(
        &(MemoriaCfg){.dst = quotient, .bytes = ((top_used - bottom_used) + 1u) * EMBED_SIZEOF(embed_u32), .val = 0u});
    memor.set(&(MemoriaCfg){.dst = rest, .bytes = bottom_used * EMBED_SIZEOF(embed_u32), .val = 0u});
    if (bottom_used == 1u)
    {
        const embed_u64 divisor = (embed_u64)bottom[0];
        embed_u64 carried = 0u;
        for (embed_word at = top_used; at > 0u; at--)
        {
            const embed_u64 current = (carried << LIMB_BITS) | (embed_u64)top[at - 1u];
            // current is below divisor . 2^32. The quotient limb fits 32 bits
            quotient[at - 1u] = (embed_u32)(current / divisor);
            carried = current % divisor;
        }
        rest[0] = (embed_u32)carried;
        return;
    }
    const unsigned int shift = limb_leading_zeros(bottom[bottom_used - 1u]);
    embed_u32 *const divisor = work;
    embed_u32 *const running = &work[bottom_used];
    for (embed_word at = bottom_used; at > 0u; at--)
    {
        const embed_u32 below = ((at > 1u) && (shift != 0u)) ? (bottom[at - 2u] >> (LIMB_BITS - shift)) : 0u;
        divisor[at - 1u] = (bottom[at - 1u] << shift) | below;
    }
    running[top_used] = (shift != 0u) ? (top[top_used - 1u] >> (LIMB_BITS - shift)) : 0u;
    for (embed_word at = top_used; at > 0u; at--)
    {
        const embed_u32 below = ((at > 1u) && (shift != 0u)) ? (top[at - 2u] >> (LIMB_BITS - shift)) : 0u;
        running[at - 1u] = (top[at - 1u] << shift) | below;
    }
    const embed_u64 leading = (embed_u64)divisor[bottom_used - 1u];
    const embed_u64 second = (embed_u64)divisor[bottom_used - 2u];
    for (embed_word place = (top_used - bottom_used) + 1u; place > 0u; place--)
    {
        const embed_word at = place - 1u;
        const embed_u64 head =
            ((embed_u64)running[at + bottom_used] << LIMB_BITS) | (embed_u64)running[at + bottom_used - 1u];
        embed_u64 estimate = head / leading;
        embed_u64 left_over = head % leading;
        while ((estimate >= LIMB_BASE) ||
               ((estimate * second) > ((left_over << LIMB_BITS) | (embed_u64)running[at + bottom_used - 2u])))
        {
            estimate--;
            left_over += leading;
            if (left_over >= LIMB_BASE)
            {
                break;
            }
        }
        embed_u64 carry = 0u;
        embed_u64 borrow = 0u;
        for (embed_word limb = 0u; limb < bottom_used; limb++)
        {
            const embed_u64 product = (estimate * (embed_u64)divisor[limb]) + carry;
            carry = product >> LIMB_BITS;
            const embed_u64 difference = (embed_u64)running[at + limb] - (product & LIMB_MASK) - borrow;
            running[at + limb] = (embed_u32)(difference & LIMB_MASK);
            // a wrapped difference has its top bit at 1, because both parts are below 2^33
            borrow = difference >> 63u;
        }
        const embed_u64 difference = (embed_u64)running[at + bottom_used] - carry - borrow;
        running[at + bottom_used] = (embed_u32)(difference & LIMB_MASK);
        if ((difference >> 63u) != 0u)
        {
            estimate--;
            embed_u64 sum_carry = 0u;
            for (embed_word limb = 0u; limb < bottom_used; limb++)
            {
                const embed_u64 sum = (embed_u64)running[at + limb] + (embed_u64)divisor[limb] + sum_carry;
                running[at + limb] = (embed_u32)(sum & LIMB_MASK);
                sum_carry = sum >> LIMB_BITS;
            }
            running[at + bottom_used] = (embed_u32)(((embed_u64)running[at + bottom_used] + sum_carry) & LIMB_MASK);
        }
        // the code above brought the estimate below 2^32
        quotient[at] = (embed_u32)estimate;
    }
    for (embed_word at = 0u; at < bottom_used; at++)
    {
        const embed_u32 above = (shift != 0u) ? (running[at + 1u] << (LIMB_BITS - shift)) : 0u;
        rest[at] = (running[at] >> shift) | above;
    }
}

// the precision below which long division takes the reciprocal directly
#define NEWTON_BASE_LIMBS 32u

// x = floor(beta^t / d), beta = 2^32, for d of used limbs with its top limb nonzero and t >= used. The result x takes
// t - used + 2 limbs. Each level halves the precision p of the quotient. The top p/2 + 2 limbs of d give a reciprocal
// good to half the limbs, shifted back up.
//
// One Newton step x + x (beta^t - d x) / beta^t squares its relative error. A multiply back then fixes the last units
// exactly. Each product is on the ladder, and the reciprocal costs a few products. 0 when the allocation of the
// workspace fails
static int limbs_reciprocal(embed_u32 *x, const embed_u32 *d, embed_word used, embed_word t)
{
    const embed_word precision = t - used;
    const embed_word count = precision + 2u;
    memor.set(&(MemoriaCfg){.dst = x, .bytes = count * EMBED_SIZEOF(embed_u32), .val = 0u});
    if ((precision <= (embed_word)NEWTON_BASE_LIMBS) || (used <= (embed_word)NEWTON_BASE_LIMBS))
    {
        embed_u32 *const workspace = exact_work_taken((t + 1u) + (t + 2u) + used + (t + used + 2u), 1);
        if (workspace == EMBED_NULL)
        {
            return 0;
        }
        embed_u32 *const power = workspace;
        embed_u32 *const quotient = &power[t + 1u];
        embed_u32 *const rest = &quotient[t + 2u];
        embed_u32 *const work = &rest[used];
        power[t] = 1u;
        limbs_divide(power, t + 1u, d, used, quotient, rest, work);
        memor.cpy(&(MemoriaCfg){.dst = x, .src = quotient, .bytes = count * EMBED_SIZEOF(embed_u32)});
        exact_work_released(workspace);
        return 1;
    }
    const embed_word half = precision / 2u;
    const embed_word inner_precision = precision - half;
    const embed_word taken = (used < (inner_precision + 2u)) ? used : (inner_precision + 2u);
    const embed_word dropped = used - taken;
    // products run to t + 4 limbs; the Newton step's error term to t + 2
    const embed_word span = t + precision + 8u;
    embed_u32 *const workspace = exact_work_taken((5u * span) + count, 1);
    if (workspace == EMBED_NULL)
    {
        return 0;
    }
    embed_u32 *const guess = workspace;
    embed_u32 *const product = &guess[span];
    embed_u32 *const error = &product[span];
    embed_u32 *const step = &error[span];
    embed_u32 *const correction = &step[span];
    embed_u32 *const inner = &correction[span];
    if (limbs_reciprocal(inner, &d[dropped], taken, taken + inner_precision) == 0)
    {
        exact_work_released(workspace);
        return 0;
    }
    // the half-precision reciprocal, shifted up by the limbs of precision it lacks
    memor.cpy(
        &(MemoriaCfg){.dst = &guess[half], .src = inner, .bytes = (inner_precision + 2u) * EMBED_SIZEOF(embed_u32)});
    embed_word guess_used = limbs_used(guess, count);
    // the error beta^t - d x, and its sign
    limbs_ladder_product(product, d, used, guess, guess_used);
    embed_word product_used = limbs_used(product, used + guess_used);
    memor.set(&(MemoriaCfg){.dst = error, .bytes = span * EMBED_SIZEOF(embed_u32), .val = 0u});
    error[t] = 1u;
    const int over = (limbs_compare(product, product_used, error, t + 1u) > 0);
    if (over)
    {
        (void)limbs_subtract(error, product, error, product_used);
    }
    else
    {
        (void)limbs_subtract(error, error, product, t + 1u);
    }
    const embed_word error_used = limbs_used(error, (product_used > (t + 1u)) ? product_used : (t + 1u));
    if (error_used != 0u)
    {
        // the step x . |e| / beta^t, taken down by t limbs
        memor.set(&(MemoriaCfg){.dst = step, .bytes = span * EMBED_SIZEOF(embed_u32), .val = 0u});
        limbs_ladder_product(step, guess, guess_used, error, error_used);
        const embed_word step_used = limbs_used(step, guess_used + error_used);
        memor.set(&(MemoriaCfg){.dst = correction, .bytes = span * EMBED_SIZEOF(embed_u32), .val = 0u});
        // the step is below the guess. The cap only limits a far guess inside its limbs, and the exact pass below fixes
        // it
        const embed_word correction_used = (step_used > t) ? (((step_used - t) < count) ? (step_used - t) : count) : 0u;
        memor.cpy(
            &(MemoriaCfg){.dst = correction, .src = &step[t], .bytes = correction_used * EMBED_SIZEOF(embed_u32)});
        if (over)
        {
            (void)limbs_deduct(guess, count, correction, correction_used);
        }
        else
        {
            (void)limbs_accumulate(guess, count, correction, correction_used);
        }
    }
    // exact: step back while d x > beta^t, then up while beta^t - d x >= d
    guess_used = limbs_used(guess, count);
    memor.set(&(MemoriaCfg){.dst = product, .bytes = span * EMBED_SIZEOF(embed_u32), .val = 0u});
    limbs_ladder_product(product, d, used, guess, guess_used);
    product_used = limbs_used(product, used + guess_used);
    memor.set(&(MemoriaCfg){.dst = error, .bytes = span * EMBED_SIZEOF(embed_u32), .val = 0u});
    error[t] = 1u;
    embed_u32 one = 1u;
    while (limbs_compare(product, product_used, error, t + 1u) > 0)
    {
        (void)limbs_deduct(guess, count, &one, 1u);
        (void)limbs_deduct(product, product_used, d, used);
        product_used = limbs_used(product, product_used);
    }
    (void)limbs_subtract(error, error, product, t + 1u);
    embed_word rest_used = limbs_used(error, t + 1u);
    while (limbs_compare(error, rest_used, d, used) >= 0)
    {
        (void)limbs_accumulate(guess, count, &one, 1u);
        (void)limbs_deduct(error, rest_used, d, used);
        rest_used = limbs_used(error, rest_used);
    }
    memor.cpy(&(MemoriaCfg){.dst = x, .src = guess, .bytes = count * EMBED_SIZEOF(embed_u32)});
    exact_work_released(workspace);
    return 1;
}

// division by the reciprocal. Let x = floor(beta^n / d) for a top of n limbs. Then q = floor(top x / beta^n) is the
// quotient or at max two below it. The remainder settles it. The quotient takes n - used + 1 limbs, and rest takes
// used. 0 when the allocation of the workspace fails
static int limbs_divide_newton(const embed_u32 *top, embed_word top_used, const embed_u32 *bottom,
                               embed_word bottom_used, embed_u32 *quotient, embed_u32 *rest)
{
    top_used = limbs_used(top, top_used);
    if (limbs_compare(top, top_used, bottom, bottom_used) < 0)
    {
        if (top_used >= bottom_used)
        {
            memor.set(&(MemoriaCfg){
                .dst = quotient, .bytes = ((top_used - bottom_used) + 1u) * EMBED_SIZEOF(embed_u32), .val = 0u});
        }
        memor.set(&(MemoriaCfg){.dst = rest, .bytes = bottom_used * EMBED_SIZEOF(embed_u32), .val = 0u});
        memor.cpy(&(MemoriaCfg){.dst = rest, .src = top, .bytes = top_used * EMBED_SIZEOF(embed_u32)});
        return 1;
    }
    const embed_word precision = top_used - bottom_used;
    const embed_word span = (2u * top_used) + 8u;
    embed_u32 *const workspace = exact_work_taken((precision + 2u) + (2u * span), 1);
    if (workspace == EMBED_NULL)
    {
        return 0;
    }
    embed_u32 *const reciprocal = workspace;
    embed_u32 *const product = &reciprocal[precision + 2u];
    embed_u32 *const estimate = &product[span];
    if (limbs_reciprocal(reciprocal, bottom, bottom_used, top_used) == 0)
    {
        exact_work_released(workspace);
        return 0;
    }
    const embed_word reciprocal_used = limbs_used(reciprocal, precision + 2u);
    limbs_ladder_product(product, top, top_used, reciprocal, reciprocal_used);
    const embed_word product_used = limbs_used(product, top_used + reciprocal_used);
    const embed_word estimate_used = (product_used > top_used) ? (product_used - top_used) : 0u;
    memor.cpy(
        &(MemoriaCfg){.dst = estimate, .src = &product[top_used], .bytes = estimate_used * EMBED_SIZEOF(embed_u32)});
    // the remainder top - q d, then up while it is at least d
    memor.set(&(MemoriaCfg){.dst = product, .bytes = span * EMBED_SIZEOF(embed_u32), .val = 0u});
    if (estimate_used != 0u)
    {
        limbs_ladder_product(product, estimate, estimate_used, bottom, bottom_used);
    }
    embed_u32 *const remainder = &product[span / 2u];
    memor.set(&(MemoriaCfg){.dst = remainder, .bytes = (span / 2u) * EMBED_SIZEOF(embed_u32), .val = 0u});
    memor.cpy(&(MemoriaCfg){.dst = remainder, .src = top, .bytes = top_used * EMBED_SIZEOF(embed_u32)});
    (void)limbs_deduct(remainder, top_used, product, limbs_used(product, estimate_used + bottom_used));
    embed_word remainder_used = limbs_used(remainder, top_used);
    embed_u32 one = 1u;
    while (limbs_compare(remainder, remainder_used, bottom, bottom_used) >= 0)
    {
        (void)limbs_accumulate(estimate, precision + 2u, &one, 1u);
        (void)limbs_deduct(remainder, remainder_used, bottom, bottom_used);
        remainder_used = limbs_used(remainder, remainder_used);
    }
    memor.cpy(&(MemoriaCfg){.dst = quotient, .src = estimate, .bytes = (precision + 1u) * EMBED_SIZEOF(embed_u32)});
    memor.set(&(MemoriaCfg){.dst = rest, .bytes = bottom_used * EMBED_SIZEOF(embed_u32), .val = 0u});
    memor.cpy(&(MemoriaCfg){.dst = rest, .src = remainder, .bytes = remainder_used * EMBED_SIZEOF(embed_u32)});
    exact_work_released(workspace);
    return 1;
}

// the full-width division. It uses the Newton division once the divisor and the quotient both reach
// ORIOR_EXACT_NEWTON_LIMBS, or always where the caller asks for it. It uses long division below that, or where the
// allocation of the Newton workspace fails. The work holds 2 limbs + 1 words
static void magnitude_divide_by(const embed_u32 *top, const embed_u32 *bottom, embed_u32 *quotient, embed_u32 *rest,
                                embed_u32 *work, int newton_only)
{
    const embed_word top_used = magnitude_used(top);
    const embed_word bottom_used = magnitude_used(bottom);
    memor.set(&(MemoriaCfg){.dst = quotient, .bytes = EXACT_LIMBS * EMBED_SIZEOF(embed_u32), .val = 0u});
    memor.set(&(MemoriaCfg){.dst = rest, .bytes = EXACT_LIMBS * EMBED_SIZEOF(embed_u32), .val = 0u});
    const embed_word quotient_limbs = (top_used >= bottom_used) ? ((top_used - bottom_used) + 1u) : 0u;
    const int by_newton = (newton_only != 0) || ((bottom_used >= (embed_word)ORIOR_EXACT_NEWTON_LIMBS) &&
                                                 (quotient_limbs >= (embed_word)ORIOR_EXACT_NEWTON_LIMBS));
    if ((quotient_limbs != 0u) && (by_newton != 0))
    {
        // the limbs of the quotient past the width are zero, because the quotient is no larger than the top
        embed_u32 *const full_quotient = exact_work_taken(quotient_limbs + 1u, 1);
        if ((full_quotient != EMBED_NULL) &&
            (limbs_divide_newton(top, top_used, bottom, bottom_used, full_quotient, rest) != 0))
        {
            memor.cpy(&(MemoriaCfg){.dst = quotient,
                                    .src = full_quotient,
                                    .bytes = ((quotient_limbs < EXACT_LIMBS) ? quotient_limbs : EXACT_LIMBS) *
                                             EMBED_SIZEOF(embed_u32)});
            exact_work_released(full_quotient);
            return;
        }
        exact_work_released(full_quotient);
    }
    if (quotient_limbs == 0u)
    {
        memor.cpy(&(MemoriaCfg){.dst = rest, .src = top, .bytes = top_used * EMBED_SIZEOF(embed_u32)});
        return;
    }
    limbs_divide(top, top_used, bottom, bottom_used, quotient, rest, work);
}

void magnitude_divide(const embed_u32 *top, const embed_u32 *bottom, embed_u32 *quotient, embed_u32 *rest,
                      embed_u32 *work)
{
    magnitude_divide_by(top, bottom, quotient, rest, work, 0);
}

int limbs_ladder_divide(const embed_u32 *top, embed_word top_used, const embed_u32 *bottom, embed_word bottom_used,
                        embed_u32 *quotient, embed_u32 *rest)
{
    top_used = limbs_used(top, top_used);
    bottom_used = limbs_used(bottom, bottom_used);
    if (bottom_used == 0u)
    {
        return 0;
    }
    if (top_used < bottom_used)
    {
        quotient[0] = 0u;
        memor.set(&(MemoriaCfg){.dst = rest, .bytes = bottom_used * EMBED_SIZEOF(embed_u32), .val = 0u});
        memor.cpy(&(MemoriaCfg){.dst = rest, .src = top, .bytes = top_used * EMBED_SIZEOF(embed_u32)});
        return 1;
    }
    const embed_word quotient_limbs = (top_used - bottom_used) + 1u;
    if ((bottom_used >= (embed_word)ORIOR_EXACT_NEWTON_LIMBS) &&
        (quotient_limbs >= (embed_word)ORIOR_EXACT_NEWTON_LIMBS) &&
        (limbs_divide_newton(top, top_used, bottom, bottom_used, quotient, rest) != 0))
    {
        return 1;
    }
    embed_u32 *const work = exact_work_taken(top_used + bottom_used + 1u, 0);
    if (work == EMBED_NULL)
    {
        return 0;
    }
    limbs_divide(top, top_used, bottom, bottom_used, quotient, rest, work);
    exact_work_released(work);
    return 1;
}

static OriorExactStatus exact_divide_by(const OriorExactInteger *numerator, const OriorExactInteger *divisor,
                                        OriorExactInteger *quotient, OriorExactInteger *remainder, int newton_only)
{
    if (divisor->sign == 0)
    {
        return ORIOR_EXACT_BY_ZERO;
    }
    EXACT_SCRATCH(work, (4u * EXACT_LIMBS) + 1u);
    if (!EXACT_SCRATCH_VALID(work))
    {
        return ORIOR_EXACT_WILL_NOT_FIT;
    }
    embed_u32 *const full_quotient = work;
    embed_u32 *const rest = &work[EXACT_LIMBS];
    magnitude_divide_by(numerator->limb, divisor->limb, full_quotient, rest, &work[2u * EXACT_LIMBS], newton_only);
    // the code reads the signs before it writes an output that shares an input
    const embed_i32 quotient_sign = numerator->sign * divisor->sign;
    const embed_i32 rest_sign = numerator->sign;
    memor.cpy(
        &(MemoriaCfg){.dst = quotient->limb, .src = full_quotient, .bytes = EXACT_LIMBS * EMBED_SIZEOF(embed_u32)});
    settle_sign(quotient, quotient_sign);
    memor.cpy(&(MemoriaCfg){.dst = remainder->limb, .src = rest, .bytes = EXACT_LIMBS * EMBED_SIZEOF(embed_u32)});
    settle_sign(remainder, rest_sign);
    EXACT_SCRATCH_RELEASE(work);
    return ORIOR_EXACT_OK;
}

OriorExactStatus orior_exact_divide(const OriorExactInteger *numerator, const OriorExactInteger *divisor,
                                    OriorExactInteger *quotient, OriorExactInteger *remainder)
{
    return exact_divide_by(numerator, divisor, quotient, remainder, 0);
}

OriorExactStatus orior_exact_divide_newton(const OriorExactInteger *numerator, const OriorExactInteger *divisor,
                                           OriorExactInteger *quotient, OriorExactInteger *remainder)
{
    return exact_divide_by(numerator, divisor, quotient, remainder, 1);
}

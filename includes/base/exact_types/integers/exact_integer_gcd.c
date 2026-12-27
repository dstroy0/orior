
// exact_integer_gcd.c: exact division by an odd divisor and the gcd
#include "embed_types.h"
#include "exact_integer_internal.h"

static embed_word magnitude_trailing_zeros(const embed_u32 *value)
{
    for (embed_word at = 0u; at < (embed_word)ORIOR_EXACT_LIMBS; at++)
    {
        embed_u32 word = value[at];
        if (word != 0u)
        {
            embed_word zeros = at * LIMB_BITS;
            while ((word & 1u) == 0u)
            {
                zeros++;
                word >>= 1u;
            }
            return zeros;
        }
    }
    return 0u;
}

static void magnitude_shift_down(embed_u32 *value, embed_word bits)
{
    const embed_word limb_shift = bits / LIMB_BITS;
    const unsigned int part = (unsigned int)(bits % LIMB_BITS);
    for (embed_word at = 0u; at < (embed_word)ORIOR_EXACT_LIMBS; at++)
    {
        const embed_word from = at + limb_shift;
        const embed_u32 low = (from < (embed_word)ORIOR_EXACT_LIMBS) ? value[from] : 0u;
        const embed_u32 high = ((from + 1u) < (embed_word)ORIOR_EXACT_LIMBS) ? value[from + 1u] : 0u;
        value[at] = (part == 0u) ? low : ((low >> part) | (high << (LIMB_BITS - part)));
    }
}

// result[0, left_count + right_count) = left . right on the ladder. The transform runs once both reach its rung, and
// Karatsuba or long multiplication runs below it. Each steps down where the pool cannot meet its workspace
void limbs_ladder_product(embed_u32 *result, const embed_u32 *left, embed_word left_count, const embed_u32 *right,
                          embed_word right_count)
{
    const embed_word shorter = (left_count < right_count) ? left_count : right_count;
    if ((shorter >= (embed_word)ORIOR_EXACT_TRANSFORM_LIMBS) &&
        (transform_product(result, left, left_count, right, right_count) != 0))
    {
        return;
    }
    if (limbs_product(result, left, left_count, right, right_count) == 0)
    {
        limbs_long_product(result, left, left_count, right, right_count);
    }
}

// left . right modulo 2^(32 limbs) into result's low limbs, the rest of result zeroed: the multiply on the ladder and
// the mask; work contains 2 limbs words
static void magnitude_low_product(const embed_u32 *left, const embed_u32 *right, embed_word limbs, embed_u32 *result,
                                  embed_u32 *work)
{
    limbs_ladder_product(work, left, limbs, right, limbs);
    memor.cpy(&(MemoriaCfg){.dst = result, .src = work, .bytes = limbs * EMBED_SIZEOF(embed_u32)});
    memor.set(
        &(MemoriaCfg){.dst = &result[limbs], .bytes = (EXACT_LIMBS - limbs) * EMBED_SIZEOF(embed_u32), .val = 0u});
}

// the inverse of an odd magnitude modulo 2^(32 limbs) by Newton's step x (2 - d x), which doubles the bits that are
// right. Each step works only to the doubled precision; 2 - t is the two's complement negation of t plus two;
// work contains four widths
static void magnitude_odd_inverse(const embed_u32 *odd, embed_word limbs, embed_u32 *inverse, embed_u32 *work)
{
    embed_u32 *const guess = work;
    embed_u32 *const step = &work[EXACT_LIMBS];
    embed_u32 *const product = &work[2u * EXACT_LIMBS];
    memor.set(&(MemoriaCfg){.dst = guess, .bytes = EXACT_LIMBS * EMBED_SIZEOF(embed_u32), .val = 0u});
    guess[0] = odd[0];
    // d . d = 1 modulo 8 for every odd d
    embed_word right_bits = 3u;
    while (right_bits < (limbs * LIMB_BITS))
    {
        const embed_word doubled = ((2u * right_bits) < (limbs * LIMB_BITS)) ? (2u * right_bits) : (limbs * LIMB_BITS);
        const embed_word range = (doubled + LIMB_BITS - 1u) / LIMB_BITS;
        magnitude_low_product(odd, guess, range, step, product);
        embed_u64 carry = 2u;
        for (embed_word at = 0u; at < range; at++)
        {
            // ~t + 1 + 2 in the first limb, the carry thereafter
            const embed_u64 total = (embed_u64)(embed_u32)(~step[at]) + carry + ((at == 0u) ? 1u : 0u);
            step[at] = (embed_u32)(total & LIMB_MASK);
            carry = total >> LIMB_BITS;
        }
        magnitude_low_product(guess, step, range, guess, product);
        right_bits = doubled;
    }
    memor.cpy(&(MemoriaCfg){.dst = inverse, .src = guess, .bytes = EXACT_LIMBS * EMBED_SIZEOF(embed_u32)});
}

OriorExactStatus orior_exact_divide_exact(const OriorExactInteger *numerator, const OriorExactInteger *divisor,
                                          OriorExactInteger *quotient)
{
    if (divisor->sign == 0)
    {
        return ORIOR_EXACT_BY_ZERO;
    }
    if (numerator->sign == 0)
    {
        orior_exact_zero(quotient);
        return ORIOR_EXACT_OK;
    }
    EXACT_SCRATCH(work, 10u * EXACT_LIMBS);
    if (!EXACT_SCRATCH_VALID(work))
    {
        return ORIOR_EXACT_WILL_NOT_FIT;
    }
    embed_u32 *const odd = work;
    embed_u32 *const top = &work[EXACT_LIMBS];
    embed_u32 *const low_product = &work[2u * EXACT_LIMBS];
    embed_u32 *const back = &work[3u * EXACT_LIMBS];
    embed_u32 *const inverse_work = &work[5u * EXACT_LIMBS];
    embed_u32 *const inverse = &work[9u * EXACT_LIMBS];
    const embed_word twos = magnitude_trailing_zeros(divisor->limb);
    memor.cpy(&(MemoriaCfg){.dst = odd, .src = divisor->limb, .bytes = EXACT_LIMBS * EMBED_SIZEOF(embed_u32)});
    memor.cpy(&(MemoriaCfg){.dst = top, .src = numerator->limb, .bytes = EXACT_LIMBS * EMBED_SIZEOF(embed_u32)});
    magnitude_shift_down(odd, twos);
    magnitude_shift_down(top, twos);
    const embed_word limbs = magnitude_used(top);
    memor.set(&(MemoriaCfg){.dst = low_product, .bytes = EXACT_LIMBS * EMBED_SIZEOF(embed_u32), .val = 0u});
    if (limbs != 0u)
    {
        magnitude_odd_inverse(odd, limbs, inverse, inverse_work);
        magnitude_low_product(top, inverse, limbs, low_product, inverse_work);
    }
    // multiplied back, the quotient must give the numerator's magnitude
    const embed_word low_product_used = magnitude_used(low_product);
    const embed_word divisor_used = magnitude_used(divisor->limb);
    OriorExactStatus status = ORIOR_EXACT_NOT_EXACT;
    if ((low_product_used != 0u) && ((low_product_used + divisor_used) <= (2u * EXACT_LIMBS)))
    {
        limbs_ladder_product(back, low_product, low_product_used, divisor->limb, divisor_used);
        memor.set(
            &(MemoriaCfg){.dst = &back[low_product_used + divisor_used],
                          .bytes = ((2u * EXACT_LIMBS) - low_product_used - divisor_used) * EMBED_SIZEOF(embed_u32),
                          .val = 0u});
        if ((magnitude_compare(back, numerator->limb) == 0) && (magnitude_is_zero(&back[EXACT_LIMBS]) != 0))
        {
            const embed_i32 sign = numerator->sign * divisor->sign;
            memor.cpy(&(MemoriaCfg){
                .dst = quotient->limb, .src = low_product, .bytes = EXACT_LIMBS * EMBED_SIZEOF(embed_u32)});
            settle_sign(quotient, sign);
            status = ORIOR_EXACT_OK;
        }
    }
    EXACT_SCRATCH_RELEASE(work);
    return status;
}

// the 32 bits of value from bit `from` up, and zero for each bit past the top
static embed_u64 limbs_window(const embed_u32 *value, embed_word used, embed_word from)
{
    const embed_word limb_shift = from / LIMB_BITS;
    const unsigned int part = (unsigned int)(from % LIMB_BITS);
    const embed_u64 low = (limb_shift < used) ? (embed_u64)value[limb_shift] : 0u;
    const embed_u64 high = ((limb_shift + 1u) < used) ? (embed_u64)value[limb_shift + 1u] : 0u;
    return ((low | (high << LIMB_BITS)) >> part) & LIMB_MASK;
}

// result = first . |first_factor| + or - second . |second_factor| over count limbs and one above. The factors are below
// 2^32 in magnitude, and of opposite signs or zero. The caller knows that the combination is not negative. other
// contains count + 1
static void limbs_combine(embed_u32 *result, const embed_u32 *first, embed_i64 first_factor, const embed_u32 *second,
                          embed_i64 second_factor, embed_word count, embed_u32 *other)
{
    // the magnitudes are below 2^32
    const embed_u64 first_size = (embed_u64)((first_factor < 0) ? -first_factor : first_factor);
    const embed_u64 second_size = (embed_u64)((second_factor < 0) ? -second_factor : second_factor);
    embed_u64 first_carry = 0u;
    embed_u64 second_carry = 0u;
    for (embed_word at = 0u; at < count; at++)
    {
        const embed_u64 first_total = (first_size * (embed_u64)first[at]) + first_carry;
        const embed_u64 second_total = (second_size * (embed_u64)second[at]) + second_carry;
        result[at] = (embed_u32)(first_total & LIMB_MASK);
        other[at] = (embed_u32)(second_total & LIMB_MASK);
        first_carry = first_total >> LIMB_BITS;
        second_carry = second_total >> LIMB_BITS;
    }
    result[count] = (embed_u32)first_carry;
    other[count] = (embed_u32)second_carry;
    if ((first_factor >= 0) && (second_factor >= 0))
    {
        (void)limbs_add(result, result, other, count + 1u);
    }
    else if (first_factor >= 0)
    {
        (void)limbs_subtract(result, result, other, count + 1u);
    }
    else
    {
        (void)limbs_subtract(result, other, result, count + 1u);
    }
}

// Lehmer's gcd (Knuth's algorithm L). The leading 32 bits of u and the same bits of v run Euclid's steps in words while
// the quotient is certain. The cofactors of the steps then advance u and v in one pass, about thirty bits at a time.
// Where no step is certain, one long division advances them. The last two words finish in a word
OriorExactStatus orior_exact_gcd(const OriorExactInteger *left, const OriorExactInteger *right,
                                 OriorExactInteger *result)
{
    if (left->sign == 0)
    {
        *result = *right;
        result->sign = (right->sign == 0) ? 0 : 1;
        return ORIOR_EXACT_OK;
    }
    if (right->sign == 0)
    {
        *result = *left;
        result->sign = 1;
        return ORIOR_EXACT_OK;
    }
    EXACT_SCRATCH(work, (9u * EXACT_LIMBS) + 8u);
    if (!EXACT_SCRATCH_VALID(work))
    {
        return ORIOR_EXACT_WILL_NOT_FIT;
    }
    const embed_word width = EXACT_LIMBS + 1u;
    embed_u32 *buffer[4] = {work, &work[width], &work[2u * width], &work[3u * width]};
    embed_word range[4] = {width, width, width, width};
    embed_u32 *const other = &work[4u * width];
    embed_u32 *const quotient = &work[5u * width];
    embed_u32 *const divide_work = &work[(5u * width) + EXACT_LIMBS];
    memor.set(&(MemoriaCfg){.dst = work, .bytes = 4u * width * EMBED_SIZEOF(embed_u32), .val = 0u});
    const int left_larger = (magnitude_compare(left->limb, right->limb) >= 0);
    memor.cpy(&(MemoriaCfg){.dst = buffer[0],
                            .src = left_larger ? left->limb : right->limb,
                            .bytes = EXACT_LIMBS * EMBED_SIZEOF(embed_u32)});
    memor.cpy(&(MemoriaCfg){.dst = buffer[1],
                            .src = left_larger ? right->limb : left->limb,
                            .bytes = EXACT_LIMBS * EMBED_SIZEOF(embed_u32)});
    // u in buffer[current], v in buffer[current + 1], the next pair in the other two
    unsigned int current = 0u;
    embed_word larger_used = limbs_used(buffer[0], width);
    embed_word smaller_used = limbs_used(buffer[1], width);
    while (smaller_used > 2u)
    {
        const embed_u32 *const larger = buffer[current];
        const embed_u32 *const smaller = buffer[current + 1u];
        const embed_word top =
            ((larger_used - 1u) * LIMB_BITS) + (LIMB_BITS - limb_leading_zeros(larger[larger_used - 1u]));
        embed_i64 larger_head = (embed_i64)limbs_window(larger, larger_used, top - LIMB_BITS);
        embed_i64 smaller_head = (embed_i64)limbs_window(smaller, smaller_used, top - LIMB_BITS);
        embed_i64 first_u = 1;
        embed_i64 second_u = 0;
        embed_i64 first_v = 0;
        embed_i64 second_v = 1;
        while (((smaller_head + first_v) != 0) && ((smaller_head + second_v) != 0))
        {
            const embed_i64 quotient_low = (larger_head + first_u) / (smaller_head + first_v);
            if (quotient_low != ((larger_head + second_u) / (smaller_head + second_v)))
            {
                break;
            }
            const embed_i64 next_first = first_u - (quotient_low * first_v);
            first_u = first_v;
            first_v = next_first;
            const embed_i64 next_second = second_u - (quotient_low * second_v);
            second_u = second_v;
            second_v = next_second;
            const embed_i64 next_head = larger_head - (quotient_low * smaller_head);
            larger_head = smaller_head;
            smaller_head = next_head;
        }
        const unsigned int into = (current == 0u) ? 2u : 0u;
        if (second_u == 0)
        {
            // no word step was certain: one long division, u, v -> v, u mod v
            magnitude_divide(larger, smaller, quotient, buffer[into + 1u], divide_work);
            memor.cpy(&(MemoriaCfg){.dst = buffer[into], .src = smaller, .bytes = width * EMBED_SIZEOF(embed_u32)});
            range[into] = width;
            range[into + 1u] = width;
        }
        else
        {
            const embed_word count = larger_used;
            limbs_combine(buffer[into], larger, first_u, smaller, second_u, count, other);
            limbs_combine(buffer[into + 1u], larger, first_v, smaller, second_v, count, other);
            for (unsigned int side = 0u; side < 2u; side++)
            {
                if (range[into + side] > (count + 1u))
                {
                    memor.set(&(MemoriaCfg){.dst = &buffer[into + side][count + 1u],
                                            .bytes = (range[into + side] - count - 1u) * EMBED_SIZEOF(embed_u32),
                                            .val = 0u});
                }
                range[into + side] = count + 1u;
            }
        }
        current = into;
        larger_used = limbs_used(buffer[current], width);
        smaller_used = limbs_used(buffer[current + 1u], width);
    }
    // two words or fewer remain in v: one long division, then Euclid in words
    embed_u64 larger_word = 0u;
    embed_u64 smaller_word = ((embed_u64)buffer[current + 1u][1] << LIMB_BITS) | (embed_u64)buffer[current + 1u][0];
    if (smaller_word != 0u)
    {
        embed_u32 *const rest = buffer[(current == 0u) ? 2u : 0u];
        memor.set(&(MemoriaCfg){.dst = rest, .bytes = width * EMBED_SIZEOF(embed_u32), .val = 0u});
        magnitude_divide(buffer[current], buffer[current + 1u], quotient, rest, divide_work);
        larger_word = smaller_word;
        smaller_word = ((embed_u64)rest[1] << LIMB_BITS) | (embed_u64)rest[0];
        while (smaller_word != 0u)
        {
            const embed_u64 next = larger_word % smaller_word;
            larger_word = smaller_word;
            smaller_word = next;
        }
        orior_exact_zero(result);
        result->limb[0] = (embed_u32)(larger_word & LIMB_MASK);
        if (EXACT_LIMBS > 1u)
        {
            result->limb[1] = (embed_u32)(larger_word >> LIMB_BITS);
        }
    }
    else
    {
        memor.cpy(
            &(MemoriaCfg){.dst = result->limb, .src = buffer[current], .bytes = EXACT_LIMBS * EMBED_SIZEOF(embed_u32)});
    }
    settle_sign(result, 1);
    EXACT_SCRATCH_RELEASE(work);
    return ORIOR_EXACT_OK;
}

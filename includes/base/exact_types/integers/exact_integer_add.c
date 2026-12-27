
// exact_integer_add.c: magnitudes, comparison, addition and subtraction
#include "embed_types.h"
#include "exact_integer_internal.h"

void orior_exact_zero(OriorExactInteger *value)
{
    memor.set(&(MemoriaCfg){.dst = value->limb, .bytes = EMBED_SIZEOF(value->limb), .val = 0u});
    value->sign = 0;
}

/**
 * @brief Orders two magnitudes, without the sign.
 *
 * @param[in] left  First magnitude [BORROWS].
 * @param[in] right Second magnitude [BORROWS].
 * @return          -1, 0 or 1.
 * @note Walks from the top limb down. The first limb that differs settles the order. The high limbs of a
 *       value narrower than the width are zero on both sides.
 */
int magnitude_compare(const embed_u32 *left, const embed_u32 *right)
{
    embed_word at = (embed_word)ORIOR_EXACT_LIMBS;
    while (at > 0u)
    {
        at--;
        if (left[at] != right[at])
        {
            return (left[at] < right[at]) ? -1 : 1;
        }
    }
    return 0;
}

/**
 * @brief Whether a magnitude is entirely zero.
 *
 * @param[in] value Magnitude [BORROWS].
 * @return          1 where every limb is zero, 0 otherwise.
 */
int magnitude_is_zero(const embed_u32 *value)
{
    for (embed_word at = 0u; at < (embed_word)ORIOR_EXACT_LIMBS; at++)
    {
        if (value[at] != 0u)
        {
            return 0;
        }
    }
    return 1;
}

/**
 * @brief How many limbs a magnitude uses.
 *
 * @param[in] value Magnitude [BORROWS].
 * @return          One past the index of the highest nonzero limb, and 0 for zero.
 */
embed_word magnitude_used(const embed_u32 *value)
{
    embed_word used = (embed_word)ORIOR_EXACT_LIMBS;
    while ((used > 0u) && (value[used - 1u] == 0u))
    {
        used--;
    }
    return used;
}

/**
 * @brief Whether the sum of two magnitudes carries off the top limb, which the call finds before it
 *        writes a limb.
 *
 * @param[in] left  First magnitude [BORROWS].
 * @param[in] right Second magnitude [BORROWS].
 * @return          1 where the sum needs more limbs than the width contains, 0 otherwise.
 * @note left + right reaches 2^ORIOR_EXACT_BITS exactly where left exceeds 2^ORIOR_EXACT_BITS - 1
 *       - right, and that bound is ~right limb by limb. The test is then a comparison from the top
 *       limb down, which settles at the first limb that differs. For two values well inside the
 *       width that is the top limb.
 */
static int magnitude_add_overflows(const embed_u32 *left, const embed_u32 *right)
{
    embed_word at = (embed_word)ORIOR_EXACT_LIMBS;
    while (at > 0u)
    {
        at--;
        const embed_u32 headroom = ~right[at];
        if (left[at] != headroom)
        {
            return (left[at] > headroom) ? 1 : 0;
        }
    }
    return 0;
}

/**
 * @brief Adds two magnitudes whose sum the caller has already found fits the width.
 *
 * @param[in]  left   First magnitude [BORROWS].
 * @param[in]  right  Second magnitude [BORROWS].
 * @param[out] result Sum [BORROWS]. It can be the same object as either input. The call reads each limb
 *                    before it writes the limb at the same index.
 */
static void magnitude_add(const embed_u32 *left, const embed_u32 *right, embed_u32 *result)
{
    embed_u64 carry = 0u;
    for (embed_word at = 0u; at < (embed_word)ORIOR_EXACT_LIMBS; at++)
    {
        const embed_u64 total = (embed_u64)left[at] + (embed_u64)right[at] + carry;
        // Explicit narrowing to a limb. The high half is the carry, and the code keeps it.
        result[at] = (embed_u32)(total & LIMB_MASK);
        carry = total >> LIMB_BITS;
    }
}

/**
 * @brief Subtracts the smaller magnitude from the larger, which the caller has already ordered.
 *
 * @param[in]  left   Magnitude to subtract from, no smaller than right [BORROWS].
 * @param[in]  right  Magnitude to subtract [BORROWS].
 * @param[out] result Difference [BORROWS]. It can be the same object as either input. The call reads
 *                    each limb before it writes the limb at the same index.
 */
static void magnitude_subtract(const embed_u32 *left, const embed_u32 *right, embed_u32 *result)
{
    embed_u64 borrow = 0u;
    for (embed_word at = 0u; at < (embed_word)ORIOR_EXACT_LIMBS; at++)
    {
        // LIMB_BASE keeps the arithmetic non negative before the narrowing below. No unsigned wrap can
        // occur at the point where the code stores the limb.
        const embed_u64 total = LIMB_BASE + (embed_u64)left[at] - (embed_u64)right[at] - borrow;
        result[at] = (embed_u32)(total & LIMB_MASK);
        borrow = (total < LIMB_BASE) ? 1u : 0u;
    }
}

int orior_exact_equal(const OriorExactInteger *left, const OriorExactInteger *right)
{
    if (left->sign != right->sign)
    {
        return 0;
    }
    return (magnitude_compare(left->limb, right->limb) == 0) ? 1 : 0;
}

int orior_exact_compare(const OriorExactInteger *left, const OriorExactInteger *right)
{
    if (left->sign != right->sign)
    {
        return (left->sign < right->sign) ? -1 : 1;
    }
    const int order = magnitude_compare(left->limb, right->limb);
    if (left->sign < 0)
    {
        // Both negative. The larger magnitude is the smaller value.
        return -order;
    }
    return order;
}

/**
 * @brief Writes a signed result from a magnitude and its sign.
 *
 * @param[in,out] result Integer whose limbs are already set [BORROWS].
 * @param[in]     sign   Sign to apply where the magnitude is not zero.
 * @note Zero always gets sign 0. A negative zero then never exists, and two zeros always compare
 *       equal.
 */
void settle_sign(OriorExactInteger *result, embed_i32 sign)
{
    result->sign = magnitude_is_zero(result->limb) ? 0 : sign;
}

/**
 * @brief Adds two integers, with the sign of the second supplied apart from it.
 *
 * @param[in]  left       First addend [BORROWS].
 * @param[in]  right      Second addend. The call reads its magnitude and not its sign [BORROWS].
 * @param[in]  right_sign The sign of the second addend.
 * @param[out] result     Sum [BORROWS]. May alias either input.
 * @return                ORIOR_EXACT_OK, or ORIOR_EXACT_WILL_NOT_FIT where the sum needs more
 *                        limbs.
 * @note The two signs tell which operation is legal on this pair. Equal signs add the magnitudes. Only
 *       the add can overrun, and the call tests that before it writes a limb.
 * @note Opposite signs subtract the smaller magnitude from the larger, and take the sign of the larger.
 *       Equal magnitudes of opposite sign are zero.
 * @note Subtraction is this call with the sign turned over.
 */
static OriorExactStatus exact_add_signed(const OriorExactInteger *left, const OriorExactInteger *right,
                                         embed_i32 right_sign, OriorExactInteger *result)
{
    if (left->sign == 0)
    {
        *result = *right;
        result->sign = right_sign;
        return ORIOR_EXACT_OK;
    }
    if (right_sign == 0)
    {
        *result = *left;
        return ORIOR_EXACT_OK;
    }

    if (left->sign == right_sign)
    {
        if (magnitude_add_overflows(left->limb, right->limb) != 0)
        {
            return ORIOR_EXACT_WILL_NOT_FIT;
        }
        const embed_i32 sign = left->sign;
        magnitude_add(left->limb, right->limb, result->limb);
        settle_sign(result, sign);
        return ORIOR_EXACT_OK;
    }

    const int order = magnitude_compare(left->limb, right->limb);
    if (order == 0)
    {
        orior_exact_zero(result);
        return ORIOR_EXACT_OK;
    }

    // The code takes the sign before it writes the limbs, because `result` can be either input.
    if (order > 0)
    {
        const embed_i32 sign = left->sign;
        magnitude_subtract(left->limb, right->limb, result->limb);
        settle_sign(result, sign);
    }
    else
    {
        magnitude_subtract(right->limb, left->limb, result->limb);
        settle_sign(result, right_sign);
    }
    return ORIOR_EXACT_OK;
}

OriorExactStatus orior_exact_add(const OriorExactInteger *left, const OriorExactInteger *right,
                                 OriorExactInteger *result)
{
    return exact_add_signed(left, right, right->sign, result);
}

OriorExactStatus orior_exact_subtract(const OriorExactInteger *left, const OriorExactInteger *right,
                                      OriorExactInteger *result)
{
    return exact_add_signed(left, right, -right->sign, result);
}

void orior_exact_from_i64(embed_i64 number, OriorExactInteger *value)
{
    orior_exact_zero(value);
    // Explicit cast takes the magnitude in an unsigned word. The magnitude of the least number is 2^63, and an unsigned
    // word holds it
    const embed_u64 magnitude = (number < 0) ? ((embed_u64)0u - (embed_u64)number) : (embed_u64)number;
    // Explicit casts take the low limb and the high limb of the magnitude
    value->limb[0] = (embed_u32)(magnitude & LIMB_MASK);
    value->limb[1] = (embed_u32)(magnitude >> LIMB_BITS);
    value->sign = (number < 0) ? -1 : ((number > 0) ? 1 : 0);
}

OriorExactStatus orior_exact_shift_left(OriorExactInteger *value, embed_u32 bits)
{
    const embed_word used = magnitude_used(value->limb);
    if (used == 0u)
    {
        return ORIOR_EXACT_OK;
    }
    const embed_word length = (used * LIMB_BITS) - limb_leading_zeros(value->limb[used - 1u]);
    if ((length + bits) > (embed_word)ORIOR_EXACT_BITS)
    {
        return ORIOR_EXACT_WILL_NOT_FIT;
    }
    const embed_word whole = bits / LIMB_BITS;
    const embed_u32 part = bits % LIMB_BITS;
    const embed_word top = ((used + whole) < EXACT_LIMBS) ? (used + whole) : (EXACT_LIMBS - 1u);
    // The walk goes from the top limb down. Each limb reads its two sources at its own index or below, before the walk
    // writes them
    embed_word at = top + 1u;
    while (at > whole)
    {
        at--;
        const embed_word from = at - whole;
        const embed_u32 high = (from < used) ? value->limb[from] : 0u;
        const embed_u32 low =
            ((part != 0u) && (from > 0u) && ((from - 1u) < used)) ? (value->limb[from - 1u] >> (LIMB_BITS - part)) : 0u;
        value->limb[at] = (part != 0u) ? ((high << part) | low) : high;
    }
    for (embed_word below = 0u; below < whole; below++)
    {
        value->limb[below] = 0u;
    }
    return ORIOR_EXACT_OK;
}

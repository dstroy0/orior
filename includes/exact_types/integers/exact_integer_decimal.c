
// exact_integer_decimal.c: small scaling and decimal reading
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "exact_integer_internal.h"

/** @brief Ten raised to each power a single limb multiply can apply, 10^0 to 10^9. */
static const embed_u32 TEN_TO[LIMB_DECIMAL_DIGITS + 1u] = {
    1u, 10u, 100u, 1000u, 10000u, 100000u, 1000000u, 10000000u, 100000000u, 1000000000u,
};

/**
 * @brief Multiplies a magnitude by a single limb sized value in place, over the limbs it uses.
 *
 * @param[in,out] value  Magnitude [BORROWS].
 * @param[in,out] used   A count of limbs at or above which every limb of `value` is zero, raised
 *                       where the product reaches further [BORROWS].
 * @param[in]     factor What to multiply by.
 * @return               1 where the product needs a limb past the width, 0 otherwise.
 * @note Walks `used` limbs and never the width.
 * @warning On a return of 1 `value` contains the low limbs of the product. Callers run this on a copy
 *          they discard on error.
 */
static int magnitude_multiply_small(embed_u32 *value, size_t *used, embed_u32 factor)
{
    embed_u64 carry = 0u;
    for (size_t at = 0u; at < *used; at++)
    {
        const embed_u64 total = ((embed_u64)value[at] * (embed_u64)factor) + carry;
        value[at] = (embed_u32)(total & LIMB_MASK);
        carry = total >> LIMB_BITS;
    }
    if (carry == 0u)
    {
        return 0;
    }
    if (*used == (size_t)ORIOR_EXACT_LIMBS)
    {
        return 1;
    }
    // The carry is the high half of a 64 bit total and fits one limb.
    value[*used] = (embed_u32)carry;
    *used += 1u;
    return 0;
}

/**
 * @brief Adds a single limb sized value to a magnitude in place.
 *
 * @param[in,out] value What to add to [BORROWS].
 * @param[in,out] used  A count of limbs at or above which every limb of `value` is zero, raised
 *                      where the sum reaches further [BORROWS].
 * @param[in]     added What to add.
 * @return              1 where a carry ran off the top limb, 0 otherwise.
 * @warning On a carry out of the top limb `value` contains the wrapped sum. Callers run this on a copy
 *          they discard on error.
 */
static int magnitude_add_small(embed_u32 *value, size_t *used, embed_u32 added)
{
    embed_u64 carry = (embed_u64)added;
    size_t at = 0u;
    while ((at < (size_t)ORIOR_EXACT_LIMBS) && (carry != 0u))
    {
        const embed_u64 total = (embed_u64)value[at] + carry;
        value[at] = (embed_u32)(total & LIMB_MASK);
        carry = total >> LIMB_BITS;
        at++;
    }
    if (carry != 0u)
    {
        return 1;
    }
    if (at > *used)
    {
        *used = at;
    }
    return 0;
}

/**
 * @brief Multiplies a magnitude by ten raised to a power, in place.
 *
 * @param[in,out] value Magnitude [BORROWS].
 * @param[in,out] used  A count of limbs at or above which every limb of `value` is zero [BORROWS].
 * @param[in]     power How many powers of ten to apply.
 * @return              1 where the product ran off the top limb, 0 otherwise.
 * @warning On a return of 1 `value` contains a wrapped product. Callers run this on a copy they
 *          discard on error.
 */
static int magnitude_scale_by_ten(embed_u32 *value, size_t *used, embed_u32 power)
{
    // Nine powers of ten at a time, the max that fits a limb with no overflow.
    while (power > 0u)
    {
        const embed_u32 step = (power > LIMB_DECIMAL_DIGITS) ? LIMB_DECIMAL_DIGITS : power;
        if (magnitude_multiply_small(value, used, TEN_TO[step]) != 0)
        {
            return 1;
        }
        power -= step;
    }
    return 0;
}

OriorExactStatus orior_exact_scale_by_ten(OriorExactInteger *value, embed_u32 power)
{
    // Scaled on a copy. An error leaves the caller's value as it was.
    EXACT_SCRATCH(scaled, EXACT_LIMBS);
    if (!EXACT_SCRATCH_VALID(scaled))
    {
        return ORIOR_EXACT_WILL_NOT_FIT;
    }
    memor.cpy(&(MemoriaCfg){.dst = scaled, .src = value->limb, .bytes = EXACT_LIMBS * sizeof(embed_u32)});
    size_t used = magnitude_used(scaled);
    OriorExactStatus status = ORIOR_EXACT_WILL_NOT_FIT;
    if (magnitude_scale_by_ten(scaled, &used, power) == 0)
    {
        memor.cpy(&(MemoriaCfg){.dst = value->limb, .src = scaled, .bytes = EXACT_LIMBS * sizeof(embed_u32)});
        settle_sign(value, value->sign);
        status = ORIOR_EXACT_OK;
    }
    EXACT_SCRATCH_RELEASE(scaled);
    return status;
}

/**
 * @brief Whether a byte is one of the four whitespace characters that can pad decimal text.
 *
 * @param[in] one The byte.
 * @return        1 for a space, tab, carriage return or line feed, 0 otherwise.
 * @note ASCII only, matching representation.exact. A locale dependent isspace would let the two
 *       arms accept different text on different machines.
 */
static int decimal_is_space(char one)
{
    return ((one == ' ') || (one == '\t') || (one == '\r') || (one == '\n')) ? 1 : 0;
}

/**
 * @brief Whether a byte is an ASCII decimal digit.
 *
 * @param[in] one The byte.
 * @return        1 for '0' through '9', 0 otherwise.
 */
static int decimal_is_digit(char one)
{
    // Explicit cast reads the byte as its code point
    return EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = (embed_u8)one) ? 1 : 0;
}

/**
 * @brief Checks a text against the decimal grammar and records where its parts sit.
 *
 * @param[in]  text   Decimal text [BORROWS].
 * @param[in]  length How many bytes of text.
 * @param[out] layout Where the parts sit [BORROWS].
 * @return            ORIOR_EXACT_OK, or ORIOR_EXACT_NOT_DECIMAL where the text breaks the grammar
 *                    orior_exact_from_decimal documents.
 * @note Runs to the end of the text before it accumulates a digit. A malformed text is thus
 *       ORIOR_EXACT_NOT_DECIMAL even where its digits also overrun the width.
 */
static OriorExactStatus decimal_layout(const char *text, size_t length, DecimalLayout *layout)
{
    size_t at = 0u;
    while ((at < length) && (decimal_is_space(text[at]) != 0))
    {
        at++;
    }

    layout->sign = 1;
    if ((at < length) && ((text[at] == '+') || (text[at] == '-')))
    {
        layout->sign = (text[at] == '-') ? -1 : 1;
        at++;
    }

    layout->integer_from = at;
    while ((at < length) && (decimal_is_digit(text[at]) != 0))
    {
        at++;
    }
    layout->integer_to = at;

    layout->fraction_from = at;
    layout->fraction_to = at;
    if ((at < length) && (text[at] == '.'))
    {
        at++;
        layout->fraction_from = at;
        while ((at < length) && (decimal_is_digit(text[at]) != 0))
        {
            at++;
        }
        layout->fraction_to = at;
    }

    if ((layout->integer_to == layout->integer_from) && (layout->fraction_to == layout->fraction_from))
    {
        return ORIOR_EXACT_NOT_DECIMAL;
    }

    layout->uncertainty_from = at;
    layout->uncertainty_to = at;
    layout->carried = 0;
    if ((at < length) && (text[at] == '('))
    {
        at++;
        layout->uncertainty_from = at;
        while ((at < length) && (decimal_is_digit(text[at]) != 0))
        {
            at++;
        }
        layout->uncertainty_to = at;
        if ((layout->uncertainty_to == layout->uncertainty_from) || (at >= length) || (text[at] != ')'))
        {
            return ORIOR_EXACT_NOT_DECIMAL;
        }
        at++;
        layout->carried = 1;
    }

    while ((at < length) && (decimal_is_space(text[at]) != 0))
    {
        at++;
    }
    return (at == length) ? ORIOR_EXACT_OK : ORIOR_EXACT_NOT_DECIMAL;
}

/**
 * @brief Accumulates a run of ASCII digits onto a magnitude, most significant first.
 *
 * @param[in,out] value Magnitude to accumulate onto [BORROWS].
 * @param[in,out] used  A count of limbs at or above which every limb of `value` is zero [BORROWS].
 * @param[in]     text  Decimal text [BORROWS].
 * @param[in]     from  First digit.
 * @param[in]     to    One past the last digit.
 * @return              1 where the magnitude ran off the top limb, 0 otherwise.
 * @note Takes nine digits a step. The call multiplies the magnitude by 10^9 and adds the nine digits
 *       as one limb.
 * @note A text overruns the width in nine digit steps exactly where it overruns one digit at a time.
 *       Each partial value is at max the finished one.
 * @warning On a return of 1 `value` contains a wrapped magnitude. Callers run this on a copy they
 *          discard on error.
 */
static int magnitude_accumulate_digits(embed_u32 *value, size_t *used, const char *text, size_t from, size_t to)
{
    size_t at = from;
    while (at < to)
    {
        const size_t remaining = to - at;
        const size_t step = (remaining > (size_t)LIMB_DECIMAL_DIGITS) ? (size_t)LIMB_DECIMAL_DIGITS : remaining;
        embed_u32 digits = 0u;
        for (size_t within = 0u; within < step; within++)
        {
            // decimal_layout checked that the byte is an ASCII digit, and the difference is 0 to 9.
            // Nine of them fold to at max 999999999, below 2^32.
            digits = (digits * 10u) + (embed_u32)(text[at + within] - '0');
        }
        if (magnitude_multiply_small(value, used, TEN_TO[step]) != 0)
        {
            return 1;
        }
        if (magnitude_add_small(value, used, digits) != 0)
        {
            return 1;
        }
        at += step;
    }
    return 0;
}

/**
 * @brief Reads decimal text into a value and an uncertainty at `digits` places, in staging integers
 *        the caller discards on an error.
 *
 * @param[in]  text        Decimal text [BORROWS].
 * @param[in]  length      How many bytes of text.
 * @param[in]  digits      Decimal places to carry both results at.
 * @param[out] value       Staging integer for the value [BORROWS].
 * @param[out] uncertainty Staging integer for the uncertainty [BORROWS].
 * @param[out] carried     Where the call writes 1 or 0 for a bracketed uncertainty [BORROWS].
 * @return                 ORIOR_EXACT_OK, ORIOR_EXACT_NOT_DECIMAL or ORIOR_EXACT_WILL_NOT_FIT.
 * @note The shared body of orior_exact_from_decimal and orior_exact_from_measured. One reading of
 *       the grammar serves both, and the two entries cannot accept different text.
 * @warning On an error `value` and `uncertainty` contain partial limbs. Both entries pass integers of
 *          their own and copy out only on ORIOR_EXACT_OK. An error leaves a caller's untouched.
 */
static OriorExactStatus decimal_read(const char *text, size_t length, embed_u32 digits, OriorExactInteger *value,
                                     OriorExactInteger *uncertainty, int *carried)
{
    DecimalLayout layout;
    const OriorExactStatus layout_status = decimal_layout(text, length, &layout);
    if (layout_status != ORIOR_EXACT_OK)
    {
        return layout_status;
    }

    // Zeros at the end after the point are not places. 1.2300 and 1.23 are one number, and ".000" is
    // zero at no places. A count of those zeros refuses 1.2300 at a scale that accepts 1.23. A drop of
    // each digit of ".000" must leave one digit, or the read refuses a zero.
    const size_t trimmed_to =
        layout.fraction_to - EMBED_CALL(cellul.span_last, CatenaFinitaCfg, .src = text + layout.fraction_from,
                                        .cap = layout.fraction_to - layout.fraction_from, .other = "0");
    const size_t places = trimmed_to - layout.fraction_from;
    if (places > (size_t)digits)
    {
        return ORIOR_EXACT_WILL_NOT_FIT;
    }

    orior_exact_zero(value);
    size_t value_used = 0u;
    if ((magnitude_accumulate_digits(value->limb, &value_used, text, layout.integer_from, layout.integer_to) != 0) ||
        (magnitude_accumulate_digits(value->limb, &value_used, text, layout.fraction_from, trimmed_to) != 0))
    {
        return ORIOR_EXACT_WILL_NOT_FIT;
    }
    // places is at max digits, as the check above found. The difference fits the uint32_t that carries it.
    if (magnitude_scale_by_ten(value->limb, &value_used, digits - (embed_u32)places) != 0)
    {
        return ORIOR_EXACT_WILL_NOT_FIT;
    }

    orior_exact_zero(uncertainty);
    if (layout.carried != 0)
    {
        // The bracketed digits count units of the last printed place, with the zeros at the end.
        const size_t printed = layout.fraction_to - layout.fraction_from;
        if (printed > (size_t)digits)
        {
            return ORIOR_EXACT_WILL_NOT_FIT;
        }
        size_t spread_used = 0u;
        if (magnitude_accumulate_digits(uncertainty->limb, &spread_used, text, layout.uncertainty_from,
                                        layout.uncertainty_to) != 0)
        {
            return ORIOR_EXACT_WILL_NOT_FIT;
        }
        // printed is at max digits, checked above. The difference fits the uint32_t.
        if (magnitude_scale_by_ten(uncertainty->limb, &spread_used, digits - (embed_u32)printed) != 0)
        {
            return ORIOR_EXACT_WILL_NOT_FIT;
        }
    }

    settle_sign(value, layout.sign);
    settle_sign(uncertainty, 1);
    *carried = layout.carried;
    return ORIOR_EXACT_OK;
}

OriorExactStatus orior_exact_from_decimal(const char *text, size_t length, embed_u32 digits, OriorExactInteger *value)
{
    // Read into a local value. An error leaves the caller's value as it was. This entry reads the
    // uncertainty and drops it, as its declaration documents.
    EXACT_VALUE(read);
    EXACT_VALUE(spread);
    OriorExactStatus status = ORIOR_EXACT_WILL_NOT_FIT;
    if (EXACT_SCRATCH_VALID(read) && EXACT_SCRATCH_VALID(spread))
    {
        int carried = 0;
        status = decimal_read(text, length, digits, read, spread, &carried);
        if (status == ORIOR_EXACT_OK)
        {
            *value = *read;
        }
    }
    EXACT_VALUE_RELEASE(read);
    EXACT_VALUE_RELEASE(spread);
    return status;
}

OriorExactStatus orior_exact_from_measured(const char *text, size_t length, embed_u32 digits, OriorExactInteger *value,
                                           OriorExactInteger *uncertainty, int *carried)
{
    EXACT_VALUE(read);
    EXACT_VALUE(spread);
    OriorExactStatus status = ORIOR_EXACT_WILL_NOT_FIT;
    if (EXACT_SCRATCH_VALID(read) && EXACT_SCRATCH_VALID(spread))
    {
        int bracket = 0;
        status = decimal_read(text, length, digits, read, spread, &bracket);
        if (status == ORIOR_EXACT_OK)
        {
            *value = *read;
            *uncertainty = *spread;
            *carried = bracket;
        }
    }
    EXACT_VALUE_RELEASE(read);
    EXACT_VALUE_RELEASE(spread);
    return status;
}

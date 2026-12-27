// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "decimal_double.h"
#include "../../../../platform/platform.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"

#define DECIMAL_DOUBLE_CHECK(condition_, evacaddr_, error_, type_)                                                     \
    engine_error_check((condition_), (type_), ENGINE_MODULE_DECIMAL_DOUBLE, (unsigned int)__LINE__,                    \
                       (const void *)(evacaddr_), (error_))

#define DECIMAL_DOUBLE_LIMB_BITS 32ULL

#define DECIMAL_DOUBLE_DIGIT_BITS 4ULL

#define DECIMAL_DOUBLE_FIVE_BITS 3ULL

#define DECIMAL_DOUBLE_SLACK_LIMBS 3ULL

_Static_assert(sizeof(embed_u32) * 8u == DECIMAL_DOUBLE_LIMB_BITS, "a work limb is the 32 bits an exact limb contains");
_Static_assert(10ULL <= (1ULL << DECIMAL_DOUBLE_DIGIT_BITS), "a decimal digit multiplies a value by at max 2^4");
_Static_assert(5ULL < (1ULL << DECIMAL_DOUBLE_FIVE_BITS), "a five multiplies a value by less than 2^3");

typedef struct
{
    embed_u32 *limb;
    embed_word capacity;
    embed_word used;
} DecimalDoubleWork;

typedef struct
{
    embed_u32 factor;
    unsigned long long power;
} DecimalDoubleFive;

static inline DecimalDoubleFive decimal_double_five_widest(void)
{
    DecimalDoubleFive five = {.factor = 1u, .power = 0ULL};
    while (five.factor <= (0xFFFFFFFFu / 5u))
    {
        five.factor *= 5u;
        five.power += 1ULL;
    }
    return five;
}

static inline embed_u32 decimal_double_five_power(unsigned long long power)
{
    embed_u32 factor = 1u;
    for (unsigned long long step = 0ULL; step < power; step += 1ULL)
    {
        factor *= 5u;
    }
    return factor;
}

static inline void decimal_double_trim(DecimalDoubleWork *work)
{
    while ((work->used > 0u) && (work->limb[work->used - 1u] == 0u))
    {
        work->used -= 1u;
    }
}

static inline int decimal_double_multiply(DecimalDoubleWork *work, embed_u32 factor, embed_u32 addend)
{
    embed_u64 carry = addend;
    for (embed_word index = 0u; index < work->used; index += 1u)
    {
        // the limb widens to 64 bits. A 32 by 32 product plus a 32-bit carry stays below 2^64
        const embed_u64 product = ((embed_u64)work->limb[index] * factor) + carry;
        // the low 32 bits of the product are this limb, and the high 32 carry upward
        work->limb[index] = (embed_u32)product;
        carry = product >> DECIMAL_DOUBLE_LIMB_BITS;
    }
    if (carry == 0u)
    {
        return 1;
    }
    if (work->used == work->capacity)
    {
        return 0;
    }
    // the carry is below 2^32 since the product is below 2^64. It narrows to one limb exactly
    work->limb[work->used] = (embed_u32)carry;
    work->used += 1u;
    return 1;
}

static inline embed_u32 decimal_double_remainder(const DecimalDoubleWork *work, embed_u32 divisor)
{
    embed_u64 remainder = 0u;
    for (embed_word index = work->used; index > 0u; index -= 1u)
    {
        remainder = ((remainder << DECIMAL_DOUBLE_LIMB_BITS) | work->limb[index - 1u]) % divisor;
    }
    // the remainder is below the 32-bit divisor. It narrows exactly
    return (embed_u32)remainder;
}

static inline void decimal_double_divide(DecimalDoubleWork *work, embed_u32 divisor)
{
    embed_u64 remainder = 0u;
    for (embed_word index = work->used; index > 0u; index -= 1u)
    {
        const embed_u64 dividend = (remainder << DECIMAL_DOUBLE_LIMB_BITS) | work->limb[index - 1u];
        // the remainder is below the divisor. The quotient is below 2^32 and narrows to one limb exactly
        work->limb[index - 1u] = (embed_u32)(dividend / divisor);
        remainder = dividend % divisor;
    }
    decimal_double_trim(work);
}

static inline unsigned long long decimal_double_bits(const DecimalDoubleWork *work)
{
    if (work->used == 0u)
    {
        return 0ULL;
    }
    embed_u32 top = work->limb[work->used - 1u];
    // the used limb count widens to the unsigned long long that stores the bit count
    unsigned long long bits = (unsigned long long)(work->used - 1u) * DECIMAL_DOUBLE_LIMB_BITS;
    while (top != 0u)
    {
        bits += 1ULL;
        top >>= 1u;
    }
    return bits;
}

static inline unsigned long long decimal_double_trailing_zeros(const DecimalDoubleWork *work)
{
    embed_word index = 0u;
    while (work->limb[index] == 0u)
    {
        index += 1u;
    }
    embed_u32 low = work->limb[index];
    // the limb index widens to the unsigned long long that stores the bit count
    unsigned long long zeros = (unsigned long long)index * DECIMAL_DOUBLE_LIMB_BITS;
    while ((low & 1u) == 0u)
    {
        zeros += 1ULL;
        low >>= 1u;
    }
    return zeros;
}

static inline void decimal_double_shift_right(DecimalDoubleWork *work, unsigned long long bits)
{
    // the shift is at max the bits the work contains, whose limb count is an embed_word. The quotient narrows exactly
    const embed_word limbs = (embed_word)(bits / DECIMAL_DOUBLE_LIMB_BITS);
    // the remainder is below 32. It narrows to unsigned int exactly
    const unsigned int part = (unsigned int)(bits % DECIMAL_DOUBLE_LIMB_BITS);
    if (limbs >= work->used)
    {
        work->used = 0u;
        return;
    }
    for (embed_word index = 0u; (index + limbs) < work->used; index += 1u)
    {
        embed_u64 window = work->limb[index + limbs];
        if ((index + limbs + 1u) < work->used)
        {
            // the next limb widens to 64 bits so it can sit above this one in the window
            window |= (embed_u64)work->limb[index + limbs + 1u] << DECIMAL_DOUBLE_LIMB_BITS;
        }
        // the window shifted by less than 32 retains this limb in its low 32 bits
        work->limb[index] = (embed_u32)(window >> part);
    }
    work->used -= limbs;
    decimal_double_trim(work);
}

static inline int decimal_double_shift_left(DecimalDoubleWork *work, unsigned long long bits)
{
    // the code bounded the shift against the work capacity, an embed_word, before the allocation of the work. It
    // narrows exactly
    const embed_word limbs = (embed_word)(bits / DECIMAL_DOUBLE_LIMB_BITS);
    // the remainder is below 32. It narrows to unsigned int exactly
    const unsigned int part = (unsigned int)(bits % DECIMAL_DOUBLE_LIMB_BITS);
    if ((work->used + limbs + 1u) > work->capacity)
    {
        return 0;
    }
    for (embed_word source = work->used + 1u; source > 0u; source -= 1u)
    {
        const embed_word high = source - 1u;
        // the high limb widens to 64 bits so the limb below it can sit under it in the window
        embed_u64 window = (high < work->used) ? ((embed_u64)work->limb[high] << DECIMAL_DOUBLE_LIMB_BITS) : 0u;
        if (high > 0u)
        {
            window |= work->limb[high - 1u];
        }
        // the window shifted right by 32 less the part leaves this limb in its low 32 bits
        work->limb[high + limbs] = (embed_u32)(window >> (DECIMAL_DOUBLE_LIMB_BITS - part));
    }
    for (embed_word index = 0u; index < limbs; index += 1u)
    {
        work->limb[index] = 0u;
    }
    work->used += limbs + 1u;
    decimal_double_trim(work);
    return 1;
}

static inline int decimal_double_multiply_five(DecimalDoubleWork *work, const DecimalDoubleFive *five,
                                               unsigned long long count)
{
    unsigned long long left = count;
    int ok = 1;
    while (ok && (left >= five->power))
    {
        ok = decimal_double_multiply(work, five->factor, 0u);
        left -= five->power;
    }
    return ok && decimal_double_multiply(work, decimal_double_five_power(left), 0u);
}

static inline void decimal_double_divide_five(DecimalDoubleWork *work, const DecimalDoubleFive *five,
                                              unsigned long long count)
{
    unsigned long long left = count;
    while (left >= five->power)
    {
        decimal_double_divide(work, five->factor);
        left -= five->power;
    }
    decimal_double_divide(work, decimal_double_five_power(left));
}

static inline unsigned long long decimal_double_strip_five(DecimalDoubleWork *work, const DecimalDoubleFive *five,
                                                           unsigned long long max)
{
    unsigned long long stripped = 0ULL;
    while (((max - stripped) >= five->power) && (decimal_double_remainder(work, five->factor) == 0u))
    {
        decimal_double_divide(work, five->factor);
        stripped += five->power;
    }
    while ((stripped < max) && (decimal_double_remainder(work, 5u) == 0u))
    {
        decimal_double_divide(work, 5u);
        stripped += 1ULL;
    }
    return stripped;
}

static int decimal_double_expand_work(const DecimalDoubleRequest *request, DecimalDoubleWork *work)
{
    EngineError *const error = request->error;
    for (embed_word index = 0u; index < request->digit_count; index += 1u)
    {
        // Explicit cast reads the byte as its code point
        const char digit = request->digits[index];
        if (!DECIMAL_DOUBLE_CHECK(EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = (embed_u8)digit),
                                  &request->digits[index], error, ENGINE_ERROR_REQUEST))
        {
            return 0;
        }
        // the digit is 0 to 9 after the test above. It converts to uint32_t exactly
        if (!DECIMAL_DOUBLE_CHECK(decimal_double_multiply(work, 10u, (embed_u32)(digit - '0')), work->limb, error,
                                  ENGINE_ERROR_LOGIC))
        {
            return 0;
        }
    }

    DecimalDoubleResult conversion = {.e2 = 0, .fits = 1, .terminates = 1, .needed_bits = 0ULL};
    if (work->used != 0u)
    {
        const DecimalDoubleFive five = decimal_double_five_widest();
        if (request->ex >= 0)
        {
            // ex is non-negative here. It widens to unsigned long long exactly
            if (!DECIMAL_DOUBLE_CHECK(decimal_double_multiply_five(work, &five, (unsigned long long)request->ex),
                                      work->limb, error, ENGINE_ERROR_LOGIC))
            {
                return 0;
            }
            conversion.e2 = request->ex;
        }
        else
        {
            // ex is negative here, and its negation in long long represents INT_MIN's. It widens exactly
            const unsigned long long places = (unsigned long long)(-(long long)request->ex);
            const unsigned long long left = places - decimal_double_strip_five(work, &five, places);
            conversion.e2 = request->ex;
            if (left != 0ULL)
            {
                const unsigned long long shift = ORIOR_EXACT_BITS + 1ULL + (DECIMAL_DOUBLE_FIVE_BITS * left);
                if (!DECIMAL_DOUBLE_CHECK(decimal_double_shift_left(work, shift), work->limb, error,
                                          ENGINE_ERROR_LOGIC))
                {
                    return 0;
                }
                decimal_double_divide_five(work, &five, left);
                // the work capacity, checked before allocation, bounds the shift. It converts to long long exactly
                conversion.e2 -= (long long)shift;
                conversion.terminates = 0;
                conversion.fits = 0;
            }
        }
        if (conversion.terminates)
        {
            const unsigned long long zeros = decimal_double_trailing_zeros(work);
            decimal_double_shift_right(work, zeros);
            // the count of the zeros is within the work. They convert to long long exactly
            conversion.e2 += (long long)zeros;
            conversion.needed_bits = decimal_double_bits(work);
        }
        const unsigned long long bits = decimal_double_bits(work);
        if (bits > ORIOR_EXACT_BITS)
        {
            const unsigned long long excess = bits - ORIOR_EXACT_BITS;
            decimal_double_shift_right(work, excess);
            // the count of the excess is within the work. It converts to long long exactly
            conversion.e2 += (long long)excess;
            conversion.fits = 0;
        }
    }

    OriorExactInteger *const candidate = request->candidate;
    orior_exact_zero(candidate);
    for (embed_word index = 0u; index < work->used; index += 1u)
    {
        candidate->limb[index] = work->limb[index];
    }
    candidate->sign = (work->used == 0u) ? 0 : (request->neg ? -1 : 1);
    *request->result = conversion;
    return 1;
}

int decimal_double_expand(const DecimalDoubleRequest *request)
{
    if ((request == NULL) || (request->error == NULL))
    {
        return 0;
    }
    EngineError *const error = request->error;
    if (!DECIMAL_DOUBLE_CHECK((request->digits != NULL) && (request->digit_count > 0u) &&
                                  (request->candidate != NULL) && (request->result != NULL),
                              request, error, ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    // the exponent's magnitude in long long represents INT_MIN's. It widens to unsigned long long exactly
    const unsigned long long places = (unsigned long long)((request->ex < 0) ? -(long long)request->ex : request->ex);
    const unsigned long long tail_bits = (DECIMAL_DOUBLE_FIVE_BITS * places) + ORIOR_EXACT_BITS + 1ULL +
                                         (DECIMAL_DOUBLE_SLACK_LIMBS * DECIMAL_DOUBLE_LIMB_BITS);
    if (!DECIMAL_DOUBLE_CHECK(request->digit_count <= ((0xFFFFFFFFFFFFFFFFULL - tail_bits) / DECIMAL_DOUBLE_DIGIT_BITS),
                              request->digits, error, ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    // the digit count widens to the unsigned long long that stores the bound
    const unsigned long long capacity_bits =
        (DECIMAL_DOUBLE_DIGIT_BITS * (unsigned long long)request->digit_count) + tail_bits;
    const unsigned long long capacity_limbs = capacity_bits / DECIMAL_DOUBLE_LIMB_BITS;
    if (!DECIMAL_DOUBLE_CHECK(capacity_limbs <= ((~(embed_word)0) / sizeof(embed_u32)), request, error,
                              ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    // the code above bounded the capacity below MMGR_WORD_MAX over the limb size. It narrows to embed_word exactly
    // the limbs end with this call: a cell of the temporary tier
    DecimalDoubleWork work = {.limb = (embed_u32 *)platform_cell_taken((embed_word)capacity_limbs * sizeof(embed_u32),
                                                                       platform_place_g_program_owner,
                                                                       PLATFORM_TIER_TEMPORARY),
                              .capacity = (embed_word)capacity_limbs,
                              .used = 0u};
    if (!DECIMAL_DOUBLE_CHECK(work.limb != NULL, &work, error, ENGINE_ERROR_RESOURCE))
    {
        return 0;
    }
    const int expanded = decimal_double_expand_work(request, &work);
    platform_cell_released(work.limb, platform_place_g_program_owner);
    return expanded;
}

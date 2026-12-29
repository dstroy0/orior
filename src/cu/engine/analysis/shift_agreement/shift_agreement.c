// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#include "shift_agreement.h"
#include "platform/platform.h"
#include "memoria_operor/memoria_operor.h"

_Static_assert(EMBED_SIZEOF(unsigned int) == 4u, "shift_agreement: unsigned int must be 32 bits, a residue");
_Static_assert(EMBED_SIZEOF(unsigned long long) == 8u,
               "shift_agreement: unsigned long long must be 64 bits, a product");

static unsigned int agreement_power(unsigned int base, unsigned long long exponent)
{
    unsigned long long result = 1ULL;
    unsigned long long square = (unsigned long long)base;
    while (exponent != 0ULL)
    {
        if ((exponent & 1ULL) != 0ULL)
        {
            result = (result * square) % SHIFT_AGREEMENT_PRIME;
        }
        square = (square * square) % SHIFT_AGREEMENT_PRIME;
        exponent >>= 1u;
    }
    return (unsigned int)result;
}

static unsigned int agreement_power_of_two(unsigned long long value)
{
    unsigned long long power = 1ULL;
    while (power < value)
    {
        power <<= 1u;
    }
    return (unsigned int)power;
}

static void agreement_transform_axis(unsigned int *values, embed_word total, unsigned int length, embed_word stride,
                                     int inverse)
{
    if (length < 2u)
    {
        return;
    }
    embed_word logarithm = 0u;
    while ((1u << logarithm) < length)
    {
        logarithm += 1u;
    }
    const embed_word span = (embed_word)length * stride;
    for (embed_word line = 0u; line < total; line += 1u)
    {
        if ((line % span) >= stride)
        {
            continue;
        }
        for (unsigned int position = 0u; position < length; position += 1u)
        {
            unsigned int reversed = 0u;
            for (embed_word bit = 0u; bit < logarithm; bit += 1u)
            {
                reversed |= ((position >> bit) & 1u) << (logarithm - 1u - bit);
            }
            if (position < reversed)
            {
                const unsigned int temporary = values[line + ((embed_word)position * stride)];
                values[line + ((embed_word)position * stride)] = values[line + ((embed_word)reversed * stride)];
                values[line + ((embed_word)reversed * stride)] = temporary;
            }
        }
        for (unsigned int size = 2u; size <= length; size <<= 1u)
        {
            unsigned int root = agreement_power(3u, (SHIFT_AGREEMENT_PRIME - 1u) / size);
            if (inverse != 0)
            {
                root = agreement_power(root, SHIFT_AGREEMENT_PRIME - 2u);
            }
            const unsigned int half = size / 2u;
            for (unsigned int start = 0u; start < length; start += size)
            {
                unsigned long long factor = 1ULL;
                for (unsigned int offset = 0u; offset < half; offset += 1u)
                {
                    const embed_word near = line + ((embed_word)(start + offset) * stride);
                    const embed_word far = line + ((embed_word)(start + offset + half) * stride);
                    const unsigned long long upper = (unsigned long long)values[near];
                    const unsigned long long lower = ((unsigned long long)values[far] * factor) % SHIFT_AGREEMENT_PRIME;
                    values[near] = (unsigned int)((upper + lower) % SHIFT_AGREEMENT_PRIME);
                    values[far] = (unsigned int)((upper + SHIFT_AGREEMENT_PRIME - lower) % SHIFT_AGREEMENT_PRIME);
                    factor = (factor * (unsigned long long)root) % SHIFT_AGREEMENT_PRIME;
                }
            }
        }
        if (inverse != 0)
        {
            const unsigned long long scale = (unsigned long long)agreement_power(length, SHIFT_AGREEMENT_PRIME - 2u);
            for (unsigned int position = 0u; position < length; position += 1u)
            {
                const embed_word at = line + ((embed_word)position * stride);
                values[at] = (unsigned int)(((unsigned long long)values[at] * scale) % SHIFT_AGREEMENT_PRIME);
            }
        }
    }
}

#define AGREEMENT_CHECK(condition_, evacaddr_, error_, type_)                                                          \
    engine_error_check((condition_), (type_), ENGINE_MODULE_SHIFT_AGREEMENT, (unsigned int)__LINE__,                   \
                       (const void *)(evacaddr_), (error_))

long shift_agreement_host(ShiftAgreementRequest *args)
{
    if (args == EMBED_NULL)
    {
        return SHIFT_AGREEMENT_ERROR;
    }
    if (!AGREEMENT_CHECK((args->before != EMBED_NULL) && (args->after != EMBED_NULL) && (args->axes != 0u) &&
                             (args->axes <= SHIFT_AGREEMENT_AXES),
                         args, args->error, ENGINE_ERROR_REQUEST))
    {
        return SHIFT_AGREEMENT_ERROR;
    }
    unsigned long long voxels = 1ULL;
    unsigned long long padded_total = 1ULL;
    unsigned int padded[SHIFT_AGREEMENT_AXES];
    for (unsigned int axis = 0u; axis < args->axes; axis += 1u)
    {
        if (!AGREEMENT_CHECK((args->extents[axis] != 0u) &&
                                 (args->extents[axis] <= (SHIFT_AGREEMENT_LONGEST_AXIS / 2u)),
                             args->extents, args->error, ENGINE_ERROR_REQUEST))
        {
            return SHIFT_AGREEMENT_ERROR;
        }
        voxels *= (unsigned long long)args->extents[axis];
        padded[axis] = agreement_power_of_two((2ULL * (unsigned long long)args->extents[axis]) - 1ULL);
        padded_total *= (unsigned long long)padded[axis];
        if (!AGREEMENT_CHECK((voxels < (unsigned long long)SHIFT_AGREEMENT_PRIME) && (padded_total <= 0x7FFFFFFFULL),
                             args->extents, args->error, ENGINE_ERROR_REQUEST))
        {
            return SHIFT_AGREEMENT_ERROR;
        }
    }
    const embed_word total = (embed_word)padded_total;
    const embed_word count = (embed_word)voxels;
    unsigned int *const reflected = (unsigned int *)platform_cell_cleared(
        (unsigned long long)(total), (unsigned long long)(EMBED_SIZEOF(unsigned int)),
        (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const moved = (unsigned int *)platform_cell_cleared(
        (unsigned long long)(total), (unsigned long long)(EMBED_SIZEOF(unsigned int)),
        (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    if (!AGREEMENT_CHECK((reflected != EMBED_NULL) && (moved != EMBED_NULL), args, args->error, ENGINE_ERROR_RESOURCE))
    {
        platform_cell_released(reflected, (unsigned int)platform_place_g_engine_owner);
        platform_cell_released(moved, (unsigned int)platform_place_g_engine_owner);
        return SHIFT_AGREEMENT_ERROR;
    }

    for (embed_word position = 0u; position < count; position += 1u)
    {
        const unsigned long long bit = 1ULL << (position % 64u);
        const int in_before = (args->before[position / 64u] & bit) != 0ULL;
        const int in_after = (args->after[position / 64u] & bit) != 0ULL;
        if ((in_before == 0) && (in_after == 0))
        {
            continue;
        }
        embed_word rest = position;
        embed_word direct = 0u;
        embed_word negated = 0u;
        for (unsigned int axis = args->axes; axis > 0u; axis -= 1u)
        {
            const embed_word coordinate = rest % args->extents[axis - 1u];
            rest /= args->extents[axis - 1u];
            embed_word stride = 1u;
            for (unsigned int later = axis; later < args->axes; later += 1u)
            {
                stride *= padded[later];
            }
            direct += coordinate * stride;
            negated += ((padded[axis - 1u] - coordinate) % padded[axis - 1u]) * stride;
        }
        if (in_before != 0)
        {
            reflected[negated] = 1u;
        }
        if (in_after != 0)
        {
            moved[direct] = 1u;
        }
    }

    embed_word stride = total;
    for (unsigned int axis = 0u; axis < args->axes; axis += 1u)
    {
        stride /= padded[axis];
        agreement_transform_axis(reflected, total, padded[axis], stride, 0);
        agreement_transform_axis(moved, total, padded[axis], stride, 0);
    }
    for (embed_word at = 0u; at < total; at += 1u)
    {
        reflected[at] =
            (unsigned int)(((unsigned long long)reflected[at] * (unsigned long long)moved[at]) % SHIFT_AGREEMENT_PRIME);
    }
    stride = total;
    for (unsigned int axis = 0u; axis < args->axes; axis += 1u)
    {
        stride /= padded[axis];
        agreement_transform_axis(reflected, total, padded[axis], stride, 1);
    }

    embed_word best = 0u;
    unsigned long long best_length = 0xFFFFFFFFFFFFFFFFULL;
    for (embed_word at = 0u; at < total; at += 1u)
    {
        if (reflected[at] < reflected[best])
        {
            continue;
        }
        embed_word rest = at;
        unsigned long long length = 0ULL;
        for (unsigned int axis = args->axes; axis > 0u; axis -= 1u)
        {
            const long long coordinate = (long long)(rest % padded[axis - 1u]);
            rest /= padded[axis - 1u];
            const long long lag = (coordinate < (long long)(padded[axis - 1u] / 2u))
                                      ? coordinate
                                      : (coordinate - (long long)padded[axis - 1u]);
            length += (unsigned long long)args->weights[axis - 1u] * (unsigned long long)(lag * lag);
        }
        if ((reflected[at] > reflected[best]) || (length < best_length))
        {
            best = at;
            best_length = length;
        }
    }

    embed_word rest = best;
    for (unsigned int axis = args->axes; axis > 0u; axis -= 1u)
    {
        const long long coordinate = (long long)(rest % padded[axis - 1u]);
        rest /= padded[axis - 1u];
        args->lag[axis - 1u] =
            (int)((coordinate < (long long)(padded[axis - 1u] / 2u)) ? coordinate
                                                                     : (coordinate - (long long)padded[axis - 1u]));
    }
    for (unsigned int axis = 0u; axis < SHIFT_AGREEMENT_AXES; axis += 1u)
    {
        args->padded[axis] = (axis < args->axes) ? padded[axis] : 0u;
        if (axis >= args->axes)
        {
            args->lag[axis] = 0;
        }
    }
    args->agreement = reflected[best];
    if (args->counts != EMBED_NULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->counts, .src = reflected,
                   .bytes = total * EMBED_SIZEOF(unsigned int));
    }
    platform_cell_released(reflected, (unsigned int)platform_place_g_engine_owner);
    platform_cell_released(moved, (unsigned int)platform_place_g_engine_owner);
    return 0L;
}

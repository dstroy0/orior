// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef RADIX_KEYS_H
#define RADIX_KEYS_H

#include "../../../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"

#ifdef __cplusplus
extern "C"
{
#endif

    static inline int radix_sort_keys(unsigned long long *keys, embed_word count)
    {
        if (count < 2u)
        {
            return 1;
        }
        // the sort's room ends with the sort: a cell of the temporary tier
        unsigned long long *const scratch = (unsigned long long *)platform_cell_taken(
            count * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        if (scratch == EMBED_NULL)
        {
            return 0;
        }
        unsigned long long *source = keys;
        unsigned long long *destination = scratch;
        embed_word histogram[256];
        for (unsigned int shift = 0u; shift < 64u; shift += 8u)
        {
            EMBED_CALL(memor.set, MemoriaCfg, .dst = histogram, .bytes = EMBED_SIZEOF(histogram), .val = 0);
            for (embed_word at = 0u; at < count; at += 1u)
            {
                histogram[(source[at] >> shift) & 0xFFULL] += 1u;
            }
            if (histogram[(source[0] >> shift) & 0xFFULL] == count)
            {
                continue;
            }
            embed_word running = 0u;
            for (unsigned int digit = 0u; digit < 256u; digit += 1u)
            {
                const embed_word here = histogram[digit];
                histogram[digit] = running;
                running += here;
            }
            for (embed_word at = 0u; at < count; at += 1u)
            {
                const embed_word digit = (embed_word)((source[at] >> shift) & 0xFFULL);
                destination[histogram[digit]] = source[at];
                histogram[digit] += 1u;
            }
            unsigned long long *const swapped = source;
            source = destination;
            destination = swapped;
        }
        if (source != keys)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = keys, .src = source,
                       .bytes = count * EMBED_SIZEOF(unsigned long long));
        }
        platform_cell_released(scratch, platform_place_g_program_owner);
        return 1;
    }

    static inline int radix_sort_keyed(unsigned long long *keys, unsigned int *values, embed_word count)
    {
        if (count < 2u)
        {
            return 1;
        }
        // the sort's room ends with the sort: cells of the temporary tier
        unsigned long long *const scratch_keys = (unsigned long long *)platform_cell_taken(
            count * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        unsigned int *const scratch_values = (unsigned int *)platform_cell_taken(
            count * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        if ((scratch_keys == EMBED_NULL) || (scratch_values == EMBED_NULL))
        {
            platform_cell_released(scratch_keys, platform_place_g_program_owner);
            platform_cell_released(scratch_values, platform_place_g_program_owner);
            return 0;
        }
        unsigned long long *source_keys = keys;
        unsigned int *source_values = values;
        unsigned long long *destination_keys = scratch_keys;
        unsigned int *destination_values = scratch_values;
        embed_word histogram[256];
        for (unsigned int shift = 0u; shift < 64u; shift += 8u)
        {
            EMBED_CALL(memor.set, MemoriaCfg, .dst = histogram, .bytes = EMBED_SIZEOF(histogram), .val = 0);
            for (embed_word at = 0u; at < count; at += 1u)
            {
                histogram[(source_keys[at] >> shift) & 0xFFULL] += 1u;
            }
            if (histogram[(source_keys[0] >> shift) & 0xFFULL] == count)
            {
                continue;
            }
            embed_word running = 0u;
            for (unsigned int digit = 0u; digit < 256u; digit += 1u)
            {
                const embed_word here = histogram[digit];
                histogram[digit] = running;
                running += here;
            }
            for (embed_word at = 0u; at < count; at += 1u)
            {
                const embed_word digit = (embed_word)((source_keys[at] >> shift) & 0xFFULL);
                destination_keys[histogram[digit]] = source_keys[at];
                destination_values[histogram[digit]] = source_values[at];
                histogram[digit] += 1u;
            }
            unsigned long long *const swapped_keys = source_keys;
            source_keys = destination_keys;
            destination_keys = swapped_keys;
            unsigned int *const swapped_values = source_values;
            source_values = destination_values;
            destination_values = swapped_values;
        }
        if (source_keys != keys)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = keys, .src = source_keys,
                       .bytes = count * EMBED_SIZEOF(unsigned long long));
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = values, .src = source_values,
                       .bytes = count * EMBED_SIZEOF(unsigned int));
        }
        platform_cell_released(scratch_keys, platform_place_g_program_owner);
        platform_cell_released(scratch_values, platform_place_g_program_owner);
        return 1;
    }

#ifdef __cplusplus
}
#endif

#endif

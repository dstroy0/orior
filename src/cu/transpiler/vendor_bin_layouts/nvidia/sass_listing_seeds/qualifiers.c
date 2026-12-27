// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// qualifiers.c: the bits that tell the operations of one operation key apart, learned over the instructions of the
// compiler's listing (sass_listing_seeds_internal.h). The listing names LDG.E, LDG.E.64 and LDG.E.CONSTANT with one
// key. A qualifier bit is a modifier bit that every instruction of one name holds alike, and two names hold apart. The
// teacher keeps such a seed as a form of its own, and never folds it into an older form of the same answer
#include "../../../../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"
#include "sass_listing_seeds_internal.h"

// the order of two instructions by their operation, then by their place in the listing
static int seed_operation_order(const void *left, const void *right)
{
    const Seed *const one = (const Seed *)left;
    const Seed *const other = (const Seed *)right;
    const embed_iword compared =
        EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->operation, .other = other->operation, .bytes = SEED_OPERATION);
    if (compared != 0)
    {
        return (compared < 0) ? -1 : 1;
    }
    return (one->place < other->place) ? -1 : ((one->place > other->place) ? 1 : 0);
}

// the order of two instructions by their modifiers, then by their place in the listing
static int seed_modifier_order(const void *left, const void *right)
{
    const Seed *const one = (const Seed *)left;
    const Seed *const other = (const Seed *)right;
    if (one->modifiers != other->modifiers)
    {
        return (one->modifiers < other->modifiers) ? -1 : 1;
    }
    return (one->place < other->place) ? -1 : ((one->place > other->place) ? 1 : 0);
}

int seed_qualifiers_learned(Seed *seed, unsigned int count)
{
    if (count < 2u)
    {
        return 1;
    }
    Seed *const spare = (Seed *)platform_cell_cleared(count, EMBED_SIZEOF(Seed), platform_place_g_program_owner,
                                                      PLATFORM_TIER_TEMPORARY);
    if (spare == EMBED_NULL)
    {
        return 0;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = seed, .bytes = EMBED_SIZEOF(Seed), .scratch = spare, .count = count,
                     .order = seed_operation_order);
    const unsigned long long width = SEED_MODIFIER_LAST - SEED_MODIFIER_FIRST + 1u;
    const unsigned long long window = ((1ULL << width) - 1ULL) << SEED_MODIFIER_FIRST;
    // Each operation gives the bits that all its instructions hold as 1 and those that none holds as 1. A bit is a
    // qualifier where each operation holds it alike, one holds it as 1 and another as 0
    unsigned long long alike = window & ~seed[0].fields.named_high;
    unsigned long long seen_set = 0ULL;
    unsigned long long seen_clear = 0ULL;
    unsigned int operations = 0u;
    for (unsigned int first = 0u; first < count;)
    {
        unsigned int last = first + 1u;
        unsigned long long all_set = seed[first].high;
        unsigned long long any_set = seed[first].high;
        while ((last < count) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = seed[first].operation,
                                             .other = seed[last].operation, .bytes = SEED_OPERATION) == 0))
        {
            all_set &= seed[last].high;
            any_set |= seed[last].high;
            last += 1u;
        }
        if (seed[first].operation[0] != '\0')
        {
            alike &= ~(all_set ^ any_set);
            seen_set |= all_set;
            seen_clear |= ~any_set;
            operations += 1u;
        }
        first = last;
    }
    const unsigned long long qualifier = (operations < 2u) ? 0ULL : (alike & seen_set & seen_clear);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        seed[at].fields.qualifier_low = 0ULL;
        seed[at].fields.qualifier_high = qualifier;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = seed, .bytes = EMBED_SIZEOF(Seed), .scratch = spare, .count = count,
                     .order = seed_modifier_order);
    platform_cell_released(spare, platform_place_g_program_owner);
    return 1;
}

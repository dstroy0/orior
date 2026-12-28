// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// pcg64.c: the seed sequence, the step of the state and the draws below a bound
#include "pcg64.h"
#include "base/arith/arith.h"
#include "pcg64_normal_tables.h"

// the constants of SeedSequence
#define SEED_POOL 4u
#define SEED_WORDS 8u
#define SEED_ENTER 0x43B0D7E5u
#define SEED_ENTER_BY 0x931E8875u
#define SEED_LEAVE 0x8B51F9DDu
#define SEED_LEAVE_BY 0x58F38DEDu
#define SEED_MIX_LEFT 0xCA01F9DDu
#define SEED_MIX_RIGHT 0x4973F715u

// the multiplier of the state, 128 bits
#define PCG64_BY_HIGH 0x2360ED051FC65DA4ULL
#define PCG64_BY_LOW 0x4385DF649FCCF645ULL

// numpy shuffles a whole population above the first bound where the size is above a fiftieth of it. Else it draws by
// the method of Floyd (1987)
#define PCG64_POPULATION_LEAST 10000u
#define PCG64_POPULATION_PER_SIZE 50u

// a word through the hash of the seed sequence. Each call moves the constant on
static embed_u32 pcg64_hashed(embed_u32 word, embed_u32 *constant, embed_u32 by)
{
    word ^= *constant;
    *constant *= by;
    word *= *constant;
    return word ^ (word >> 16u);
}

// the upper 64 bits of a product of two words of 64 bits, from the products of their halves
static embed_u64 pcg64_product_high(embed_u64 one, embed_u64 other)
{
    const embed_u64 one_low = one & 0xFFFFFFFFULL;
    const embed_u64 one_high = one >> 32u;
    const embed_u64 other_low = other & 0xFFFFFFFFULL;
    const embed_u64 other_high = other >> 32u;
    const embed_u64 cross = (one_high * other_low) + ((one_low * other_low) >> 32u);
    const embed_u64 middle = (one_low * other_high) + (cross & 0xFFFFFFFFULL);
    return (one_high * other_high) + (cross >> 32u) + (middle >> 32u);
}

static void pcg64_added(Pcg64 *draw, embed_u64 high, embed_u64 low)
{
    draw->state_low += low;
    draw->state_high += high + ((draw->state_low < low) ? 1ULL : 0ULL);
}

// the state times the multiplier, and the increment on it, modulo 2 to the 128
static void pcg64_stepped(Pcg64 *draw)
{
    const embed_u64 high = pcg64_product_high(draw->state_low, PCG64_BY_LOW) + (draw->state_high * PCG64_BY_LOW) +
                           (draw->state_low * PCG64_BY_HIGH);
    draw->state_low *= PCG64_BY_LOW;
    draw->state_high = high;
    pcg64_added(draw, draw->step_high, draw->step_low);
}

void pcg64_seeded(Pcg64 *draw, embed_u32 seed)
{
    embed_u32 pool[SEED_POOL];
    embed_u32 words[SEED_WORDS];
    embed_u64 halves[SEED_WORDS / 2u];
    embed_u32 constant = SEED_ENTER;
    for (unsigned int at = 0u; at < SEED_POOL; at += 1u)
    {
        pool[at] = pcg64_hashed((at == 0u) ? seed : 0u, &constant, SEED_ENTER_BY);
    }
    for (unsigned int from = 0u; from < SEED_POOL; from += 1u)
    {
        for (unsigned int to = 0u; to < SEED_POOL; to += 1u)
        {
            if (from != to)
            {
                const embed_u32 mixed =
                    (SEED_MIX_LEFT * pool[to]) - (SEED_MIX_RIGHT * pcg64_hashed(pool[from], &constant, SEED_ENTER_BY));
                pool[to] = mixed ^ (mixed >> 16u);
            }
        }
    }
    constant = SEED_LEAVE;
    for (unsigned int at = 0u; at < SEED_WORDS; at += 1u)
    {
        words[at] = pcg64_hashed(pool[at % SEED_POOL], &constant, SEED_LEAVE_BY);
    }
    for (unsigned int at = 0u; at < (SEED_WORDS / 2u); at += 1u)
    {
        halves[at] = ((embed_u64)words[(2u * at) + 1u] << 32u) | words[2u * at];
    }
    *draw = (Pcg64){.step_high = (halves[2] << 1u) | (halves[3] >> 63u), .step_low = (halves[3] << 1u) | 1ULL};
    pcg64_stepped(draw);
    pcg64_added(draw, halves[0], halves[1]);
    pcg64_stepped(draw);
}

embed_u64 pcg64_word(Pcg64 *draw)
{
    pcg64_stepped(draw);
    const embed_u64 folded = draw->state_high ^ draw->state_low;
    const embed_u64 turn = draw->state_high >> 58u;
    return (folded >> turn) | (folded << ((64ULL - turn) & 63ULL));
}

embed_u32 pcg64_half(Pcg64 *draw)
{
    if (draw->spare_held)
    {
        draw->spare_held = 0;
        return draw->spare;
    }
    const embed_u64 word = pcg64_word(draw);
    draw->spare_held = 1;
    draw->spare = (embed_u32)(word >> 32u);
    return (embed_u32)(word & 0xFFFFFFFFULL);
}

embed_u32 pcg64_to(Pcg64 *draw, embed_u32 most)
{
    if (most == 0u)
    {
        return 0u;
    }
    if (most == 0xFFFFFFFFu)
    {
        return pcg64_half(draw);
    }
    const embed_u32 bound = most + 1u;
    embed_u64 product = (embed_u64)pcg64_half(draw) * bound;
    if ((embed_u32)product < bound)
    {
        const embed_u32 threshold = (0xFFFFFFFFu - most) % bound;
        while ((embed_u32)product < threshold)
        {
            product = (embed_u64)pcg64_half(draw) * bound;
        }
    }
    return (embed_u32)(product >> 32u);
}

static void pcg64_exchanged(unsigned int *values, unsigned int one, unsigned int other)
{
    const unsigned int held = values[one];
    values[one] = values[other];
    values[other] = held;
}

void pcg64_shuffled(Pcg64 *draw, unsigned int *values, unsigned int count)
{
    for (unsigned int at = count; at > 1u; at -= 1u)
    {
        const embed_u32 most = at - 1u;
        // every bit from the highest one of the bound down
        embed_u32 mask = most;
        for (unsigned int shift = 1u; shift < 32u; shift *= 2u)
        {
            mask |= mask >> shift;
        }
        embed_u32 other = pcg64_half(draw) & mask;
        while (other > most)
        {
            other = pcg64_half(draw) & mask;
        }
        pcg64_exchanged(values, most, other);
    }
}

double pcg64_unit(Pcg64 *draw)
{
    // the upper 53 bits of a word over 2 to the 53
    return (double)(pcg64_word(draw) >> 11u) * (1.0 / 9007199254740992.0);
}

// a place past the edge of the last layer, by the method of Marsaglia (1964)
static double pcg64_normal_tail(Pcg64 *draw)
{
    double across = 0.0;
    double down = 0.0;
    do
    {
        across = -arith_log1p(-pcg64_unit(draw)) / PCG64_NORMAL_EDGE;
        down = -arith_log1p(-pcg64_unit(draw));
    } while ((down + down) <= (across * across));
    return PCG64_NORMAL_EDGE + across;
}

double pcg64_normal(Pcg64 *draw)
{
    for (;;)
    {
        const embed_u64 word = pcg64_word(draw);
        const unsigned int at = (unsigned int)(word & 0xFFULL);
        const embed_u64 number = (word >> 9u) & 0x000FFFFFFFFFFFFFULL;
        const Pcg64NormalLayer *const layer = &s_pcg64_normal_layers[at];
        const double place = (double)number * layer->scale;
        const double value = ((word & 0x100ULL) != 0ULL) ? -place : place;
        if (number < layer->inside)
        {
            return value;
        }
        if (at == 0u)
        {
            const double past = pcg64_normal_tail(draw);
            return (((number >> 8u) & 1ULL) != 0ULL) ? -past : past;
        }
        const double above = s_pcg64_normal_layers[at - 1u].height - layer->height;
        if (((above * pcg64_unit(draw)) + layer->height) < arith_exp(-0.5 * value * value))
        {
            return value;
        }
    }
}

// The method of Floyd. `marks` has a 1 at each place that the walk took. A place that comes again gives the last one of
// the walk in its stead
static void pcg64_floyd(Pcg64 *draw, unsigned int population, unsigned int size, unsigned int *marks,
                        unsigned int *drawn)
{
    for (unsigned int at = 0u; at < population; at += 1u)
    {
        marks[at] = 0u;
    }
    for (unsigned int at = 0u; at < size; at += 1u)
    {
        const unsigned int last = (population - size) + at;
        const unsigned int place = pcg64_to(draw, last);
        drawn[at] = (marks[place] != 0u) ? last : place;
        marks[drawn[at]] = 1u;
    }
    for (unsigned int at = size; at > 1u; at -= 1u)
    {
        pcg64_exchanged(drawn, at - 1u, pcg64_to(draw, at - 1u));
    }
}

unsigned int *pcg64_chosen(Pcg64 *draw, unsigned int population, unsigned int size, unsigned int *places)
{
    if (size > population)
    {
        return EMBED_NULL;
    }
    if ((population <= PCG64_POPULATION_LEAST) || (size <= (population / PCG64_POPULATION_PER_SIZE)))
    {
        pcg64_floyd(draw, population, size, places, &places[population]);
        return &places[population];
    }
    for (unsigned int at = 0u; at < population; at += 1u)
    {
        places[at] = at;
    }
    const unsigned int kept = population - size;
    for (unsigned int at = population; at > ((kept > 1u) ? kept : 1u); at -= 1u)
    {
        pcg64_exchanged(places, at - 1u, pcg64_to(draw, at - 1u));
    }
    return &places[kept];
}

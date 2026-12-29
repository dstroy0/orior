// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// fourier.c: the butterflies of a power of two, and the chirp that brings each other length to one
#include "fourier.h"
#include "base/arith/arith.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

#define FOURIER_PI 3.14159265358979323846

static FourierValue fourier_product(FourierValue one, FourierValue other)
{
    return (FourierValue){.real = (one.real * other.real) - (one.imaginary * other.imaginary),
                          .imaginary = (one.real * other.imaginary) + (one.imaginary * other.real)};
}

// e to the -i pi `part` / `whole`. The quarter turns come off in whole numbers, and the rest folds to an eighth of a
// turn or less. The sine of half of that has no error past its last bits, and it gives both values
static FourierValue fourier_turn(unsigned long long part, unsigned int whole)
{
    const unsigned long long quarters = (2ULL * part) / whole;
    const unsigned long long rest = (2ULL * part) - (quarters * whole);
    const int folded = (2ULL * rest) > whole;
    const double half = (FOURIER_PI * (double)(folded ? (whole - rest) : rest)) / (4.0 * (double)whole);
    const double sine = 2.0 * arith_sin(half) * arith_cos(half);
    const double cosine = 1.0 - (2.0 * arith_sin(half) * arith_sin(half));
    const FourierValue turn = {.real = folded ? sine : cosine, .imaginary = folded ? -cosine : -sine};
    switch (quarters % 4ULL)
    {
    case 1ULL:
        return (FourierValue){.real = turn.imaginary, .imaginary = -turn.real};
    case 2ULL:
        return (FourierValue){.real = -turn.real, .imaginary = -turn.imaginary};
    case 3ULL:
        return (FourierValue){.real = -turn.imaginary, .imaginary = turn.real};
    default:
        return turn;
    }
}

// The transform of `whole` values in place, with the sign of the plan. The values first go to the order of their places
// with the bits turned round
static void fourier_butterflies(const FourierPlan *plan, FourierValue *values)
{
    const unsigned int whole = plan->whole;
    unsigned int turned = 0u;
    for (unsigned int at = 1u; at < whole; at += 1u)
    {
        unsigned int bit = whole >> 1u;
        while ((turned & bit) != 0u)
        {
            turned ^= bit;
            bit >>= 1u;
        }
        turned |= bit;
        if (at < turned)
        {
            const FourierValue held = values[at];
            values[at] = values[turned];
            values[turned] = held;
        }
    }
    for (unsigned int half = 1u; half < whole; half *= 2u)
    {
        const unsigned int step = whole / (2u * half);
        for (unsigned int start = 0u; start < whole; start += 2u * half)
        {
            for (unsigned int at = 0u; at < half; at += 1u)
            {
                FourierValue *const one = &values[start + at];
                FourierValue *const other = &values[start + at + half];
                const FourierValue part = fourier_product(*other, plan->turns[at * step]);
                *other = (FourierValue){.real = one->real - part.real, .imaginary = one->imaginary - part.imaginary};
                *one = (FourierValue){.real = one->real + part.real, .imaginary = one->imaginary + part.imaginary};
            }
        }
    }
}

int fourier_planned(unsigned int count, unsigned int place, FourierPlan *plan)
{
    *plan = (FourierPlan){.count = count, .place = place};
    if ((count == 0u) || (count > FOURIER_MOST))
    {
        return 0;
    }
    const int power = (count & (count - 1u)) == 0u;
    plan->whole = 1u;
    while (plan->whole < (power ? count : ((2u * count) - 1u)))
    {
        plan->whole *= 2u;
    }
    const unsigned long long turns = (plan->whole / 2u) + 1ULL;
    const unsigned long long room = turns + count + (power ? 0ULL : ((unsigned long long)count + (2ULL * plan->whole)));
    // The tables last as long as the plan, past this call: the persistent tier
    FourierValue *const cell =
        (FourierValue *)platform_cell_cleared(room, EMBED_SIZEOF(FourierValue), place, PLATFORM_TIER_PERSISTENT);
    plan->turns = cell;
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    for (unsigned int at = 0u; at < (plan->whole / 2u); at += 1u)
    {
        plan->turns[at] = fourier_turn(2ULL * at, plan->whole);
    }
    plan->row = &cell[turns];
    if (power)
    {
        return 1;
    }
    plan->chirp = &plan->row[count];
    plan->kernel = &plan->chirp[count];
    plan->line = &plan->kernel[plan->whole];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // the square of the place, less whole turns, as a large angle loses its last digits
        plan->chirp[at] = fourier_turn(((unsigned long long)at * at) % (2ULL * count), count);
        const FourierValue back = {.real = plan->chirp[at].real, .imaginary = -plan->chirp[at].imaginary};
        plan->kernel[at] = back;
        plan->kernel[(at == 0u) ? 0u : (plan->whole - at)] = back;
    }
    fourier_butterflies(plan, plan->kernel);
    return 1;
}

void fourier_released(FourierPlan *plan)
{
    platform_cell_released(plan->turns, plan->place);
    *plan = (FourierPlan){.place = plan->place};
}

// the values times the chirp, in a convolution with its kernel, and times the chirp again
static void fourier_chirped(const FourierPlan *plan, FourierValue *values)
{
    FourierValue *const line = plan->line;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = line, .bytes = (embed_word)plan->whole * EMBED_SIZEOF(FourierValue),
               .val = 0u);
    for (unsigned int at = 0u; at < plan->count; at += 1u)
    {
        line[at] = fourier_product(values[at], plan->chirp[at]);
    }
    fourier_butterflies(plan, line);
    for (unsigned int at = 0u; at < plan->whole; at += 1u)
    {
        // the conjugate of the product, as the transform of a conjugate is the inverse one
        const FourierValue both = fourier_product(line[at], plan->kernel[at]);
        line[at] = (FourierValue){.real = both.real, .imaginary = -both.imaginary};
    }
    fourier_butterflies(plan, line);
    for (unsigned int at = 0u; at < plan->count; at += 1u)
    {
        const FourierValue back = {.real = line[at].real / (double)plan->whole,
                                   .imaginary = -line[at].imaginary / (double)plan->whole};
        values[at] = fourier_product(back, plan->chirp[at]);
    }
}

void fourier_line(const FourierPlan *plan, FourierValue *values, int inverse)
{
    for (unsigned int at = 0u; inverse && (at < plan->count); at += 1u)
    {
        values[at].imaginary = -values[at].imaginary;
    }
    if (plan->chirp != EMBED_NULL)
    {
        fourier_chirped(plan, values);
    }
    else
    {
        fourier_butterflies(plan, values);
    }
    for (unsigned int at = 0u; inverse && (at < plan->count); at += 1u)
    {
        values[at] = (FourierValue){.real = values[at].real / (double)plan->count,
                                    .imaginary = -values[at].imaginary / (double)plan->count};
    }
}

// the transform of the values at each `step`th place
static void fourier_axis(const FourierPlan *plan, FourierValue *values, unsigned long long step, int inverse)
{
    for (unsigned int at = 0u; at < plan->count; at += 1u)
    {
        plan->row[at] = values[at * step];
    }
    fourier_line(plan, plan->row, inverse);
    for (unsigned int at = 0u; at < plan->count; at += 1u)
    {
        values[at * step] = plan->row[at];
    }
}

void fourier_set(const FourierPlan *plan, FourierValue *values, unsigned int dims, int inverse)
{
    unsigned long long size = 1ULL;
    for (unsigned int axis = 0u; axis < dims; axis += 1u)
    {
        size *= plan->count;
    }
    unsigned long long step = 1ULL;
    for (unsigned int axis = 0u; axis < dims; axis += 1u)
    {
        const unsigned long long wide = step * plan->count;
        for (unsigned long long block = 0ULL; block < size; block += wide)
        {
            for (unsigned long long first = 0ULL; first < step; first += 1ULL)
            {
                fourier_axis(plan, &values[block + first], step, inverse);
            }
        }
        step = wide;
    }
}

void fourier_plane(const FourierPlan *down, const FourierPlan *across, FourierValue *values, int inverse)
{
    for (unsigned long long row = 0ULL; row < down->count; row += 1ULL)
    {
        fourier_line(across, &values[row * across->count], inverse);
    }
    for (unsigned long long column = 0ULL; column < across->count; column += 1ULL)
    {
        fourier_axis(down, &values[column], across->count, inverse);
    }
}

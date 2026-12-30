// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// space_curve.c: each cell goes in a table at its place on the curve. One walk of the table then gives the cells in
// order
#include "space_curve.h"
#include "platform/platform.h"

// the bits of a coordinate below `side`
static unsigned int space_curve_bits(unsigned int side)
{
    unsigned int bits = 0u;
    while ((side - 1u) >> bits)
    {
        bits += 1u;
    }
    return bits;
}

// The coordinates of a cell turned for the curve of Hilbert, in place. Each step turns the corner below it to face the
// one that the curve comes from
static void space_curve_turned(unsigned int *cell, unsigned int dims, unsigned int top)
{
    for (unsigned int step = top; step > 1u; step >>= 1u)
    {
        const unsigned int mask = step - 1u;
        for (unsigned int axis = 0u; axis < dims; axis += 1u)
        {
            const unsigned int carried = (cell[0] ^ cell[axis]) & mask;
            if ((cell[axis] & step) != 0u)
            {
                cell[0] ^= mask;
            }
            else
            {
                cell[0] ^= carried;
                cell[axis] ^= carried;
            }
        }
    }
    for (unsigned int axis = 1u; axis < dims; axis += 1u)
    {
        cell[axis] ^= cell[axis - 1u];
    }
    unsigned int trailing = 0u;
    for (unsigned int step = top; step > 1u; step >>= 1u)
    {
        trailing ^= ((cell[dims - 1u] & step) != 0u) ? (step - 1u) : 0u;
    }
    for (unsigned int axis = 0u; axis < dims; axis += 1u)
    {
        cell[axis] ^= trailing;
    }
}

int space_curve_ordered(const SpaceCurveCfg *args)
{
    if ((args->side < 2u) || (args->dims == 0u) || (args->dims > SPACE_CURVE_DIMS_MOST) ||
        ((space_curve_bits(args->side) * args->dims) > SPACE_CURVE_BITS_MOST))
    {
        return 0;
    }
    const unsigned int bits = space_curve_bits(args->side);
    const unsigned int places = 1u << (bits * args->dims);
    unsigned int count = 1u;
    for (unsigned int axis = 0u; axis < args->dims; axis += 1u)
    {
        count *= args->side;
    }
    // A cell in the table is its place in the set and one more, as 0 is a place with no cell. The table goes back at
    // the end of this call: the temporary tier
    unsigned int *const table =
        (unsigned int *)platform_cell_cleared(places, EMBED_SIZEOF(unsigned int), args->place, PLATFORM_TIER_TEMPORARY);
    if (table == EMBED_NULL)
    {
        return 0;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        unsigned int cell[SPACE_CURVE_DIMS_MOST];
        unsigned int left = at;
        unsigned int index = 0u;
        for (unsigned int axis = args->dims; axis > 0u; axis -= 1u)
        {
            cell[axis - 1u] = left % args->side;
            left /= args->side;
        }
        // a side of one cell has no bit, and its curve no turn
        if ((args->curve == SPACE_CURVE_HILBERT) && (bits != 0u))
        {
            space_curve_turned(cell, args->dims, 1u << (bits - 1u));
        }
        for (unsigned int bit = 0u; bit < bits; bit += 1u)
        {
            for (unsigned int axis = 0u; axis < args->dims; axis += 1u)
            {
                // the first axis has the lowest bit of the interleaved curve, and the highest one of the other
                const unsigned int to = (args->curve == SPACE_CURVE_HILBERT) ? (args->dims - 1u - axis) : axis;
                index |= ((cell[axis] >> bit) & 1u) << ((bit * args->dims) + to);
            }
        }
        table[index] = at + 1u;
    }
    unsigned int held = 0u;
    for (unsigned int at = 0u; at < places; at += 1u)
    {
        if (table[at] != 0u)
        {
            args->order[held] = table[at] - 1u;
            held += 1u;
        }
    }
    platform_cell_released(table, args->place);
    return held == count;
}

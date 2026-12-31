// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// share_row.c: the distances from the sums of the products of two rows. One pass over the counts gives each sum, and
// the exact integers then carry the wholes
#include "share_row.h"

static int share_ok(OriorExactStatus status)
{
    return status == ORIOR_EXACT_OK;
}

static OriorExactInteger share_integer(unsigned long long value)
{
    OriorExactInteger made;
    orior_exact_zero(&made);
    // Explicit casts give each limb its 32 bits of the value
    made.limb[0] = (embed_u32)(value & 0xFFFFFFFFULL);
    made.limb[1] = (embed_u32)(value >> 32u);
    made.sign = (value != 0ULL) ? 1 : 0;
    return made;
}

// the sum of the products of the counts of two rows
static unsigned long long share_products(const ShareRow *one, const ShareRow *other, unsigned int width)
{
    unsigned long long sum = 0ULL;
    for (unsigned int at = 0u; at < width; at += 1u)
    {
        sum += (unsigned long long)one->counts[at] * other->counts[at];
    }
    return sum;
}

// `sum` plus or less `value` times `one` times `other`, into `sum`. `sign` is 1 or -1. 1, or 0 past the width
static int share_added(OriorExactInteger *sum, int sign, const OriorExactInteger *value, const OriorExactInteger *one,
                       const OriorExactInteger *other)
{
    OriorExactInteger first;
    OriorExactInteger term;
    const int ok =
        share_ok(orior_exact_multiply(value, one, &first)) && share_ok(orior_exact_multiply(&first, other, &term));
    term.sign = ok ? (sign * term.sign) : 0;
    return ok && share_ok(orior_exact_add(sum, &term, sum));
}

int share_row_squared(const ShareRow *one, const ShareRow *other, unsigned int width, ExactRational *squared)
{
    if ((one->whole == 0u) || (other->whole == 0u))
    {
        return 0;
    }
    // a / A less b / B is (a B - b A) / (A B). The sum of the squares needs the three sums of products alone
    const OriorExactInteger wholes[2] = {share_integer(one->whole), share_integer(other->whole)};
    const OriorExactInteger ones = share_integer(share_products(one, one, width));
    const OriorExactInteger both = share_integer(share_products(one, other, width));
    const OriorExactInteger others = share_integer(share_products(other, other, width));
    ExactRational part = exact_rational(0LL, 1LL);
    ExactRational whole = exact_rational(0LL, 1LL);
    const OriorExactInteger unit = share_integer(1ULL);
    OriorExactInteger product;
    return share_added(&part.part, 1, &ones, &wholes[1], &wholes[1]) &&
           share_added(&part.part, -1, &both, &wholes[0], &wholes[1]) &&
           share_added(&part.part, -1, &both, &wholes[0], &wholes[1]) &&
           share_added(&part.part, 1, &others, &wholes[0], &wholes[0]) &&
           share_ok(orior_exact_multiply(&wholes[0], &wholes[1], &product)) &&
           share_added(&whole.part, 1, &unit, &product, &product) && exact_rational_quotient(&part, &whole, squared);
}

int share_row_distance(const ShareRow *one, const ShareRow *other, unsigned int width, unsigned int bits,
                       ExactBounds *distance)
{
    ExactRational squared;
    return share_row_squared(one, other, width, &squared) &&
           (exact_bounds_root(&squared.part, &squared.whole, bits, distance) == EXACT_BOUNDS_MADE);
}

unsigned int share_row_nearest(const ShareRow *rows, unsigned int row_count, unsigned int width, unsigned int row)
{
    unsigned int nearest = row_count;
    ExactRational least = exact_rational(0LL, 1LL);
    for (unsigned int other = 0u; other < row_count; other += 1u)
    {
        ExactRational squared;
        if (other == row)
        {
            continue;
        }
        if (!share_row_squared(&rows[row], &rows[other], width, &squared))
        {
            return row_count;
        }
        if ((nearest == row_count) || (exact_rational_order(&squared, &least) < 0))
        {
            nearest = other;
            least = squared;
        }
    }
    return nearest;
}

// What the search holds of a label: the count of its rows and the common whole of them. `square` is the sum of the
// products of each two of its rows, both over that whole
typedef struct
{
    unsigned int held;
    OriorExactInteger whole;
    OriorExactInteger square;
} ShareLabel;

// The square of the distance of a row to the mean of a label, over the square of the own whole of the row. All labels
// of one row have that square, and their order does not need it
typedef struct
{
    int held;
    OriorExactInteger part;
    OriorExactInteger whole;
} ShareApart;

// the cells of one search. `products` holds the sum of products of each two rows. `scales` holds the common whole of
// the label of a row over its own whole
typedef struct
{
    unsigned long long *products;
    OriorExactInteger *scales;
    ShareLabel *labels;
    ShareApart *aparts;
} ShareRoom;

// The sum over the rows of `label` of the products with `row`, each over the common whole of the label. The row itself
// is not in it. 1, or 0 past the width
static int share_crossed(const ShareRowLeaveCfg *args, const ShareRoom *room, unsigned int row, unsigned int label,
                         OriorExactInteger *sum)
{
    const OriorExactInteger unit = share_integer(1ULL);
    int ok = 1;
    orior_exact_zero(sum);
    for (unsigned int other = 0u; ok && (other < args->row_count); other += 1u)
    {
        if ((args->rows[other].label == label) && (other != row))
        {
            const OriorExactInteger product =
                share_integer(room->products[((embed_word)row * args->row_count) + other]);
            ok = share_added(sum, 1, &product, &room->scales[other], &unit);
        }
    }
    return ok;
}

// the products of each two rows, the common whole of each label and the scale of each row. 1, or 0
static int share_labels_made(const ShareRowLeaveCfg *args, const ShareRoom *room)
{
    int ok = 1;
    for (unsigned int label = 0u; label < args->label_count; label += 1u)
    {
        room->labels[label] = (ShareLabel){.held = 0u, .whole = share_integer(1ULL), .square = share_integer(0ULL)};
    }
    for (unsigned int row = 0u; ok && (row < args->row_count); row += 1u)
    {
        const ShareRow *const one = &args->rows[row];
        ok = (one->whole != 0u) && (one->label < args->label_count);
        if (ok)
        {
            // the least common multiple of the common whole so far and the own whole of the row
            ShareLabel *const label = &room->labels[one->label];
            const OriorExactInteger whole = share_integer(one->whole);
            OriorExactInteger common;
            OriorExactInteger rest;
            ok = share_ok(orior_exact_gcd(&label->whole, &whole, &common)) &&
                 share_ok(orior_exact_divide_exact(&whole, &common, &rest)) &&
                 share_ok(orior_exact_multiply(&label->whole, &rest, &common));
            label->whole = ok ? common : label->whole;
            label->held += 1u;
        }
        for (unsigned int other = 0u; ok && (other <= row); other += 1u)
        {
            const unsigned long long sum = share_products(one, &args->rows[other], args->width);
            room->products[((embed_word)row * args->row_count) + other] = sum;
            room->products[((embed_word)other * args->row_count) + row] = sum;
        }
    }
    for (unsigned int row = 0u; ok && (row < args->row_count); row += 1u)
    {
        const OriorExactInteger whole = share_integer(args->rows[row].whole);
        ok = share_ok(orior_exact_divide_exact(&room->labels[args->rows[row].label].whole, &whole, &room->scales[row]));
    }
    for (unsigned int row = 0u; ok && (row < args->row_count); row += 1u)
    {
        // the row with the others of its label, and the row with itself
        const OriorExactInteger unit = share_integer(1ULL);
        const OriorExactInteger own = share_integer(room->products[((embed_word)row * args->row_count) + row]);
        OriorExactInteger *const square = &room->labels[args->rows[row].label].square;
        OriorExactInteger crossed;
        ok = share_crossed(args, room, row, args->rows[row].label, &crossed) &&
             share_added(square, 1, &crossed, &room->scales[row], &unit) &&
             share_added(square, 1, &own, &room->scales[row], &room->scales[row]);
    }
    return ok;
}

// The distance of `row` to the mean of the other rows of `label`.
//
// The label has k rows b over the common whole L, and the row is a over A. The difference to the mean is then
// (a L k - A b) / (A L k).
// The part of its square is k^2 L^2 a a - 2 k L A (a b) + A^2 (b b). 1, or 0 past the width
static int share_apart_made(const ShareRowLeaveCfg *args, const ShareRoom *room, unsigned int row, unsigned int label,
                            ShareApart *apart)
{
    const ShareLabel *const of = &room->labels[label];
    const int own = args->rows[row].label == label;
    const unsigned int held = of->held - (own ? 1u : 0u);
    apart->held = held != 0u;
    if (held == 0u)
    {
        return 1;
    }
    const OriorExactInteger unit = share_integer(1ULL);
    const OriorExactInteger two = share_integer(2ULL);
    const OriorExactInteger whole = share_integer(args->rows[row].whole);
    const OriorExactInteger alone = share_integer(room->products[((embed_word)row * args->row_count) + row]);
    const OriorExactInteger count = share_integer(held);
    OriorExactInteger square = of->square;
    OriorExactInteger crossed;
    OriorExactInteger reach;
    int ok = share_crossed(args, room, row, label, &crossed);
    if (ok && own)
    {
        // the row goes out of the square of its label: its products with the others, two times, and with itself
        ok = share_added(&square, -1, &crossed, &room->scales[row], &two) &&
             share_added(&square, -1, &alone, &room->scales[row], &room->scales[row]);
    }
    orior_exact_zero(&apart->part);
    orior_exact_zero(&apart->whole);
    OriorExactInteger twice;
    return ok && share_ok(orior_exact_multiply(&count, &of->whole, &reach)) &&
           share_ok(orior_exact_multiply(&crossed, &two, &twice)) &&
           share_added(&apart->part, 1, &alone, &reach, &reach) &&
           share_added(&apart->part, -1, &twice, &reach, &whole) &&
           share_added(&apart->part, 1, &square, &whole, &whole) &&
           share_added(&apart->whole, 1, &unit, &reach, &reach);
}

// The order of two distances of one row into `order`: -1, 0 or 1. 1, or 0 past the width
static int share_apart_order(const ShareApart *one, const ShareApart *other, int *order)
{
    OriorExactInteger left;
    OriorExactInteger right;
    const int ok = share_ok(orior_exact_multiply(&one->part, &other->whole, &left)) &&
                   share_ok(orior_exact_multiply(&other->part, &one->whole, &right));
    *order = ok ? orior_exact_compare(&left, &right) : 0;
    return ok;
}

// the nearest label of `row`, and how many labels come before its own one. 1, or 0 past the width
static int share_row_placed(const ShareRowLeaveCfg *args, const ShareRoom *room, unsigned int row)
{
    const unsigned int own = args->rows[row].label;
    unsigned int found = SHARE_ROW_UNPLACED;
    unsigned int before = 0u;
    int ok = 1;
    int order = 0;
    for (unsigned int label = 0u; ok && (label < args->label_count); label += 1u)
    {
        ok = share_apart_made(args, room, row, label, &room->aparts[label]);
        if (ok && room->aparts[label].held && (found != SHARE_ROW_UNPLACED))
        {
            ok = share_apart_order(&room->aparts[label], &room->aparts[found], &order);
            found = (order < 0) ? label : found;
        }
        else if (ok && room->aparts[label].held)
        {
            found = label;
        }
        else
        {
            // a label with no other row is no answer
        }
    }
    args->found[row] = found;
    if (args->before == EMBED_NULL)
    {
        return ok;
    }
    const int placed = ok && room->aparts[own].held;
    for (unsigned int label = 0u; ok && placed && (label < args->label_count); label += 1u)
    {
        if (room->aparts[label].held && (label != own))
        {
            ok = share_apart_order(&room->aparts[label], &room->aparts[own], &order);
            before += ((order < 0) || ((order == 0) && (label < own))) ? 1u : 0u;
        }
    }
    args->before[row] = placed ? before : args->label_count;
    return ok;
}

int share_row_leave_one_out(const ShareRowLeaveCfg *args)
{
    const unsigned long long rows = args->row_count;
    const unsigned long long labels = args->label_count;
    if ((rows == 0ULL) || (labels == 0ULL))
    {
        return 1;
    }
    const ShareRoom room = {.products = (unsigned long long *)platform_cell_taken(
                                rows * rows * EMBED_SIZEOF(unsigned long long), args->place, PLATFORM_TIER_TEMPORARY),
                            .scales = (OriorExactInteger *)platform_cell_taken(rows * EMBED_SIZEOF(OriorExactInteger),
                                                                               args->place, PLATFORM_TIER_TEMPORARY),
                            .labels = (ShareLabel *)platform_cell_taken(labels * EMBED_SIZEOF(ShareLabel), args->place,
                                                                        PLATFORM_TIER_TEMPORARY),
                            .aparts = (ShareApart *)platform_cell_taken(labels * EMBED_SIZEOF(ShareApart), args->place,
                                                                        PLATFORM_TIER_TEMPORARY)};
    int ok = (room.products != EMBED_NULL) && (room.scales != EMBED_NULL) && (room.labels != EMBED_NULL) &&
             (room.aparts != EMBED_NULL) && share_labels_made(args, &room);
    for (unsigned int row = 0u; ok && (row < args->row_count); row += 1u)
    {
        ok = share_row_placed(args, &room, row);
    }
    platform_cell_released(room.aparts, args->place);
    platform_cell_released(room.labels, args->place);
    platform_cell_released(room.scales, args->place);
    platform_cell_released(room.products, args->place);
    return ok;
}

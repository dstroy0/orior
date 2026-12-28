// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// protein_families.c: the starts, the steps of the groups, and the reference in the axes of the data
#include "protein_families.h"
#include "base/arith/arith.h"
#include "compute/instrument/symmetric_eigen/symmetric_eigen.h"
#include "memoria_operor/memoria_operor.h"

#define FAMILIES_STARTS 4u
#define FAMILIES_STEPS 40u
// the draws of the reference for one count, and the seeds of the data and of those draws
#define FAMILIES_DRAWS 6u
#define FAMILIES_SEED 100u
#define FAMILIES_DRAW_SEED 500u
#define FAMILIES_DRAW_SEEDS 10u
// how near two centers are where a step moved nothing, over all and as a part of the center
#define FAMILIES_NEAR 1e-8
#define FAMILIES_NEAR_PART 1e-5

int families_taken(FamiliesData *data, const double *values, unsigned int rows, unsigned int width, unsigned int place)
{
    const unsigned long long centers = (unsigned long long)FAMILIES_MOST * width;
    // The caller keeps the groups past this call: the persistent tier. The labels are after the doubles
    double *const room = (double *)platform_cell_taken(((2ULL * centers) + (3ULL * rows)) * EMBED_SIZEOF(double), place,
                                                       PLATFORM_TIER_PERSISTENT);
    *data = (FamiliesData){.values = values, .rows = rows, .width = width};
    if (room == EMBED_NULL)
    {
        return 0;
    }
    data->room = room;
    data->centers = room;
    data->next = &room[centers];
    data->nearest = &room[2ULL * centers];
    data->squares = &data->nearest[rows];
    // Explicit cast: a label needs less of an alignment than a double
    data->labels = (unsigned int *)(void *)&data->squares[rows];
    data->best = &data->labels[rows];
    for (unsigned int row = 0u; row < rows; row += 1u)
    {
        const double *const value = &values[(unsigned long long)row * width];
        data->squares[row] = 0.0;
        for (unsigned int at = 0u; at < width; at += 1u)
        {
            data->squares[row] += value[at] * value[at];
        }
    }
    return 1;
}

void families_released(FamiliesData *data, unsigned int place)
{
    platform_cell_released(data->room, place);
    *data = (FamiliesData){0};
}

static double families_product(const double *one, const double *other, unsigned int width)
{
    double sum = 0.0;
    for (unsigned int at = 0u; at < width; at += 1u)
    {
        sum += one[at] * other[at];
    }
    return sum;
}

static void families_copied(double *to, const double *from, unsigned int width)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = to, .src = from, .bytes = (embed_word)width * EMBED_SIZEOF(double));
}

// The squared distance of a row from a center, by the squares of both and their product
static double families_apart(const FamiliesData *data, unsigned int row, const double *center, double center_squares)
{
    return data->squares[row] -
           (2.0 * families_product(&data->values[(unsigned long long)row * data->width], center, data->width)) +
           center_squares;
}

// The starts: a drawn row, and then rows with a chance that goes with the squared distance from the starts before
static void families_started(FamiliesData *data, unsigned int count, Pcg64 *draw)
{
    const unsigned int width = data->width;
    families_copied(data->centers, &data->values[(unsigned long long)pcg64_to(draw, data->rows - 1u) * width], width);
    for (unsigned int made = 1u; made < count; made += 1u)
    {
        const double *const last = &data->centers[(unsigned long long)(made - 1u) * width];
        const double squares = families_product(last, last, width);
        double whole = 0.0;
        for (unsigned int row = 0u; row < data->rows; row += 1u)
        {
            const double apart = families_apart(data, row, last, squares);
            data->nearest[row] = ((made == 1u) || (apart < data->nearest[row])) ? apart : data->nearest[row];
            whole += (data->nearest[row] > 0.0) ? data->nearest[row] : 0.0;
        }
        unsigned int chosen = 0u;
        if (whole > 0.0)
        {
            const double wanted = pcg64_unit(draw) * whole;
            double sum = 0.0;
            for (unsigned int row = 0u; row < data->rows; row += 1u)
            {
                sum += (data->nearest[row] > 0.0) ? data->nearest[row] : 0.0;
                chosen = row;
                if (sum > wanted)
                {
                    break;
                }
            }
        }
        else
        {
            chosen = pcg64_to(draw, data->rows - 1u);
        }
        families_copied(&data->centers[(unsigned long long)made * width],
                        &data->values[(unsigned long long)chosen * width], width);
    }
}

// each row to its nearest center, the first of equal ones
static void families_labeled(FamiliesData *data, unsigned int count)
{
    double squares[FAMILIES_MOST];
    for (unsigned int group = 0u; group < count; group += 1u)
    {
        const double *const center = &data->centers[(unsigned long long)group * data->width];
        squares[group] = families_product(center, center, data->width);
    }
    for (unsigned int row = 0u; row < data->rows; row += 1u)
    {
        double least = 0.0;
        for (unsigned int group = 0u; group < count; group += 1u)
        {
            const double apart =
                families_apart(data, row, &data->centers[(unsigned long long)group * data->width], squares[group]);
            if ((group == 0u) || (apart < least))
            {
                least = apart;
                data->labels[row] = group;
            }
        }
    }
}

// The centers to the means of their rows. A center with no row stays. 1 where a center moved
static int families_moved(FamiliesData *data, unsigned int count)
{
    const unsigned long long numbers = (unsigned long long)count * data->width;
    unsigned int members[FAMILIES_MOST] = {0u};
    int moved = 0;
    for (unsigned long long at = 0ULL; at < numbers; at += 1ULL)
    {
        data->next[at] = 0.0;
    }
    for (unsigned int row = 0u; row < data->rows; row += 1u)
    {
        const double *const value = &data->values[(unsigned long long)row * data->width];
        double *const sum = &data->next[(unsigned long long)data->labels[row] * data->width];
        members[data->labels[row]] += 1u;
        for (unsigned int at = 0u; at < data->width; at += 1u)
        {
            sum[at] += value[at];
        }
    }
    for (unsigned long long at = 0ULL; at < numbers; at += 1ULL)
    {
        // Explicit cast of a group below FAMILIES_MOST
        const unsigned int group = (unsigned int)(at / data->width);
        const double held = data->centers[at];
        const double now = (members[group] != 0u) ? (data->next[at] / (double)members[group]) : held;
        data->next[at] = now;
        moved = moved || (arith_abs(now - held) > (FAMILIES_NEAR + (FAMILIES_NEAR_PART * arith_abs(held))));
    }
    return moved;
}

static double families_spread(const FamiliesData *data)
{
    double sum = 0.0;
    for (unsigned int row = 0u; row < data->rows; row += 1u)
    {
        const double *const value = &data->values[(unsigned long long)row * data->width];
        const double *const center = &data->centers[(unsigned long long)data->labels[row] * data->width];
        for (unsigned int at = 0u; at < data->width; at += 1u)
        {
            sum += (value[at] - center[at]) * (value[at] - center[at]);
        }
    }
    return sum;
}

void families_grouped(FamiliesData *data, unsigned int count, embed_u32 seed)
{
    Pcg64 draw;
    double best = 0.0;
    pcg64_seeded(&draw, seed);
    for (unsigned int start = 0u; start < FAMILIES_STARTS; start += 1u)
    {
        int moves = 1;
        families_started(data, count, &draw);
        for (unsigned int step = 0u; (step < FAMILIES_STEPS) && moves; step += 1u)
        {
            families_labeled(data, count);
            moves = families_moved(data, count);
            if (moves)
            {
                double *const held = data->centers;
                data->centers = data->next;
                data->next = held;
            }
        }
        const double spread = families_spread(data);
        if ((start == 0u) || (spread < best))
        {
            best = spread;
            for (unsigned int row = 0u; row < data->rows; row += 1u)
            {
                data->best[row] = data->labels[row];
            }
        }
    }
    for (unsigned int row = 0u; row < data->rows; row += 1u)
    {
        data->labels[row] = data->best[row];
    }
    data->spread = best;
}

// the numbers of the axes, the largest value first
typedef struct
{
    double value;
    unsigned int axis;
} FamiliesAxis;

static int families_axis_order(const void *left, const void *right)
{
    const FamiliesAxis *const one = (const FamiliesAxis *)left;
    const FamiliesAxis *const other = (const FamiliesAxis *)right;
    if (one->value != other->value)
    {
        return (one->value > other->value) ? -1 : 1;
    }
    return (one->axis < other->axis) ? -1 : ((one->axis > other->axis) ? 1 : 0);
}

// The products of the lines of `centered` with each other, `lines` of them with `length` numbers. Line `at` starts at
// `at` times `step`, and its numbers are `stride` apart
static void families_products(const double *centered, unsigned int lines, unsigned int length, unsigned int step,
                              unsigned int stride, double *products)
{
    for (unsigned int one = 0u; one < lines; one += 1u)
    {
        for (unsigned int other = one; other < lines; other += 1u)
        {
            double sum = 0.0;
            for (unsigned int at = 0u; at < length; at += 1u)
            {
                sum += centered[((unsigned long long)one * step) + ((unsigned long long)at * stride)] *
                       centered[((unsigned long long)other * step) + ((unsigned long long)at * stride)];
            }
            products[((unsigned long long)one * lines) + other] = sum;
            products[((unsigned long long)other * lines) + one] = sum;
        }
    }
}

// The rows of the data, less the mean of each column, in the axes of the data. `turned` gets `kept` numbers for each
// row, the axis of the largest spread first. The axes come from the products of the rows, or from those of the columns
// where there are fewer of those. 1, or 0 where the pool cannot meet a cell
static int families_turned(const FamiliesData *data, unsigned int place, double *turned, unsigned int kept)
{
    const unsigned int rows = data->rows;
    const unsigned int width = data->width;
    const int by_rows = rows <= width;
    const unsigned long long numbers = (unsigned long long)rows * width;
    const unsigned long long square = (unsigned long long)kept * kept;
    // each cell goes back at the end of this call: the temporary tier
    double *const centered =
        (double *)platform_cell_taken(numbers * EMBED_SIZEOF(double), place, PLATFORM_TIER_TEMPORARY);
    double *const products =
        (double *)platform_cell_taken((square + (2ULL * kept)) * EMBED_SIZEOF(double), place, PLATFORM_TIER_TEMPORARY);
    FamiliesAxis *const axes =
        (FamiliesAxis *)platform_cell_taken(2ULL * kept * EMBED_SIZEOF(FamiliesAxis), place, PLATFORM_TIER_TEMPORARY);
    int ok = (centered != EMBED_NULL) && (products != EMBED_NULL) && (axes != EMBED_NULL);
    for (unsigned int column = 0u; (column < width) && ok; column += 1u)
    {
        double sum = 0.0;
        for (unsigned int row = 0u; row < rows; row += 1u)
        {
            sum += data->values[((unsigned long long)row * width) + column];
        }
        for (unsigned int row = 0u; row < rows; row += 1u)
        {
            centered[((unsigned long long)row * width) + column] =
                data->values[((unsigned long long)row * width) + column] - (sum / (double)rows);
        }
    }
    if (ok)
    {
        double *const values = &products[square];
        families_products(centered, kept, by_rows ? width : rows, by_rows ? width : 1u, by_rows ? 1u : width, products);
        ok = symmetric_eigen_vectors(products, kept, values, &values[kept]);
        for (unsigned int axis = 0u; axis < kept; axis += 1u)
        {
            axes[axis] = (FamiliesAxis){.value = values[axis], .axis = axis};
        }
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = axes, .bytes = EMBED_SIZEOF(FamiliesAxis),
                         .scratch = &axes[kept], .count = kept, .order = families_axis_order);
    }
    for (unsigned int row = 0u; (row < rows) && ok; row += 1u)
    {
        for (unsigned int at = 0u; at < kept; at += 1u)
        {
            const double *const vector = &products[(unsigned long long)axes[at].axis * kept];
            const double value = (axes[at].value > 0.0) ? axes[at].value : 0.0;
            turned[((unsigned long long)row * kept) + at] =
                by_rows ? (vector[row] * arith_root(value))
                        : families_product(&centered[(unsigned long long)row * width], vector, width);
        }
    }
    platform_cell_released(axes, place);
    platform_cell_released(products, place);
    platform_cell_released(centered, place);
    return ok;
}

// The box of the turned rows: the lowest number of each column, and then its extent
static void families_boxed(const double *turned, unsigned int rows, unsigned int kept, double *box)
{
    for (unsigned int column = 0u; column < kept; column += 1u)
    {
        double low = turned[column];
        double high = low;
        for (unsigned int row = 1u; row < rows; row += 1u)
        {
            const double value = turned[((unsigned long long)row * kept) + column];
            low = (value < low) ? value : low;
            high = (value > high) ? value : high;
        }
        box[column] = low;
        box[kept + column] = high - low;
    }
}

// The mean and the deviation of the logarithm of the spread of drawn rows for one count. A turn keeps every distance,
// and the drawn rows thus stay in the axes of the data
static int families_reference(const double *box, unsigned int rows, unsigned int kept, unsigned int count, Pcg64 *draw,
                              unsigned int place, double *drawn, double *mean, double *deviation)
{
    double logs[FAMILIES_DRAWS];
    double sum = 0.0;
    double squares = 0.0;
    int ok = 1;
    for (unsigned int each = 0u; (each < FAMILIES_DRAWS) && ok; each += 1u)
    {
        FamiliesData reference;
        for (unsigned long long at = 0ULL; at < ((unsigned long long)rows * kept); at += 1ULL)
        {
            const unsigned int column = (unsigned int)(at % kept);
            drawn[at] = box[column] + (box[kept + column] * pcg64_unit(draw));
        }
        ok = families_taken(&reference, drawn, rows, kept, place);
        if (ok)
        {
            families_grouped(&reference, count, FAMILIES_DRAW_SEED + (count * FAMILIES_DRAW_SEEDS) + each);
            logs[each] = arith_log(reference.spread);
            sum += logs[each];
        }
        families_released(&reference, place);
    }
    *mean = sum / (double)FAMILIES_DRAWS;
    for (unsigned int each = 0u; (each < FAMILIES_DRAWS) && ok; each += 1u)
    {
        squares += (logs[each] - *mean) * (logs[each] - *mean);
    }
    *deviation = arith_root(squares / (double)FAMILIES_DRAWS);
    return ok;
}

unsigned int families_counted(FamiliesData *data, unsigned int most, Pcg64 *draw, unsigned int place,
                              FamiliesGap gaps[FAMILIES_MOST + 1u])
{
    const unsigned int kept = (data->rows < data->width) ? data->rows : data->width;
    const unsigned long long numbers = (unsigned long long)data->rows * kept;
    // the turned rows, then the drawn ones, and the box go back at the end of this call: the temporary tier
    double *const drawn =
        (double *)platform_cell_taken((numbers + (2ULL * kept)) * EMBED_SIZEOF(double), place, PLATFORM_TIER_TEMPORARY);
    unsigned int found = 0u;
    int ok = (drawn != EMBED_NULL) && families_turned(data, place, drawn, kept);
    if (ok)
    {
        families_boxed(drawn, data->rows, kept, &drawn[numbers]);
    }
    for (unsigned int count = 1u; (count <= most) && ok; count += 1u)
    {
        double mean = 0.0;
        double deviation = 0.0;
        families_grouped(data, count, FAMILIES_SEED + count);
        ok = families_reference(&drawn[numbers], data->rows, kept, count, draw, place, drawn, &mean, &deviation);
        gaps[count] = (FamiliesGap){.gap = mean - arith_log(data->spread),
                                    .deviation = deviation * arith_root(1.0 + (1.0 / (double)FAMILIES_DRAWS))};
    }
    for (unsigned int count = 1u; (count < most) && ok && (found == 0u); count += 1u)
    {
        found = (gaps[count].gap >= (gaps[count + 1u].gap - gaps[count + 1u].deviation)) ? count : 0u;
    }
    found = (ok && (found == 0u)) ? most : found;
    if (ok)
    {
        families_grouped(data, found, FAMILIES_SEED + found);
    }
    platform_cell_released(drawn, place);
    return found;
}

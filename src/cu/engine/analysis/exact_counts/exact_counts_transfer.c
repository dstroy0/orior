// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../../../../includes/base/exact_types/integers/exact_integer_internal.h"
#include "../../../../../includes/platform/platform.h"
#include "exact_counts.h"

#define EXACT_TRANSFER_PLACE platform_place_g_program_owner
#define EXACT_TRANSFER_PAIRS_MAX (1ULL << 29)
// the widest column the line sums hold
#define EXACT_TRANSFER_COLUMNS_MAX (1ULL << 22)

struct ExactTransferCtx
{
    ExactTransferSums *time;
    ExactTransferSums *neighbor;
    // C18's sums over the frame pairs: the squares, the rows' sums squared, the columns' and the plane's
    unsigned int lines[EXACT_TRANSFER_LINE_SUMS][EXACT_TRANSFER_LINE_LIMBS];
    unsigned long long frame_pairs;
    long long *columns;
};

ExactTransferCtx *exact_transfer_open(void)
{
    // the command that opens the transfer closes it before it returns: cells of the temporary tier
    ExactTransferCtx *transfer = (ExactTransferCtx *)platform_cell_cleared(
        1ULL, sizeof(ExactTransferCtx), EXACT_TRANSFER_PLACE, PLATFORM_TIER_TEMPORARY);
    if (transfer == 0)
    {
        return 0;
    }
    transfer->time = (ExactTransferSums *)platform_cell_cleared(EXACT_TRANSFER_LEVELS, sizeof(ExactTransferSums),
                                                                EXACT_TRANSFER_PLACE, PLATFORM_TIER_TEMPORARY);
    transfer->neighbor =
        (ExactTransferSums *)platform_cell_cleared(EXACT_TRANSFER_NEIGHBOR_LEVELS, sizeof(ExactTransferSums),
                                                   EXACT_TRANSFER_PLACE, PLATFORM_TIER_TEMPORARY);
    transfer->columns = (long long *)platform_cell_taken(EXACT_TRANSFER_COLUMNS_MAX * sizeof(long long),
                                                         EXACT_TRANSFER_PLACE, PLATFORM_TIER_TEMPORARY);
    if ((transfer->time == 0) || (transfer->neighbor == 0) || (transfer->columns == 0))
    {
        exact_transfer_close(transfer);
        return 0;
    }
    return transfer;
}

void exact_transfer_close(ExactTransferCtx *transfer)
{
    if (transfer != 0)
    {
        platform_cell_released(transfer->time, EXACT_TRANSFER_PLACE);
        platform_cell_released(transfer->neighbor, EXACT_TRANSFER_PLACE);
        platform_cell_released(transfer->columns, EXACT_TRANSFER_PLACE);
        platform_cell_released(transfer, EXACT_TRANSFER_PLACE);
    }
}

static int exact_transfer_sum(ExactTransferSums *sums, long long difference)
{
    if (sums->pairs >= EXACT_TRANSFER_PAIRS_MAX)
    {
        return 0;
    }
    sums->pairs += 1ULL;
    sums->sum += difference;
    sums->squares += (unsigned long long)(difference * difference);
    return 1;
}

// the square of a magnitude under 2^63 added to a sum of EXACT_TRANSFER_LINE_LIMBS limbs
static void exact_transfer_square_add(unsigned int *sum, unsigned long long magnitude)
{
    const embed_u32 factor[2] = {(embed_u32)(magnitude & 0xFFFFFFFFULL), (embed_u32)(magnitude >> 32u)};
    embed_u32 square[4];
    limbs_long_product(square, factor, 2u, factor, 2u);
    (void)limbs_accumulate((embed_u32 *)sum, EXACT_TRANSFER_LINE_LIMBS, square, 4u);
}

static unsigned long long exact_transfer_magnitude(long long value)
{
    return (value < 0LL) ? (unsigned long long)(-value) : (unsigned long long)value;
}

// C18 on one frame pair, every pixel a member. It adds the squares of d, the squares of the rows' sums of d and of the
// columns', and the square of the plane's
static void exact_transfer_lines_add(ExactTransferCtx *transfer, const unsigned short *before,
                                     const unsigned short *after, unsigned long long width, unsigned long long height)
{
    long long plane = 0LL;
    for (unsigned long long x = 0ULL; x < width; x += 1ULL)
    {
        transfer->columns[x] = 0LL;
    }
    for (unsigned long long y = 0ULL; y < height; y += 1ULL)
    {
        long long row = 0LL;
        for (unsigned long long x = 0ULL; x < width; x += 1ULL)
        {
            const unsigned long long at = (y * width) + x;
            const long long difference = (long long)after[at] - (long long)before[at];
            exact_transfer_square_add(transfer->lines[EXACT_TRANSFER_LINE_SQUARES],
                                      exact_transfer_magnitude(difference));
            row += difference;
            transfer->columns[x] += difference;
        }
        exact_transfer_square_add(transfer->lines[EXACT_TRANSFER_LINE_ROWS], exact_transfer_magnitude(row));
        plane += row;
    }
    for (unsigned long long x = 0ULL; x < width; x += 1ULL)
    {
        exact_transfer_square_add(transfer->lines[EXACT_TRANSFER_LINE_COLUMNS],
                                  exact_transfer_magnitude(transfer->columns[x]));
    }
    exact_transfer_square_add(transfer->lines[EXACT_TRANSFER_LINE_PLANE], exact_transfer_magnitude(plane));
    transfer->frame_pairs += 1ULL;
}

const unsigned int *exact_transfer_line(const ExactTransferCtx *transfer, unsigned int which)
{
    return transfer->lines[which];
}

unsigned long long exact_transfer_frame_pairs(const ExactTransferCtx *transfer)
{
    return transfer->frame_pairs;
}

int exact_transfer_add(ExactTransferCtx *transfer, const unsigned short *before, const unsigned short *after,
                       unsigned long long width, unsigned long long height, const unsigned char *mask)
{
    if (width > EXACT_TRANSFER_COLUMNS_MAX)
    {
        return 0;
    }
    exact_transfer_lines_add(transfer, before, after, width, height);
    for (unsigned long long y = 0ULL; y < height; y += 1ULL)
    {
        const unsigned long long row = y * width;
        for (unsigned long long x = 0ULL; x < width; x += 1ULL)
        {
            const unsigned long long at = row + x;
            if ((mask != 0) && (mask[at] == 0u))
            {
                continue;
            }
            const long long difference = (long long)after[at] - (long long)before[at];
            if (!exact_transfer_sum(&transfer->time[(unsigned long long)before[at] + after[at]], difference))
            {
                return 0;
            }
            // the x neighbor shares the structure where it is smooth, and their two differences hold four draws of
            // the noise (C5). A mask keeps the pair where both pixels are in it
            if (((x + 1ULL) < width) && ((mask == 0) || (mask[at + 1ULL] != 0u)))
            {
                const unsigned long long next = at + 1ULL;
                const long long beside = (long long)after[next] - (long long)before[next];
                const unsigned long long level =
                    (unsigned long long)before[at] + after[at] + before[next] + after[next];
                if (!exact_transfer_sum(&transfer->neighbor[level], difference - beside))
                {
                    return 0;
                }
            }
        }
    }
    return 1;
}

const ExactTransferSums *exact_transfer_time(const ExactTransferCtx *transfer, unsigned long long level)
{
    return &transfer->time[level];
}

const ExactTransferSums *exact_transfer_neighbor(const ExactTransferCtx *transfer, unsigned long long level)
{
    return &transfer->neighbor[level];
}

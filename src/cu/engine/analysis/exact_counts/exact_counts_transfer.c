// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../../../../includes/platform/platform.h"
#include "exact_counts.h"

#define EXACT_TRANSFER_PLACE platform_place_g_program_owner
#define EXACT_TRANSFER_PAIRS_MAX (1ULL << 29)

struct ExactTransferCtx
{
    ExactTransferSums *time;
    ExactTransferSums *neighbor;
};

ExactTransferCtx *exact_transfer_open(void)
{
    ExactTransferCtx *transfer =
        (ExactTransferCtx *)platform_cell_cleared(1ULL, sizeof(ExactTransferCtx), EXACT_TRANSFER_PLACE, 0);
    if (transfer == 0)
    {
        return 0;
    }
    transfer->time = (ExactTransferSums *)platform_cell_cleared(EXACT_TRANSFER_LEVELS, sizeof(ExactTransferSums),
                                                                EXACT_TRANSFER_PLACE, 0);
    transfer->neighbor = (ExactTransferSums *)platform_cell_cleared(EXACT_TRANSFER_NEIGHBOR_LEVELS,
                                                                    sizeof(ExactTransferSums), EXACT_TRANSFER_PLACE, 0);
    if ((transfer->time == 0) || (transfer->neighbor == 0))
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

int exact_transfer_add(ExactTransferCtx *transfer, const unsigned short *before, const unsigned short *after,
                       unsigned long long width, unsigned long long height)
{
    for (unsigned long long y = 0ULL; y < height; y += 1ULL)
    {
        const unsigned long long row = y * width;
        for (unsigned long long x = 0ULL; x < width; x += 1ULL)
        {
            const unsigned long long at = row + x;
            const long long difference = (long long)after[at] - (long long)before[at];
            if (!exact_transfer_sum(&transfer->time[(unsigned long long)before[at] + after[at]], difference))
            {
                return 0;
            }
            // the x neighbor shares the structure where it is smooth, and their two differences hold four draws of
            // the noise (C5)
            if ((x + 1ULL) < width)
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

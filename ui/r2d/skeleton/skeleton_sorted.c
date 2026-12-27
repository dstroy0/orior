// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_sorted.c: the sort and the binary search of the tables of the skeleton editor
#include "skeleton_sorted.h"

#include "../../../includes/platform/platform.h"

#include "memoria_operor/memoria_operor.h"

int r2d_skeleton_sorted_line_order(const void *left, const void *right)
{
    const unsigned int one = *(const unsigned int *)left;
    const unsigned int other = *(const unsigned int *)right;
    return (int)(one > other) - (int)(one < other);
}

int r2d_skeleton_sorted_name_order(const void *left, const void *right)
{
    const unsigned long long one = *(const unsigned long long *)left;
    const unsigned long long other = *(const unsigned long long *)right;
    return (int)(one > other) - (int)(one < other);
}

unsigned int r2d_skeleton_sorted_made(const R2dSkeletonSortedCfg *args)
{
    if (args->count <= 1u)
    {
        return args->count;
    }
    void *const spare = g_platform_guard->temporary_buf_alloc((embed_word)args->count * args->bytes, args->owner);
    if (spare == EMBED_NULL)
    {
        return 0u;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = args->dst, .bytes = args->bytes, .scratch = spare,
                     .count = args->count, .order = args->order);
    g_platform_guard->buf_release(spare, args->owner);
    return args->count;
}

unsigned int r2d_skeleton_sorted_lines(const R2dSkeletonSortedCfg *args)
{
    unsigned int *const lines = (unsigned int *)args->dst;
    const unsigned int count =
        EMBED_CALL(r2d_skeleton_sorted_made, R2dSkeletonSortedCfg, .dst = lines, .count = args->count,
                   .bytes = EMBED_SIZEOF(unsigned int), .order = r2d_skeleton_sorted_line_order, .owner = args->owner);
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int line = lines[at];
        lines[kept] = line;
        // a line that the line before it repeats adds 0, and a new line adds 1
        kept += (unsigned int)((kept == 0u) || (lines[kept - 1u] != line));
    }
    return kept;
}

// the name of the record `at` of the table of `args`
static unsigned long long sorted_name(const R2dSkeletonSortedCfg *args, unsigned int at)
{
    const void *const record = (const char *)args->src + ((embed_word)at * args->bytes);
    return args->wide ? *(const unsigned long long *)record : *(const unsigned int *)record;
}

unsigned int r2d_skeleton_sorted_place(const R2dSkeletonSortedCfg *args)
{
    unsigned int low = 0u;
    unsigned int high = args->count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) >> 1u);
        const int below = sorted_name(args, middle) < args->name;
        low = below ? (middle + 1u) : low;
        high = below ? high : middle;
    }
    return low;
}

int r2d_skeleton_sorted_held(const R2dSkeletonSortedCfg *args)
{
    const unsigned int place = r2d_skeleton_sorted_place(args);
    return (place < args->count) && (sorted_name(args, place) == args->name);
}

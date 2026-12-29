// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// exact_counts_frames_level.c: C0 by pixel level, the fixed pattern with the quantization, and the code by pixel
// level
#include "exact_counts_frames.h"

// ---- C0 by pixel level, the level of a pixel the exact sum of its samples over the frames. It is not F5: F5 reads
// the category functionals, and the grouping by pixel level reads none ----

// `order` sorted by key[order[i]], a merge sort through `spare`, stable
static void exact_frames_sort(unsigned long long *order, unsigned long long *spare, const unsigned long long *key,
                              unsigned long long count)
{
    for (unsigned long long width = 1ULL; width < count; width *= 2ULL)
    {
        for (unsigned long long low = 0ULL; low < count; low += 2ULL * width)
        {
            const unsigned long long middle = ((low + width) < count) ? (low + width) : count;
            const unsigned long long high = ((low + (2ULL * width)) < count) ? (low + (2ULL * width)) : count;
            unsigned long long left = low;
            unsigned long long right = middle;
            for (unsigned long long at = low; at < high; at += 1ULL)
            {
                if ((left < middle) && ((right >= high) || (key[order[left]] <= key[order[right]])))
                {
                    spare[at] = order[left];
                    left += 1ULL;
                }
                else
                {
                    spare[at] = order[right];
                    right += 1ULL;
                }
            }
        }
        for (unsigned long long at = 0ULL; at < count; at += 1ULL)
        {
            order[at] = spare[at];
        }
    }
}

// C0 by pixel level of the frames from `first`, all of them in memory at once. The model is each pixel's level, coded
// as one group over the pixels, once for the frames. It prints the bits of each part. 0, or the exit code of the
// failure
int exact_frames_by_level(char **argv)
{
    unsigned long long width = 0ULL;
    unsigned long long height = 0ULL;
    unsigned long long first = 0ULL;
    unsigned long long frames = 0ULL;
    if (!exact_frames_read(argv[3], &width) || !exact_frames_read(argv[4], &height) ||
        !exact_frames_read(argv[5], &first) || !exact_frames_read(argv[6], &frames) || (width == 0ULL) ||
        (height == 0ULL) || (frames == 0ULL) || (frames > 32768ULL) || (width > (EXACT_COUNTS_TOTAL_MAX / height)))
    {
        exact_frames_say("exact_counts bylevel <frames.u16le> <width> <height> <first frame> <frames>\n");
        return 2;
    }
    const unsigned long long pixels = width * height;
    ExactCountsCtx *counts = exact_counts_open(EXACT_COUNTS_TOTAL_MAX);
    // each cell of a command ends with the command: the temporary tier
    unsigned char *raw =
        (unsigned char *)platform_cell_taken(pixels * frames * 2ULL, EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned long long *level = (unsigned long long *)platform_cell_cleared(
        pixels, EMBED_SIZEOF(unsigned long long), EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned long long *order = (unsigned long long *)platform_cell_taken(pixels * EMBED_SIZEOF(unsigned long long),
                                                                          EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned long long *spare = (unsigned long long *)platform_cell_taken(pixels * EMBED_SIZEOF(unsigned long long),
                                                                          EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    int *group =
        (int *)platform_cell_taken(pixels * frames * EMBED_SIZEOF(int), EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    int status = 2;
    unsigned long long got = 0ULL;
    if ((counts == 0) || (raw == 0) || (level == 0) || (order == 0) || (spare == 0) || (group == 0))
    {
        exact_frames_say("exact_counts: the pool cannot hold the work\n");
    }
    else if (!platform_file_read_at(argv[2], first * pixels * 2ULL, raw, pixels * frames * 2ULL, &got) ||
             (got != (pixels * frames * 2ULL)))
    {
        exact_frames_say("exact_counts: the file ends before the frames\n");
    }
    else
    {
        status = 0;
    }
    ExactCountsBound data = {0ULL, 0ULL};
    ExactCountsBound model = {0ULL, 0ULL};
    unsigned long long groups = 0ULL;
    unsigned long long largest = 0ULL;
    if (status == 0)
    {
        for (unsigned long long frame = 0ULL; frame < frames; frame += 1ULL)
        {
            const unsigned char *bytes = &raw[frame * pixels * 2ULL];
            for (unsigned long long p = 0ULL; p < pixels; p += 1ULL)
            {
                level[p] += (unsigned long long)bytes[2ULL * p] | ((unsigned long long)bytes[(2ULL * p) + 1ULL] << 8);
            }
        }
        for (unsigned long long p = 0ULL; p < pixels; p += 1ULL)
        {
            order[p] = p;
        }
        exact_frames_sort(order, spare, level, pixels);
        // the model: each pixel's level, one group over the pixels in raster order
        for (unsigned long long p = 0ULL; p < pixels; p += 1ULL)
        {
            // a level is at max the frames times 65535, under 2^31 for at max 32768 frames
            group[p] = (int)level[p];
        }
        if (!exact_counts_group(counts, group, 0, pixels, &model))
        {
            exact_frames_say("exact_counts: the levels' group does not fit\n");
            status = 2;
        }
        // the data: the samples of the pixels of one level, one group
        unsigned long long start = 0ULL;
        while ((status == 0) && (start < pixels))
        {
            unsigned long long end = start + 1ULL;
            while ((end < pixels) && (level[order[end]] == level[order[start]]))
            {
                end += 1ULL;
            }
            unsigned long long n = 0ULL;
            for (unsigned long long at = start; at < end; at += 1ULL)
            {
                const unsigned long long p = order[at];
                for (unsigned long long frame = 0ULL; frame < frames; frame += 1ULL)
                {
                    const unsigned char *bytes = &raw[(frame * pixels * 2ULL) + (2ULL * p)];
                    group[n] = (int)bytes[0] | ((int)bytes[1] << 8);
                    n += 1ULL;
                }
            }
            if (!exact_counts_group(counts, group, 0, n, &data))
            {
                exact_frames_say("exact_counts: a level's group does not fit\n");
                status = 2;
            }
            groups += 1ULL;
            largest = (n > largest) ? n : largest;
            start = end;
        }
    }
    if (status == 0)
    {
        exact_frames_say("frames\t");
        exact_frames_number(frames);
        exact_frames_say("\nsamples\t");
        exact_frames_number(pixels * frames);
        exact_frames_say("\nlevels\t");
        exact_frames_number(groups);
        exact_frames_say("\nlargest level's samples\t");
        exact_frames_number(largest);
        exact_frames_say("\nby level bits\t");
        exact_frames_number(data.bits);
        exact_frames_say("\nby level count bits\t");
        exact_frames_number(data.count_bits);
        exact_frames_say("\nmodel bits\t");
        exact_frames_number(model.bits);
        exact_frames_say("\nmodel count bits\t");
        exact_frames_number(model.count_bits);
        exact_frames_say("\n");
    }
    platform_cell_released(group, EXACT_FRAMES_PLACE);
    platform_cell_released(spare, EXACT_FRAMES_PLACE);
    platform_cell_released(order, EXACT_FRAMES_PLACE);
    platform_cell_released(level, EXACT_FRAMES_PLACE);
    platform_cell_released(raw, EXACT_FRAMES_PLACE);
    exact_counts_close(counts);
    return status;
}

// ---- the fixed pattern and the quantization: the bits that never flip, and the step of the values ----

static unsigned long long exact_frames_gcd(unsigned long long left, unsigned long long right)
{
    while (right != 0ULL)
    {
        const unsigned long long rest = left % right;
        left = right;
        right = rest;
    }
    return left;
}

// The readings of the frames from `first`. Each bit plane counts the pixels whose bit is the same in every frame. These
// are the anchor bits of C10, set in every frame or clear in every frame. Then come the values' least, greatest and
// count of distinct values, and their step: the greatest common divisor of each value less the least. 0, or the exit
// code of the failure
int exact_frames_fixed(char **argv)
{
    unsigned long long width = 0ULL;
    unsigned long long height = 0ULL;
    unsigned long long first = 0ULL;
    unsigned long long frames = 0ULL;
    if (!exact_frames_read(argv[3], &width) || !exact_frames_read(argv[4], &height) ||
        !exact_frames_read(argv[5], &first) || !exact_frames_read(argv[6], &frames) || (width == 0ULL) ||
        (height == 0ULL) || (frames == 0ULL) || (width > (EXACT_COUNTS_TOTAL_MAX / height)))
    {
        exact_frames_say("exact_counts fixed <frames.u16le> <width> <height> <first frame> <frames>\n");
        return 2;
    }
    const unsigned long long pixels = width * height;
    // each cell of a command ends with the command: the temporary tier
    unsigned char *raw =
        (unsigned char *)platform_cell_taken(pixels * 2ULL, EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned short *all_set = (unsigned short *)platform_cell_taken(pixels * EMBED_SIZEOF(unsigned short),
                                                                    EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned short *any_set = (unsigned short *)platform_cell_cleared(pixels, EMBED_SIZEOF(unsigned short),
                                                                      EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned long long *histogram = (unsigned long long *)platform_cell_cleared(
        65536ULL, EMBED_SIZEOF(unsigned long long), EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    int status = 2;
    if ((raw == 0) || (all_set == 0) || (any_set == 0) || (histogram == 0))
    {
        exact_frames_say("exact_counts: the pool cannot hold the work\n");
    }
    else
    {
        status = 0;
        for (unsigned long long p = 0ULL; p < pixels; p += 1ULL)
        {
            all_set[p] = 0xFFFFu;
        }
    }
    for (unsigned long long frame = first; (status == 0) && (frame < (first + frames)); frame += 1ULL)
    {
        unsigned long long got = 0ULL;
        if (!platform_file_read_at(argv[2], frame * pixels * 2ULL, raw, pixels * 2ULL, &got) ||
            (got != (pixels * 2ULL)))
        {
            exact_frames_say("exact_counts: the file ends before the frame\n");
            status = 2;
            break;
        }
        for (unsigned long long p = 0ULL; p < pixels; p += 1ULL)
        {
            const unsigned short sample =
                (unsigned short)((unsigned int)raw[2ULL * p] | ((unsigned int)raw[(2ULL * p) + 1ULL] << 8));
            all_set[p] &= sample;
            any_set[p] |= sample;
            histogram[sample] += 1ULL;
        }
    }
    if (status == 0)
    {
        exact_frames_say("plane\tpixels set in every frame\tpixels clear in every frame\n");
        for (unsigned int bit = 0u; bit < 16u; bit += 1u)
        {
            unsigned long long set = 0ULL;
            unsigned long long clear = 0ULL;
            for (unsigned long long p = 0ULL; p < pixels; p += 1ULL)
            {
                set += (unsigned long long)((all_set[p] >> bit) & 1u);
                clear += (unsigned long long)(((any_set[p] >> bit) & 1u) ^ 1u);
            }
            exact_frames_number(bit);
            exact_frames_say("\t");
            exact_frames_number(set);
            exact_frames_say("\t");
            exact_frames_number(clear);
            exact_frames_say("\n");
        }
        unsigned long long least = 65536ULL;
        unsigned long long greatest = 0ULL;
        unsigned long long distinct = 0ULL;
        unsigned long long step = 0ULL;
        for (unsigned long long value = 0ULL; value < 65536ULL; value += 1ULL)
        {
            if (histogram[value] != 0ULL)
            {
                least = (least == 65536ULL) ? value : least;
                greatest = value;
                distinct += 1ULL;
                step = exact_frames_gcd(step, value - least);
            }
        }
        exact_frames_say("least\t");
        exact_frames_number(least);
        exact_frames_say("\ngreatest\t");
        exact_frames_number(greatest);
        exact_frames_say("\ndistinct values\t");
        exact_frames_number(distinct);
        exact_frames_say("\nstep\t");
        exact_frames_number(step);
        exact_frames_say("\n");
    }
    platform_cell_released(histogram, EXACT_FRAMES_PLACE);
    platform_cell_released(any_set, EXACT_FRAMES_PLACE);
    platform_cell_released(all_set, EXACT_FRAMES_PLACE);
    platform_cell_released(raw, EXACT_FRAMES_PLACE);
    return status;
}

// ---- the code by pixel level: the model's group, then each level's group, through the enumerative code ----

// C0 by pixel level of the frames from `first`, coded into `out`. The levels of the pixels go as one group. Then the
// samples of each level go as one group, in the order of the levels. Each group decodes back against what it coded. It
// prints the bits of each part and the file's bytes. 0, or the exit code of the failure
int exact_frames_by_level_code(char **argv)
{
    unsigned long long width = 0ULL;
    unsigned long long height = 0ULL;
    unsigned long long first = 0ULL;
    unsigned long long frames = 0ULL;
    if (!exact_frames_read(argv[3], &width) || !exact_frames_read(argv[4], &height) ||
        !exact_frames_read(argv[5], &first) || !exact_frames_read(argv[6], &frames) || (width == 0ULL) ||
        (height == 0ULL) || (frames == 0ULL) || (frames > 32768ULL) || (width > (EXACT_COUNTS_TOTAL_MAX / height)))
    {
        exact_frames_say("exact_counts bylevelcode <frames.u16le> <width> <height> <first frame> <frames> <out>\n");
        return 2;
    }
    const unsigned long long pixels = width * height;
    const unsigned long long samples = pixels * frames;
    // a group is at max the pixels or a level's samples, and its stars and bars add its span
    const unsigned long long longest =
        ((pixels > EXACT_COUNTS_TOTAL_MAX) ? pixels : EXACT_COUNTS_TOTAL_MAX) + EXACT_COUNTS_SPAN_MAX;
    ExactFramesCode work;
    work.pixels = longest;
    work.header_bits = 0ULL;
    work.count_bits = 0ULL;
    work.rank_bits = 0ULL;
    work.counts = exact_counts_open(EXACT_COUNTS_TOTAL_MAX);
    work.code = exact_code_open(longest, EXACT_COUNTS_SPAN_MAX);
    // each cell of a command ends with the command: the temporary tier
    work.symbols = (unsigned int *)platform_cell_taken(longest * EMBED_SIZEOF(unsigned int), EXACT_FRAMES_PLACE,
                                                       PLATFORM_TIER_TEMPORARY);
    work.decoded = (unsigned int *)platform_cell_taken(longest * EMBED_SIZEOF(unsigned long long), EXACT_FRAMES_PLACE,
                                                       PLATFORM_TIER_TEMPORARY);
    work.rank = (unsigned int *)platform_cell_taken(longest * EMBED_SIZEOF(unsigned long long), EXACT_FRAMES_PLACE,
                                                    PLATFORM_TIER_TEMPORARY);
    work.histogram = (unsigned long long *)platform_cell_taken(EXACT_COUNTS_SPAN_MAX * EMBED_SIZEOF(unsigned long long),
                                                               EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned char *raw =
        (unsigned char *)platform_cell_taken(samples * 2ULL, EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned long long *level = (unsigned long long *)platform_cell_cleared(
        pixels, EMBED_SIZEOF(unsigned long long), EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned long long *order = (unsigned long long *)platform_cell_taken(pixels * EMBED_SIZEOF(unsigned long long),
                                                                          EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned long long *spare = (unsigned long long *)platform_cell_taken(longest * EMBED_SIZEOF(unsigned long long),
                                                                          EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    int *group = (int *)platform_cell_taken(longest * EMBED_SIZEOF(int), EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    int *back = (int *)platform_cell_taken(longest * EMBED_SIZEOF(int), EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    ExactBits stream = {0, (samples * 3ULL) + (pixels * 8ULL) + 4096ULL, 0ULL};
    stream.bytes =
        (unsigned char *)platform_cell_cleared(stream.capacity, 1ULL, EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    int status = 2;
    unsigned long long got = 0ULL;
    if ((work.counts == 0) || (work.code == 0) || (work.symbols == 0) || (work.decoded == 0) || (work.rank == 0) ||
        (work.histogram == 0) || (raw == 0) || (level == 0) || (order == 0) || (spare == 0) || (group == 0) ||
        (back == 0) || (stream.bytes == 0))
    {
        exact_frames_say("exact_counts: the pool cannot hold the work\n");
    }
    else if (!platform_file_read_at(argv[2], first * pixels * 2ULL, raw, samples * 2ULL, &got) ||
             (got != (samples * 2ULL)))
    {
        exact_frames_say("exact_counts: the file ends before the frames\n");
    }
    else
    {
        status = 0;
    }
    // the identity order of a group: the code reads a group's values in the order they sit
    for (unsigned long long at = 0ULL; (status == 0) && (at < longest); at += 1ULL)
    {
        spare[at] = at;
    }
    unsigned long long model_bits = 0ULL;
    if (status == 0)
    {
        for (unsigned long long frame = 0ULL; frame < frames; frame += 1ULL)
        {
            const unsigned char *bytes = &raw[frame * pixels * 2ULL];
            for (unsigned long long p = 0ULL; p < pixels; p += 1ULL)
            {
                level[p] += (unsigned long long)bytes[2ULL * p] | ((unsigned long long)bytes[(2ULL * p) + 1ULL] << 8);
            }
        }
        for (unsigned long long p = 0ULL; p < pixels; p += 1ULL)
        {
            order[p] = p;
            // a level is at max 32768 frames times 65535, under 2^31
            group[p] = (int)level[p];
        }
        const unsigned long long before = stream.at;
        if (!exact_frames_code_group(&work, group, spare, pixels, &stream))
        {
            exact_frames_say("exact_counts: the levels' group does not code\n");
            status = 2;
        }
        model_bits = stream.at - before;
        // the levels in order, a stable merge sort through `back` as its spare
        exact_frames_sort(order, (unsigned long long *)back, level, pixels);
    }
    // each level's samples as one group, pixel by pixel in order and frame by frame
    unsigned long long start = 0ULL;
    unsigned long long levels = 0ULL;
    while ((status == 0) && (start < pixels))
    {
        unsigned long long end = start + 1ULL;
        while ((end < pixels) && (level[order[end]] == level[order[start]]))
        {
            end += 1ULL;
        }
        unsigned long long n = 0ULL;
        for (unsigned long long at = start; at < end; at += 1ULL)
        {
            for (unsigned long long frame = 0ULL; frame < frames; frame += 1ULL)
            {
                const unsigned char *bytes = &raw[(frame * pixels * 2ULL) + (2ULL * order[at])];
                group[n] = (int)bytes[0] | ((int)bytes[1] << 8);
                n += 1ULL;
            }
        }
        if ((n > EXACT_COUNTS_TOTAL_MAX) || !exact_frames_code_group(&work, group, spare, n, &stream))
        {
            exact_frames_say("exact_counts: a level's group does not code\n");
            status = 2;
        }
        levels += 1ULL;
        start = end;
    }
    // the decode reads the model's group and then each level's group from the bytes alone
    const unsigned long long file_bytes = (stream.at + 7ULL) / 8ULL;
    ExactBits reread = {stream.bytes, file_bytes, 0ULL};
    if ((status == 0) && (!exact_frames_decode_group(&work, back, spare, pixels, &reread)))
    {
        exact_frames_say("exact_counts: the levels' group does not decode\n");
        status = 1;
    }
    for (unsigned long long p = 0ULL; (status == 0) && (p < pixels); p += 1ULL)
    {
        if ((unsigned long long)back[p] != level[p])
        {
            exact_frames_say("exact_counts: a level does not read back\n");
            status = 1;
        }
    }
    start = 0ULL;
    while ((status == 0) && (start < pixels))
    {
        unsigned long long end = start + 1ULL;
        while ((end < pixels) && (level[order[end]] == level[order[start]]))
        {
            end += 1ULL;
        }
        const unsigned long long n = (end - start) * frames;
        if (!exact_frames_decode_group(&work, back, spare, n, &reread))
        {
            exact_frames_say("exact_counts: a level's group does not decode\n");
            status = 1;
            break;
        }
        unsigned long long at_sample = 0ULL;
        for (unsigned long long at = start; (status == 0) && (at < end); at += 1ULL)
        {
            for (unsigned long long frame = 0ULL; frame < frames; frame += 1ULL)
            {
                const unsigned char *bytes = &raw[(frame * pixels * 2ULL) + (2ULL * order[at])];
                if (back[at_sample] != ((int)bytes[0] | ((int)bytes[1] << 8)))
                {
                    exact_frames_say("exact_counts: a sample does not read back\n");
                    status = 1;
                    break;
                }
                at_sample += 1ULL;
            }
        }
        start = end;
    }
    if ((status == 0) && !platform_file_written(argv[7], stream.bytes, file_bytes))
    {
        exact_frames_say("exact_counts: the code's file cannot be written\n");
        status = 2;
    }
    if (status == 0)
    {
        exact_frames_say("levels\t");
        exact_frames_number(levels);
        exact_frames_say("\nmodel bits, the levels' group whole\t");
        exact_frames_number(model_bits);
        exact_frames_say("\nheader bits\t");
        exact_frames_number(work.header_bits);
        exact_frames_say("\ncount bits\t");
        exact_frames_number(work.count_bits);
        exact_frames_say("\nrank bits\t");
        exact_frames_number(work.rank_bits);
        exact_frames_say("\nfile bytes\t");
        exact_frames_number(file_bytes);
        exact_frames_say("\nevery sample and level read back\n");
    }
    platform_cell_released(stream.bytes, EXACT_FRAMES_PLACE);
    platform_cell_released(back, EXACT_FRAMES_PLACE);
    platform_cell_released(group, EXACT_FRAMES_PLACE);
    platform_cell_released(spare, EXACT_FRAMES_PLACE);
    platform_cell_released(order, EXACT_FRAMES_PLACE);
    platform_cell_released(level, EXACT_FRAMES_PLACE);
    platform_cell_released(raw, EXACT_FRAMES_PLACE);
    exact_frames_code_close(&work);
    return status;
}

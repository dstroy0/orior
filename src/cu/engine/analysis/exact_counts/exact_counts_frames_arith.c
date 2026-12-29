// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// exact_counts_frames_arith.c: the arithmetic code of frames. Each decomposition level is one group, through one
// stream a frame
#include "exact_counts_frames.h"

// One group into the stream: its least value and its span as two words of 32 bits, its counts, then its symbols. Its
// C0 bits and those of its counts add to `bound`. 1, or 0 where a step does not fit
int exact_frames_arith_group(ExactFramesArith *work, const int *values, const unsigned long long *index,
                             unsigned long long n, ExactCountsBound *bound)
{
    long long least = 0LL;
    long long greatest = 0LL;
    for (unsigned long long i = 0ULL; i < n; i += 1ULL)
    {
        const long long value = values[index[i]];
        least = ((i == 0ULL) || (value < least)) ? value : least;
        greatest = ((i == 0ULL) || (value > greatest)) ? value : greatest;
    }
    const unsigned long long span = (unsigned long long)(greatest - least) + 1ULL;
    if (span > EXACT_COUNTS_SPAN_MAX)
    {
        return 0;
    }
    for (unsigned long long value = 0ULL; value < span; value += 1ULL)
    {
        work->histogram[value] = 0ULL;
    }
    for (unsigned long long i = 0ULL; i < n; i += 1ULL)
    {
        work->symbols[i] = (unsigned int)((long long)values[index[i]] - least);
        work->histogram[work->symbols[i]] += 1ULL;
    }
    if (!exact_counts_group(work->counts, values, index, n, bound))
    {
        return 0;
    }
    // a word of 32 bits keeps a value of the 5/3 of 16-bit samples, of either sign, and its span
    return exact_arith_encode_uniform(work->arith, (unsigned long long)(unsigned int)least, 1ULL << 32) &&
           exact_arith_encode_uniform(work->arith, span, 1ULL << 32) &&
           exact_arith_encode_counts(work->arith, work->histogram, span, n) &&
           exact_arith_encode_group(work->arith, work->symbols, n, work->histogram, span);
}

// One group out of the stream into `values` at its indexes. 1, or 0 where a step does not fit or the stream is wrong
int exact_frames_arith_ungroup(ExactFramesArith *work, int *values, const unsigned long long *index,
                               unsigned long long n)
{
    unsigned long long least = 0ULL;
    unsigned long long span = 0ULL;
    if (!exact_arith_decode_uniform(work->arith, 1ULL << 32, &least) ||
        !exact_arith_decode_uniform(work->arith, 1ULL << 32, &span) || (span == 0ULL) ||
        (span > EXACT_COUNTS_SPAN_MAX) || !exact_arith_decode_counts(work->arith, span, n, work->decoded) ||
        !exact_arith_decode_group(work->arith, n, work->decoded, span, work->symbols))
    {
        return 0;
    }
    // the least value's word read back with its sign
    const long long base = (long long)(int)(unsigned int)least;
    for (unsigned long long i = 0ULL; i < n; i += 1ULL)
    {
        values[index[i]] = (int)((long long)work->symbols[i] + base);
    }
    return 1;
}

// A lifted frame `values` through one arithmetic stream, each level one group. The decode reads it back from its bits
// alone, then lowers it against `original`. The code is at max its C0 bits by level, its counts' and its heads', plus
// 1 and the loss. 0, 1 where the code does not read back or passes its bound, or 2 where a step does not fit
int exact_frames_arith_frame(ExactFramesArith *work, const ExactTower *tower, int *values, const int *original,
                             ExactFramesArithFrame *frame)
{
    unsigned long long starts[TOWER_FLOORS_MAX + 2u];
    const unsigned int groups = exact_frames_groups(tower, frame->index, starts);
    frame->heads = 64ULL * groups;
    exact_arith_encode_start(work->arith, frame->bytes, frame->capacity);
    for (unsigned int group = 0u; group < groups; group += 1u)
    {
        if (!exact_frames_arith_group(work, values, &frame->index[starts[group]], starts[group + 1u] - starts[group],
                                      &frame->bound))
        {
            exact_frames_say("exact_counts: a group does not code\n");
            return 2;
        }
    }
    if (!exact_arith_encode_finish(work->arith, &frame->bits, &frame->totals))
    {
        exact_frames_say("exact_counts: the frame's code passes its room\n");
        return 2;
    }
    // a frame's loss is under 1.443 S / 2^56 bits, and S / 2^55 bounds it from above
    const unsigned long long ideal = frame->bound.bits + frame->bound.count_bits + frame->heads;
    if (frame->bits > (ideal + 1ULL + (frame->totals >> 55) + 1ULL))
    {
        exact_frames_say("exact_counts: a frame's code passes its bound\n");
        return 1;
    }
    exact_arith_decode_start(work->arith, frame->bytes, frame->bits);
    for (unsigned int group = 0u; group < groups; group += 1u)
    {
        if (!exact_frames_arith_ungroup(work, values, &frame->index[starts[group]], starts[group + 1u] - starts[group]))
        {
            exact_frames_say("exact_counts: a group does not decode\n");
            return 1;
        }
    }
    const unsigned long long pixels = tower->extent[0] * tower->extent[1] * tower->extent[2] * tower->extent[3];
    exact_tower_lower(tower, values, frame->line);
    for (unsigned long long i = 0ULL; i < pixels; i += 1ULL)
    {
        if (values[i] != original[i])
        {
            exact_frames_say("exact_counts: a frame does not read back\n");
            return 1;
        }
    }
    return 0;
}

// The frames coded by level into `out`, one arithmetic stream a frame, each decoded back and lowered against its
// samples. Each frame's bits are at max its C0 bits by level, its counts' and its heads', plus 1 and the loss. It
// prints those sums and the file's bytes. 0, or the exit code of the failure
int exact_frames_arith(char **argv)
{
    unsigned long long width = 0ULL;
    unsigned long long height = 0ULL;
    unsigned long long first = 0ULL;
    unsigned long long frames = 0ULL;
    if (!exact_frames_read(argv[3], &width) || !exact_frames_read(argv[4], &height) ||
        !exact_frames_read(argv[5], &first) || !exact_frames_read(argv[6], &frames) || (width == 0ULL) ||
        (height == 0ULL) || (width > (EXACT_COUNTS_TOTAL_MAX / height)))
    {
        exact_frames_say("exact_counts arith <frames.u16le> <width> <height> <first frame> <frames> <out>\n");
        return 2;
    }
    const unsigned long long pixels = width * height;
    ExactFramesArith work;
    work.counts = exact_counts_open(EXACT_COUNTS_TOTAL_MAX);
    work.arith = exact_arith_open(EXACT_COUNTS_SPAN_MAX);
    // each cell of a command ends with the command: the temporary tier
    work.symbols = (unsigned int *)platform_cell_taken(pixels * EMBED_SIZEOF(unsigned int), EXACT_FRAMES_PLACE,
                                                       PLATFORM_TIER_TEMPORARY);
    work.histogram = (unsigned long long *)platform_cell_taken(EXACT_COUNTS_SPAN_MAX * EMBED_SIZEOF(unsigned long long),
                                                               EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    work.decoded = (unsigned long long *)platform_cell_taken(EXACT_COUNTS_SPAN_MAX * EMBED_SIZEOF(unsigned long long),
                                                             EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned char *raw =
        (unsigned char *)platform_cell_taken(pixels * 2ULL, EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    int *values = (int *)platform_cell_taken(pixels * EMBED_SIZEOF(int), EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    int *original = (int *)platform_cell_taken(pixels * EMBED_SIZEOF(int), EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    const unsigned long long tower_extent[4] = {1ULL, 1ULL, height, width};
    int *line = (int *)platform_cell_taken(tower_host_scratch_ints(tower_extent) * EMBED_SIZEOF(int),
                                           EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned long long *index = (unsigned long long *)platform_cell_taken(pixels * EMBED_SIZEOF(unsigned long long),
                                                                          EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    // a frame's code is under 3 bytes a sample: 16 bits of value and the counts of each group
    const unsigned long long capacity = (pixels * 3ULL) + 4096ULL;
    unsigned char *bytes = (unsigned char *)platform_cell_taken(capacity, EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned long long ideal = 0ULL;
    unsigned long long bits = 0ULL;
    unsigned long long file_bytes = 0ULL;
    unsigned long long totals = 0ULL;
    int status = 2;
    if ((work.counts == 0) || (work.arith == 0) || (work.symbols == 0) || (work.histogram == 0) ||
        (work.decoded == 0) || (raw == 0) || (values == 0) || (original == 0) || (line == 0) || (index == 0) ||
        (bytes == 0))
    {
        exact_frames_say("exact_counts: the pool cannot hold the work\n");
    }
    else if (!platform_file_written(argv[7], raw, 0ULL))
    {
        exact_frames_say("exact_counts: the code's file cannot be written\n");
    }
    else
    {
        status = 0;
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
        for (unsigned long long i = 0ULL; i < pixels; i += 1ULL)
        {
            original[i] = (int)raw[2ULL * i] | ((int)raw[(2ULL * i) + 1ULL] << 8);
            values[i] = original[i];
        }
        const unsigned long long extent[4] = {1ULL, 1ULL, height, width};
        ExactTower tower;
        exact_tower_plan(extent, &tower);
        if (!exact_tower_lift(&tower, values, line))
        {
            exact_frames_say("exact_counts: the tower refuses the frame\n");
            status = 2;
            continue;
        }
        ExactFramesArithFrame one = {bytes, capacity, index, line, {0ULL, 0ULL}, 0ULL, 0ULL, 0ULL};
        status = exact_frames_arith_frame(&work, &tower, values, original, &one);
        const unsigned long long frame_ideal = one.bound.bits + one.bound.count_bits + one.heads;
        const unsigned long long frame_bits = one.bits;
        const unsigned long long frame_totals = one.totals;
        const unsigned long long frame_bytes = (frame_bits + 7ULL) / 8ULL;
        if ((status == 0) && !platform_file_appended(argv[7], bytes, frame_bytes))
        {
            exact_frames_say("exact_counts: the code's file cannot be written\n");
            status = 2;
        }
        ideal += frame_ideal;
        bits += frame_bits;
        file_bytes += frame_bytes;
        totals += frame_totals;
    }
    if (status == 0)
    {
        exact_frames_say("frames\t");
        exact_frames_number(frames);
        exact_frames_say("\nC0 bits by level, with the counts and 64 bits of heads a group\t");
        exact_frames_number(ideal);
        exact_frames_say("\ncode bits\t");
        exact_frames_number(bits);
        exact_frames_say("\nsum of the steps' totals, the loss under it over 2^55 bits\t");
        exact_frames_number(totals);
        exact_frames_say("\nfile bytes\t");
        exact_frames_number(file_bytes);
        exact_frames_say("\nevery frame read back sample for sample\n");
    }
    platform_cell_released(bytes, EXACT_FRAMES_PLACE);
    platform_cell_released(index, EXACT_FRAMES_PLACE);
    platform_cell_released(line, EXACT_FRAMES_PLACE);
    platform_cell_released(original, EXACT_FRAMES_PLACE);
    platform_cell_released(values, EXACT_FRAMES_PLACE);
    platform_cell_released(raw, EXACT_FRAMES_PLACE);
    platform_cell_released(work.decoded, EXACT_FRAMES_PLACE);
    platform_cell_released(work.histogram, EXACT_FRAMES_PLACE);
    platform_cell_released(work.symbols, EXACT_FRAMES_PLACE);
    exact_arith_close(work.arith);
    exact_counts_close(work.counts);
    return status;
}

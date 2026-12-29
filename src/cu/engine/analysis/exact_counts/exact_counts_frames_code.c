// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// exact_counts_frames_code.c: the code of frames. Each decomposition level is one group, with its counts and its
// arrangement as ranks
#include "exact_counts_frames.h"

// the low `bits` bits of a number of `used` limbs: 1, or 0 where the stream has no room
static int exact_bits_put(ExactBits *stream, const unsigned int *limbs, unsigned long long used,
                          unsigned long long bits)
{
    if ((stream->at + bits) > (stream->capacity * 8ULL))
    {
        return 0;
    }
    for (unsigned long long bit = 0ULL; bit < bits; bit += 1ULL)
    {
        const unsigned long long limb = bit / 32ULL;
        if ((limb < used) && (((limbs[limb] >> (bit % 32ULL)) & 1u) != 0u))
        {
            stream->bytes[stream->at / 8ULL] |= (unsigned char)(1u << (stream->at % 8ULL));
        }
        stream->at += 1ULL;
    }
    return 1;
}

static int exact_bits_put_word(ExactBits *stream, unsigned int word)
{
    return exact_bits_put(stream, &word, 1ULL, 32ULL);
}

// `bits` bits into a number of (bits + 31) / 32 limbs, its used limbs into `used`: 1, or 0 past the stream's end
static int exact_bits_get(ExactBits *stream, unsigned int *limbs, unsigned long long bits, unsigned long long *used)
{
    if ((stream->at + bits) > (stream->capacity * 8ULL))
    {
        return 0;
    }
    const unsigned long long limbs_count = (bits + 31ULL) / 32ULL;
    for (unsigned long long limb = 0ULL; limb < limbs_count; limb += 1ULL)
    {
        limbs[limb] = 0u;
    }
    for (unsigned long long bit = 0ULL; bit < bits; bit += 1ULL)
    {
        if (((stream->bytes[stream->at / 8ULL] >> (stream->at % 8ULL)) & 1u) != 0u)
        {
            limbs[bit / 32ULL] |= 1u << (bit % 32ULL);
        }
        stream->at += 1ULL;
    }
    unsigned long long count = limbs_count;
    while ((count > 0ULL) && (limbs[count - 1ULL] == 0u))
    {
        count -= 1ULL;
    }
    *used = count;
    return 1;
}

static unsigned int exact_bits_get_word(ExactBits *stream)
{
    unsigned int word = 0u;
    unsigned long long used = 0ULL;
    (void)exact_bits_get(stream, &word, 32ULL, &used);
    return word;
}

// One group into the stream. It writes its least value and its span of values, 32 bits each. Then it writes the rank
// of its counts as stars and bars, and the rank of its arrangement. 1, or 0 where a step does not fit
int exact_frames_code_group(ExactFramesCode *work, const int *values, const unsigned long long *index,
                            unsigned long long n, ExactBits *stream)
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
    if (!exact_bits_put_word(stream, (unsigned int)least) || !exact_bits_put_word(stream, (unsigned int)span))
    {
        return 0;
    }
    work->header_bits += 64ULL;
    // the counts as stars and bars: c_v zeros for each value, a one between two values
    unsigned long long length = 0ULL;
    for (unsigned long long value = 0ULL; value < span; value += 1ULL)
    {
        for (unsigned long long star = 0ULL; star < work->histogram[value]; star += 1ULL)
        {
            work->decoded[length] = 0u;
            length += 1ULL;
        }
        if ((value + 1ULL) < span)
        {
            work->decoded[length] = 1u;
            length += 1ULL;
        }
    }
    const unsigned long long stars_and_bars[2] = {n, span - 1ULL};
    unsigned long long rank_limbs = 0ULL;
    unsigned long long bits = 0ULL;
    if (!exact_code_encode(work->code, work->decoded, length, stars_and_bars, 2ULL, work->rank, &rank_limbs, &bits) ||
        !exact_bits_put(stream, work->rank, rank_limbs, bits))
    {
        return 0;
    }
    work->count_bits += bits;
    if (!exact_code_encode(work->code, work->symbols, n, work->histogram, span, work->rank, &rank_limbs, &bits) ||
        !exact_bits_put(stream, work->rank, rank_limbs, bits))
    {
        return 0;
    }
    work->rank_bits += bits;
    return 1;
}

// One group out of the stream into `values` at its indexes. 1, or 0 where a step does not fit or the stream is wrong
int exact_frames_decode_group(ExactFramesCode *work, int *values, const unsigned long long *index, unsigned long long n,
                              ExactBits *stream)
{
    const long long least = (long long)(int)exact_bits_get_word(stream);
    const unsigned long long span = exact_bits_get_word(stream);
    if ((span == 0ULL) || (span > EXACT_COUNTS_SPAN_MAX))
    {
        return 0;
    }
    const unsigned long long length = n + span - 1ULL;
    const unsigned long long stars_and_bars[2] = {n, span - 1ULL};
    unsigned long long bits = 0ULL;
    unsigned long long used = 0ULL;
    if (!exact_counts_multinomial_bits(work->counts, length, stars_and_bars, 2ULL, &bits) ||
        !exact_bits_get(stream, work->rank, bits, &used) ||
        !exact_code_decode(work->code, work->rank, used, length, stars_and_bars, 2ULL, work->decoded))
    {
        return 0;
    }
    unsigned long long value = 0ULL;
    for (unsigned long long at = 0ULL; at < span; at += 1ULL)
    {
        work->histogram[at] = 0ULL;
    }
    for (unsigned long long at = 0ULL; at < length; at += 1ULL)
    {
        if (work->decoded[at] == 0u)
        {
            work->histogram[value] += 1ULL;
        }
        else
        {
            value += 1ULL;
        }
    }
    unsigned long long parts_count = 0ULL;
    unsigned long long *parts = (unsigned long long *)work->decoded;
    for (unsigned long long at = 0ULL; at < span; at += 1ULL)
    {
        if (work->histogram[at] != 0ULL)
        {
            parts[parts_count] = work->histogram[at];
            parts_count += 1ULL;
        }
    }
    if (!exact_counts_multinomial_bits(work->counts, n, parts, parts_count, &bits) ||
        !exact_bits_get(stream, work->rank, bits, &used) ||
        !exact_code_decode(work->code, work->rank, used, n, work->histogram, span, work->symbols))
    {
        return 0;
    }
    for (unsigned long long i = 0ULL; i < n; i += 1ULL)
    {
        values[index[i]] = (int)((long long)work->symbols[i] + least);
    }
    return 1;
}

void exact_frames_code_close(ExactFramesCode *work)
{
    exact_counts_close(work->counts);
    exact_code_close(work->code);
    platform_cell_released(work->symbols, EXACT_FRAMES_PLACE);
    platform_cell_released(work->decoded, EXACT_FRAMES_PLACE);
    platform_cell_released(work->rank, EXACT_FRAMES_PLACE);
    platform_cell_released(work->histogram, EXACT_FRAMES_PLACE);
}

// The frames coded by level into `out`, each decoded back and lowered against its samples. It prints the bits of each
// part of the code and the file's bytes. 0, or the exit code of the failure
int exact_frames_code(char **argv)
{
    unsigned long long width = 0ULL;
    unsigned long long height = 0ULL;
    unsigned long long first = 0ULL;
    unsigned long long frames = 0ULL;
    if (!exact_frames_read(argv[3], &width) || !exact_frames_read(argv[4], &height) ||
        !exact_frames_read(argv[5], &first) || !exact_frames_read(argv[6], &frames) || (width == 0ULL) ||
        (height == 0ULL) || (width > (EXACT_COUNTS_TOTAL_MAX / height)))
    {
        exact_frames_say("exact_counts code <frames.u16le> <width> <height> <first frame> <frames> <out>\n");
        return 2;
    }
    const unsigned long long pixels = width * height;
    // the stars and bars of a group: its values and a bar between two values of its span
    const unsigned long long longest = pixels + EXACT_COUNTS_SPAN_MAX;
    ExactFramesCode work;
    work.pixels = pixels;
    work.header_bits = 0ULL;
    work.count_bits = 0ULL;
    work.rank_bits = 0ULL;
    work.counts = exact_counts_open((longest < EXACT_COUNTS_TOTAL_MAX) ? longest : EXACT_COUNTS_TOTAL_MAX);
    work.code = exact_code_open(longest, EXACT_COUNTS_SPAN_MAX);
    // each cell of a command ends with the command: the temporary tier
    work.symbols = (unsigned int *)platform_cell_taken(pixels * EMBED_SIZEOF(unsigned int), EXACT_FRAMES_PLACE,
                                                       PLATFORM_TIER_TEMPORARY);
    // the stars and bars of a group, and the parts of its counts, 64 bits each, in one cell
    work.decoded = (unsigned int *)platform_cell_taken(longest * EMBED_SIZEOF(unsigned long long), EXACT_FRAMES_PLACE,
                                                       PLATFORM_TIER_TEMPORARY);
    work.rank = (unsigned int *)platform_cell_taken(longest * EMBED_SIZEOF(unsigned long long), EXACT_FRAMES_PLACE,
                                                    PLATFORM_TIER_TEMPORARY);
    work.histogram = (unsigned long long *)platform_cell_taken(EXACT_COUNTS_SPAN_MAX * EMBED_SIZEOF(unsigned long long),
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
    ExactBits stream = {0, (pixels * 3ULL) + 4096ULL, 0ULL};
    stream.bytes = (unsigned char *)platform_cell_taken(stream.capacity, EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned long long starts[TOWER_FLOORS_MAX + 2u];
    unsigned long long file_bytes = 0ULL;
    int status = 2;
    if ((work.counts == 0) || (work.code == 0) || (work.symbols == 0) || (work.decoded == 0) || (work.rank == 0) ||
        (work.histogram == 0) || (raw == 0) || (values == 0) || (original == 0) || (line == 0) || (index == 0) ||
        (stream.bytes == 0))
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
        for (unsigned long long at = 0ULL; at < stream.capacity; at += 1ULL)
        {
            stream.bytes[at] = 0u;
        }
        stream.at = 0ULL;
        if (!exact_tower_lift(&tower, values, line))
        {
            exact_frames_say("exact_counts: the tower refuses the frame\n");
            status = 2;
            continue;
        }
        const unsigned int groups = exact_frames_groups(&tower, index, starts);
        for (unsigned int group = 0u; (status == 0) && (group < groups); group += 1u)
        {
            if (!exact_frames_code_group(&work, values, &index[starts[group]], starts[group + 1u] - starts[group],
                                         &stream))
            {
                exact_frames_say("exact_counts: a group does not code\n");
                status = 2;
            }
        }
        const unsigned long long frame_bytes = (stream.at + 7ULL) / 8ULL;
        // the decode reads the frame back from its bytes alone, then lowers it against the samples
        ExactBits reread = {stream.bytes, frame_bytes, 0ULL};
        for (unsigned int group = 0u; (status == 0) && (group < groups); group += 1u)
        {
            if (!exact_frames_decode_group(&work, values, &index[starts[group]], starts[group + 1u] - starts[group],
                                           &reread))
            {
                exact_frames_say("exact_counts: a group does not decode\n");
                status = 1;
            }
        }
        if (status == 0)
        {
            exact_tower_lower(&tower, values, line);
            for (unsigned long long i = 0ULL; i < pixels; i += 1ULL)
            {
                if (values[i] != original[i])
                {
                    exact_frames_say("exact_counts: a frame does not read back\n");
                    status = 1;
                    break;
                }
            }
        }
        if ((status == 0) && !platform_file_appended(argv[7], stream.bytes, frame_bytes))
        {
            exact_frames_say("exact_counts: the code's file cannot be written\n");
            status = 2;
        }
        file_bytes += frame_bytes;
    }
    if (status == 0)
    {
        exact_frames_say("header bits\t");
        exact_frames_number(work.header_bits);
        exact_frames_say("\ncount bits\t");
        exact_frames_number(work.count_bits);
        exact_frames_say("\nrank bits\t");
        exact_frames_number(work.rank_bits);
        exact_frames_say("\nfile bytes\t");
        exact_frames_number(file_bytes);
        exact_frames_say("\nevery frame read back sample for sample\n");
    }
    platform_cell_released(stream.bytes, EXACT_FRAMES_PLACE);
    platform_cell_released(index, EXACT_FRAMES_PLACE);
    platform_cell_released(line, EXACT_FRAMES_PLACE);
    platform_cell_released(original, EXACT_FRAMES_PLACE);
    platform_cell_released(values, EXACT_FRAMES_PLACE);
    platform_cell_released(raw, EXACT_FRAMES_PLACE);
    exact_frames_code_close(&work);
    return status;
}

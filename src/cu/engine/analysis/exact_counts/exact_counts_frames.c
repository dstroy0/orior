// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// exact_counts_frames.c: the program of exact_counts on frames of 16-bit samples, little endian, one after another.
// For each frame it prints F1, the count of its values as one group. It also prints F2, the counts of the decomposition
// levels of the engine's lifting transform, the 5/3 of tower.cu. Each comes with the bits that state its counts. The
// total of each column follows. Each is an integer of bits, exact.
//
//     exact_counts <frames.u16le> <width> <height> <first frame> <frames>
#include "exact_counts_frames.h"

// The code by pixel level holds every frame of a sequence and a coder of the largest group at once, near 1 GB for
// HeLa's 92 frames. The pool takes its pages as the program touches them
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 31;
}

void exact_frames_say(const char *text)
{
    unsigned long long length = 0ULL;
    while (text[length] != '\0')
    {
        length += 1ULL;
    }
    platform_terminal_write(0, text, length);
}

void exact_frames_number(unsigned long long number)
{
    char digits[20];
    unsigned int at = 20u;
    do
    {
        at -= 1u;
        digits[at] = (char)('0' + (number % 10ULL));
        number /= 10ULL;
    } while (number != 0ULL);
    platform_terminal_write(0, digits + at, 20ULL - at);
}

// A decimal argument, digits only: 1, or 0 where it holds anything else or passes 2^64
int exact_frames_read(const char *text, unsigned long long *out)
{
    unsigned long long value = 0ULL;
    if (*text == '\0')
    {
        return 0;
    }
    for (; *text != '\0'; text += 1)
    {
        if ((*text < '0') || (*text > '9'))
        {
            return 0;
        }
        const unsigned long long digit = (unsigned long long)(*text - '0');
        if (value > ((0xFFFFFFFFFFFFFFFFULL - digit) / 10ULL))
        {
            return 0;
        }
        value = (value * 10ULL) + digit;
    }
    *out = value;
    return 1;
}
static void exact_frames_row(unsigned long long first, unsigned long long pixels, const ExactCountsBound *f1,
                             const ExactCountsBound *f2)
{
    exact_frames_number(first);
    exact_frames_say("\t");
    exact_frames_number(pixels);
    exact_frames_say("\t");
    exact_frames_number(f1->bits);
    exact_frames_say("\t");
    exact_frames_number(f1->count_bits);
    exact_frames_say("\t");
    exact_frames_number(f2->bits);
    exact_frames_say("\t");
    exact_frames_number(f2->count_bits);
    exact_frames_say("\n");
}

// The bounds of each frame and their totals: 0, or the exit code of the failure
static int exact_frames_bounds(int argc, char **argv)
{
    unsigned long long width = 0ULL;
    unsigned long long height = 0ULL;
    unsigned long long first = 0ULL;
    unsigned long long frames = 0ULL;
    if ((argc != 6) || !exact_frames_read(argv[2], &width) || !exact_frames_read(argv[3], &height) ||
        !exact_frames_read(argv[4], &first) || !exact_frames_read(argv[5], &frames) || (width == 0ULL) ||
        (height == 0ULL) || (width > (EXACT_COUNTS_TOTAL_MAX / height)))
    {
        exact_frames_say("exact_counts <frames.u16le> <width> <height> <first frame> <frames>\n");
        return 2;
    }
    const unsigned long long pixels = width * height;
    // the counts' statement reaches n + K - 1, with K at most the span of a group
    const unsigned long long total_max = (pixels + EXACT_COUNTS_SPAN_MAX < EXACT_COUNTS_TOTAL_MAX)
                                             ? (pixels + EXACT_COUNTS_SPAN_MAX)
                                             : EXACT_COUNTS_TOTAL_MAX;
    ExactCountsCtx *counts = exact_counts_open(total_max);
    // each cell of a command ends with the command: the temporary tier
    unsigned char *raw =
        (unsigned char *)platform_cell_taken(pixels * 2ULL, EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    int *values = (int *)platform_cell_taken(pixels * EMBED_SIZEOF(int), EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    const unsigned long long tower_extent[4] = {1ULL, 1ULL, height, width};
    int *line = (int *)platform_cell_taken(tower_host_scratch_ints(tower_extent) * EMBED_SIZEOF(int),
                                           EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned long long *index = (unsigned long long *)platform_cell_taken(pixels * EMBED_SIZEOF(unsigned long long),
                                                                          EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    if ((counts == 0) || (raw == 0) || (values == 0) || (line == 0) || (index == 0))
    {
        exact_frames_say("exact_counts: the pool cannot hold the work\n");
        return 2;
    }
    ExactCountsBound f1_total = {0ULL, 0ULL};
    ExactCountsBound f2_total = {0ULL, 0ULL};
    exact_frames_say("frame\tpixels\tF1\tF1 counts\tF2 by level\tF2 counts\n");
    for (unsigned long long frame = first; frame < (first + frames); frame += 1ULL)
    {
        unsigned long long got = 0ULL;
        if (!platform_file_read_at(argv[1], frame * pixels * 2ULL, raw, pixels * 2ULL, &got) ||
            (got != (pixels * 2ULL)))
        {
            exact_frames_say("exact_counts: the file ends before the frame\n");
            return 2;
        }
        for (unsigned long long i = 0ULL; i < pixels; i += 1ULL)
        {
            values[i] = (int)raw[2ULL * i] | ((int)raw[(2ULL * i) + 1ULL] << 8);
        }
        ExactCountsBound f1 = {0ULL, 0ULL};
        ExactCountsBound f2 = {0ULL, 0ULL};
        if (!exact_counts_group(counts, values, 0, pixels, &f1))
        {
            exact_frames_say("exact_counts: a count of the values does not fit\n");
            return 2;
        }
        const unsigned long long extent[4] = {1ULL, 1ULL, height, width};
        ExactTower tower;
        exact_tower_plan(extent, &tower);
        if (!exact_tower_lift(&tower, values, line) || !exact_frames_tower(counts, &tower, values, index, &f2))
        {
            exact_frames_say("exact_counts: a count of the levels does not fit\n");
            return 2;
        }
        exact_frames_row(frame, pixels, &f1, &f2);
        f1_total.bits += f1.bits;
        f1_total.count_bits += f1.count_bits;
        f2_total.bits += f2.bits;
        f2_total.count_bits += f2.count_bits;
    }
    exact_frames_say("total\t");
    exact_frames_number(pixels * frames);
    exact_frames_say("\t");
    exact_frames_number(f1_total.bits);
    exact_frames_say("\t");
    exact_frames_number(f1_total.count_bits);
    exact_frames_say("\t");
    exact_frames_number(f2_total.bits);
    exact_frames_say("\t");
    exact_frames_number(f2_total.count_bits);
    exact_frames_say("\n");
    platform_cell_released(index, EXACT_FRAMES_PLACE);
    platform_cell_released(line, EXACT_FRAMES_PLACE);
    platform_cell_released(values, EXACT_FRAMES_PLACE);
    platform_cell_released(raw, EXACT_FRAMES_PLACE);
    exact_counts_close(counts);
    return 0;
}

static int exact_frames_same(const char *left, const char *right)
{
    while ((*left != '\0') && (*left == *right))
    {
        left += 1;
        right += 1;
    }
    return *left == *right;
}

int program_main(int argc, char **argv)
{
    if ((argc == 7) && exact_frames_same(argv[1], "transfer"))
    {
        return exact_frames_transfer(argv);
    }
    if ((argc == 8) && exact_frames_same(argv[1], "code"))
    {
        return exact_frames_code(argv);
    }
    if ((argc == 4) && exact_frames_same(argv[1], "dicom"))
    {
        return exact_frames_dicom(argv);
    }
    if ((argc == 8) && exact_frames_same(argv[1], "arith"))
    {
        return exact_frames_arith(argv);
    }
    if ((argc == 7) && exact_frames_same(argv[1], "bylevel"))
    {
        return exact_frames_by_level(argv);
    }
    if ((argc == 7) && exact_frames_same(argv[1], "fixed"))
    {
        return exact_frames_fixed(argv);
    }
    if ((argc == 8) && exact_frames_same(argv[1], "bylevelcode"))
    {
        return exact_frames_by_level_code(argv);
    }
    return exact_frames_bounds(argc, argv);
}

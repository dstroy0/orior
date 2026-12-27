// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// exact_counts_frames.c: the program of exact_counts on frames of 16-bit samples, little endian, one after another.
// For each frame it prints F1, the count of its values as one group. It also prints F2, the counts of the decomposition
// levels of the engine's lifting transform, the 5/3 of tower.cu. Each comes with the bits that state its counts. The
// total of each column follows. Each is an integer of bits, exact.
//
//     exact_counts <frames.u16le> <width> <height> <first frame> <frames>
#include "../../../../../includes/base/exact_types/integers/exact_integer.h"
#include "../../../../../includes/codecs/inflate/inflate.h"
#include "../../../../../includes/codecs/tower/tower_lifting.h"
#include "../../../../../includes/compute/instrument/noise_detector/noise_detector_static.h"
#include "../../../../../includes/file_defs/kcr/kcr_codec.h"
#include "../../../../../includes/formats/dicom/dicom.h"
#include "../../../../../includes/platform/platform.h"
#include "exact_counts.h"

#define EXACT_FRAMES_PLACE platform_place_g_program_owner

// The code by pixel level holds every frame of a sequence and a coder of the largest group at once, near 1 GB for
// HeLa's 92 frames. The pool takes its pages as the program touches them
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 31;
}

static void exact_frames_say(const char *text)
{
    unsigned long long length = 0ULL;
    while (text[length] != '\0')
    {
        length += 1ULL;
    }
    platform_terminal_write(0, text, length);
}

static void exact_frames_number(unsigned long long number)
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
static int exact_frames_read(const char *text, unsigned long long *out)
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

// A lattice's extent, its strides and the engine's floors of it, which the counts, the lift and the coder read
typedef struct
{
    unsigned long long extent[4];
    unsigned long long stride[4];
    TowerFloors plan;
} ExactTower;

static void exact_tower_plan(const unsigned long long extent[4], ExactTower *tower)
{
    for (unsigned int axis = 0u; axis < 4u; axis += 1u)
    {
        tower->extent[axis] = extent[axis];
    }
    tower->stride[3] = 1ULL;
    tower->stride[2] = extent[3];
    tower->stride[1] = extent[2] * extent[3];
    tower->stride[0] = extent[1] * extent[2] * extent[3];
    tower_floors(extent, &tower->plan);
}

// The engine's 5/3 on the host, `line` the tower's scratch (tower_host_scratch_ints): 1, or 0 where a coefficient
// passes the limit
static int exact_tower_lift(const ExactTower *tower, int *values, int *line)
{
    unsigned int floors = 0u;
    return tower_host_lift(tower->extent, values, line, &floors) == 0L;
}

static void exact_tower_lower(const ExactTower *tower, int *values, int *line)
{
    (void)tower_host_lower(tower->extent, values, line);
}

// the indexes of one subband in raster order, after the `n` that `index` holds already: the count of both
static unsigned long long exact_frames_subband(const ExactTower *tower, const unsigned long long origin[4],
                                               const unsigned long long size[4], unsigned long long *index,
                                               unsigned long long n)
{
    for (unsigned long long t = 0ULL; t < size[0]; t += 1ULL)
    {
        for (unsigned long long z = 0ULL; z < size[1]; z += 1ULL)
        {
            for (unsigned long long y = 0ULL; y < size[2]; y += 1ULL)
            {
                for (unsigned long long x = 0ULL; x < size[3]; x += 1ULL)
                {
                    index[n] = ((origin[0] + t) * tower->stride[0]) + ((origin[1] + z) * tower->stride[1]) +
                               ((origin[2] + y) * tower->stride[2]) + ((origin[3] + x) * tower->stride[3]);
                    n += 1ULL;
                }
            }
        }
    }
    return n;
}

// F2 by decomposition level, as C0 takes it: the root, then each floor from the coarsest, the subbands of a floor one
// group
static int exact_frames_tower(ExactCountsCtx *counts, const ExactTower *tower, const int *values,
                              unsigned long long *index, ExactCountsBound *bound)
{
    unsigned long long origin[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    unsigned long long size[4];
    for (unsigned int axis = 0u; axis < 4u; axis += 1u)
    {
        size[axis] = (tower->plan.count == 0u)
                         ? tower->extent[axis]
                         : ((tower->plan.step[tower->plan.count - 1u].extent[axis] + 1ULL) / 2ULL);
    }
    if (!exact_counts_group(counts, values, index, exact_frames_subband(tower, origin, size, index, 0ULL), bound))
    {
        return 0;
    }
    for (unsigned int level = tower->plan.count; level > 0u; level -= 1u)
    {
        const unsigned long long *extent = tower->plan.step[level - 1u].extent;
        const unsigned int split = tower_split(extent);
        unsigned long long n = 0ULL;
        for (unsigned int high = 1u; high < 16u; high += 1u)
        {
            if ((high & ~split) == 0u)
            {
                tower_subband(extent, split, high, origin, size);
                n = exact_frames_subband(tower, origin, size, index, n);
            }
        }
        if (!exact_counts_group(counts, values, index, n, bound))
        {
            return 0;
        }
    }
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

static void exact_frames_signed(long long number)
{
    if (number < 0LL)
    {
        exact_frames_say("-");
        // the magnitude of a sum here is under 2^63, and its negation fits
        exact_frames_number((unsigned long long)(-number));
    }
    else
    {
        exact_frames_number((unsigned long long)number);
    }
}

// An exact integer of `limbs` limbs of 32 bits, least first, in decimal: a copy divided by 10 a digit at a time
static void exact_frames_wide(const unsigned int *number, unsigned int limbs)
{
    unsigned int copy[EXACT_TRANSFER_LINE_LIMBS];
    char digits[(EXACT_TRANSFER_LINE_LIMBS * 10u) + 1u];
    unsigned int used = (limbs < EXACT_TRANSFER_LINE_LIMBS) ? limbs : EXACT_TRANSFER_LINE_LIMBS;
    for (unsigned int at = 0u; at < used; at += 1u)
    {
        copy[at] = number[at];
    }
    unsigned int count = 0u;
    do
    {
        unsigned long long rest = 0ULL;
        for (unsigned int at = used; at > 0u; at -= 1u)
        {
            const unsigned long long current = (rest << 32u) | copy[at - 1u];
            copy[at - 1u] = (unsigned int)(current / 10ULL);
            rest = current % 10ULL;
        }
        digits[count] = (char)('0' + rest);
        count += 1u;
        while ((used > 0u) && (copy[used - 1u] == 0u))
        {
            used -= 1u;
        }
    } while (used > 0u);
    char text[(EXACT_TRANSFER_LINE_LIMBS * 10u) + 1u];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        text[at] = digits[count - 1u - at];
    }
    platform_terminal_write(0, text, count);
}

static void exact_frames_sums_row(const char *table, unsigned long long level, const ExactTransferSums *sums)
{
    exact_frames_say(table);
    exact_frames_say("\t");
    exact_frames_number(level);
    exact_frames_say("\t");
    exact_frames_number(sums->pairs);
    exact_frames_say("\t");
    exact_frames_signed(sums->sum);
    exact_frames_say("\t");
    exact_frames_number(sums->squares);
    exact_frames_say("\n");
}

// An exact integer with its sign, in decimal
static void exact_frames_exact(const OriorExactInteger *value)
{
    if (value->sign < 0)
    {
        exact_frames_say("-");
    }
    exact_frames_wide(value->limb, EXACT_TRANSFER_LINE_LIMBS);
}

// 1000 numerator / denominator, rounded toward zero, in decimal
static int exact_frames_thousandths(const OriorExactInteger *numerator, const OriorExactInteger *denominator)
{
    OriorExactInteger scaled;
    OriorExactInteger thousand;
    OriorExactInteger quotient;
    OriorExactInteger remainder;
    orior_exact_from_i64(1000, &thousand);
    if ((orior_exact_multiply(numerator, &thousand, &scaled) != ORIOR_EXACT_OK) ||
        (orior_exact_divide(&scaled, denominator, &quotient, &remainder) != ORIOR_EXACT_OK))
    {
        return 0;
    }
    exact_frames_exact(&quotient);
    return 1;
}

// The least-squares line of a table's squares over its levels, each level its pairs at its place (exact_types'
// line). It prints the slope and the intercept over their denominator, and each in thousandths. 1, or 0 where a sum
// does not fit or the levels do not span two
static int exact_frames_fit(const char *table, const ExactTransferCtx *transfer, unsigned long long levels,
                            const ExactTransferSums *(*sums_of)(const ExactTransferCtx *, unsigned long long))
{
    OriorExactLineSums sums;
    orior_exact_line_sums_zero(&sums);
    for (unsigned long long level = 0ULL; level < levels; level += 1ULL)
    {
        const ExactTransferSums *const one = sums_of(transfer, level);
        if (one->pairs == 0ULL)
        {
            continue;
        }
        // a level's squares are under 2^29 pairs times 2^34, below 2^63
        OriorExactInteger total;
        orior_exact_from_i64((embed_i64)one->squares, &total);
        if (orior_exact_line_sums_add(&sums, one->pairs, level, &total) != ORIOR_EXACT_OK)
        {
            return 0;
        }
    }
    OriorExactLine line;
    if (orior_exact_line_fit(&sums, 1ULL, 1ULL, &line) != ORIOR_EXACT_OK)
    {
        return 0;
    }
    exact_frames_say("fit\t");
    exact_frames_say(table);
    exact_frames_say("\tslope\t");
    exact_frames_exact(&line.slope);
    exact_frames_say("\tintercept\t");
    exact_frames_exact(&line.intercept);
    exact_frames_say("\tdenominator\t");
    exact_frames_exact(&line.denominator);
    exact_frames_say("\tslope in thousandths\t");
    const int slope = exact_frames_thousandths(&line.slope, &line.denominator);
    exact_frames_say("\tintercept in thousandths\t");
    const int intercept = exact_frames_thousandths(&line.intercept, &line.denominator);
    exact_frames_say("\n");
    return slope && intercept;
}

// The photon transfer sums of the frames from `first`, each frame with the one before it. It prints one row for each
// level that holds a pair. Then it prints the line of each table's squares over its levels. Noise of gain g and read
// variance R^2 gives the time table the slope g and the intercept 2 R^2.
//
// The neighbor table has the slope g and the intercept 4 R^2. Last come the lines of the static pixels alone, the noise
// detector's mask over the frames. 0, or the exit code of the failure
static int exact_frames_transfer(char **argv)
{
    unsigned long long width = 0ULL;
    unsigned long long height = 0ULL;
    unsigned long long first = 0ULL;
    unsigned long long frames = 0ULL;
    if (!exact_frames_read(argv[3], &width) || !exact_frames_read(argv[4], &height) ||
        !exact_frames_read(argv[5], &first) || !exact_frames_read(argv[6], &frames) || (width == 0ULL) ||
        (height == 0ULL) || (frames < 2ULL) || (frames > 65536ULL) || (width > (EXACT_COUNTS_TOTAL_MAX / height)))
    {
        exact_frames_say("exact_counts transfer <frames.u16le> <width> <height> <first frame> <frames>\n");
        return 2;
    }
    const unsigned long long pixels = width * height;
    ExactTransferCtx *transfer = exact_transfer_open();
    ExactTransferCtx *still = exact_transfer_open();
    // every frame at once: the mask reads each pixel over all of them
    unsigned char *raw =
        (unsigned char *)platform_cell_taken(pixels * 2ULL, EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned short *volume = (unsigned short *)platform_cell_taken(frames * pixels * EMBED_SIZEOF(unsigned short),
                                                                   EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned char *mask = (unsigned char *)platform_cell_taken(pixels, EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned long long ceiling = 0ULL;
    unsigned long long members = 0ULL;
    int status = 2;
    if ((transfer == 0) || (still == 0) || (raw == 0) || (volume == 0) || (mask == 0))
    {
        exact_frames_say("exact_counts: the pool cannot hold the work\n");
    }
    else
    {
        status = 0;
        for (unsigned long long frame = 0ULL; (status == 0) && (frame < frames); frame += 1ULL)
        {
            unsigned long long got = 0ULL;
            if (!platform_file_read_at(argv[2], (first + frame) * pixels * 2ULL, raw, pixels * 2ULL, &got) ||
                (got != (pixels * 2ULL)))
            {
                exact_frames_say("exact_counts: the file ends before the frame\n");
                status = 2;
                break;
            }
            unsigned short *const lanes = &volume[frame * pixels];
            for (unsigned long long i = 0ULL; i < pixels; i += 1ULL)
            {
                lanes[i] = (unsigned short)((unsigned int)raw[2ULL * i] | ((unsigned int)raw[(2ULL * i) + 1ULL] << 8));
            }
        }
    }
    // the quiet static pixels, as the detector's line and ladder passes take them
    if ((status == 0) && !noise_static_mask(volume, frames, pixels, 1u, mask, &ceiling, EXACT_FRAMES_PLACE))
    {
        exact_frames_say("exact_counts: the pool cannot hold the static mask\n");
        status = 2;
    }
    for (unsigned long long i = 0ULL; (status == 0) && (i < pixels); i += 1ULL)
    {
        members += mask[i];
    }
    for (unsigned long long frame = 1ULL; (status == 0) && (frame < frames); frame += 1ULL)
    {
        const unsigned short *const before = &volume[(frame - 1ULL) * pixels];
        const unsigned short *const after = &volume[frame * pixels];
        if (!exact_transfer_add(transfer, before, after, width, height, 0) ||
            !exact_transfer_add(still, before, after, width, height, mask))
        {
            exact_frames_say("exact_counts: a level passes 2^29 pairs\n");
            status = 2;
        }
    }
    if (status == 0)
    {
        exact_frames_say("table\tlevel\tpairs\tsum\tsquares\n");
        for (unsigned long long level = 0ULL; level < EXACT_TRANSFER_LEVELS; level += 1ULL)
        {
            if (exact_transfer_time(transfer, level)->pairs != 0ULL)
            {
                exact_frames_sums_row("time", level, exact_transfer_time(transfer, level));
            }
        }
        for (unsigned long long level = 0ULL; level < EXACT_TRANSFER_NEIGHBOR_LEVELS; level += 1ULL)
        {
            if (exact_transfer_neighbor(transfer, level)->pairs != 0ULL)
            {
                exact_frames_sums_row("neighbor", level, exact_transfer_neighbor(transfer, level));
            }
        }
        static const char *const LINE_NAMES[EXACT_TRANSFER_LINE_SUMS] = {"squares", "rows", "columns", "plane"};
        for (unsigned int which = 0u; which < EXACT_TRANSFER_LINE_SUMS; which += 1u)
        {
            exact_frames_say("lines\t");
            exact_frames_say(LINE_NAMES[which]);
            exact_frames_say("\t");
            exact_frames_number(exact_transfer_frame_pairs(transfer));
            exact_frames_say("\t");
            exact_frames_wide(exact_transfer_line(transfer, which), EXACT_TRANSFER_LINE_LIMBS);
            exact_frames_say("\n");
        }
        exact_frames_say("static\tpixels\t");
        exact_frames_number(members);
        exact_frames_say("\tmeans up to\t");
        exact_frames_number(ceiling);
        exact_frames_say("\n");
        if (!exact_frames_fit("time", transfer, EXACT_TRANSFER_LEVELS, exact_transfer_time) ||
            !exact_frames_fit("neighbor", transfer, EXACT_TRANSFER_NEIGHBOR_LEVELS, exact_transfer_neighbor) ||
            !exact_frames_fit("static time", still, EXACT_TRANSFER_LEVELS, exact_transfer_time) ||
            !exact_frames_fit("static neighbor", still, EXACT_TRANSFER_NEIGHBOR_LEVELS, exact_transfer_neighbor))
        {
            exact_frames_say("exact_counts: a line does not fit\n");
            status = 2;
        }
    }
    platform_cell_released(mask, EXACT_FRAMES_PLACE);
    platform_cell_released(volume, EXACT_FRAMES_PLACE);
    platform_cell_released(raw, EXACT_FRAMES_PLACE);
    exact_transfer_close(still);
    exact_transfer_close(transfer);
    return status;
}

// ---- the code of frames: each decomposition level one group, its counts and its arrangement as ranks ----

// A stream of bits, least bit of each byte first. Its bytes start at 0
typedef struct
{
    unsigned char *bytes;
    unsigned long long capacity;
    unsigned long long at;
} ExactBits;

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

// The groups of a lifted frame, as F2 takes them: the root, then each floor's subbands from the coarsest. `index`
// gets their indexes in order and `starts` the first of each, with the end after them. The count of groups
static unsigned int exact_frames_groups(const ExactTower *tower, unsigned long long *index, unsigned long long *starts)
{
    unsigned long long origin[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    unsigned long long size[4];
    for (unsigned int axis = 0u; axis < 4u; axis += 1u)
    {
        size[axis] = (tower->plan.count == 0u)
                         ? tower->extent[axis]
                         : ((tower->plan.step[tower->plan.count - 1u].extent[axis] + 1ULL) / 2ULL);
    }
    unsigned int groups = 0u;
    starts[0] = 0ULL;
    unsigned long long n = exact_frames_subband(tower, origin, size, index, 0ULL);
    groups += 1u;
    starts[groups] = n;
    for (unsigned int level = tower->plan.count; level > 0u; level -= 1u)
    {
        const unsigned long long *extent = tower->plan.step[level - 1u].extent;
        const unsigned int split = tower_split(extent);
        for (unsigned int high = 1u; high < 16u; high += 1u)
        {
            if ((high & ~split) == 0u)
            {
                tower_subband(extent, split, high, origin, size);
                n = exact_frames_subband(tower, origin, size, index, n);
            }
        }
        groups += 1u;
        starts[groups] = n;
    }
    return groups;
}

// The cells of the code of frames
typedef struct
{
    ExactCountsCtx *counts;
    ExactCodeCtx *code;
    unsigned int *symbols;
    unsigned int *decoded;
    unsigned int *rank;
    unsigned long long *histogram;
    unsigned long long pixels;
    unsigned long long header_bits;
    unsigned long long count_bits;
    unsigned long long rank_bits;
} ExactFramesCode;

// One group into the stream. It writes its least value and its span of values, 32 bits each. Then it writes the rank
// of its counts as stars and bars, and the rank of its arrangement. 1, or 0 where a step does not fit
static int exact_frames_code_group(ExactFramesCode *work, const int *values, const unsigned long long *index,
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
static int exact_frames_decode_group(ExactFramesCode *work, int *values, const unsigned long long *index,
                                     unsigned long long n, ExactBits *stream)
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

static void exact_frames_code_close(ExactFramesCode *work)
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
static int exact_frames_code(char **argv)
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

// ---- the arithmetic code of frames: each decomposition level one group, through one stream a frame ----

// The cells of the arithmetic code of frames
typedef struct
{
    ExactCountsCtx *counts;
    ExactArithCtx *arith;
    unsigned int *symbols;
    unsigned long long *histogram;
    unsigned long long *decoded;
} ExactFramesArith;

// One group into the stream: its least value and its span as two words of 32 bits, its counts, then its symbols. Its
// C0 bits and those of its counts add to `bound`. 1, or 0 where a step does not fit
static int exact_frames_arith_group(ExactFramesArith *work, const int *values, const unsigned long long *index,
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
static int exact_frames_arith_ungroup(ExactFramesArith *work, int *values, const unsigned long long *index,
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

// The room of one frame's code and its sums: its C0 bound by level, its heads' bits, its code's bits and its steps'
// totals
typedef struct
{
    unsigned char *bytes;
    unsigned long long capacity;
    unsigned long long *index;
    int *line;
    ExactCountsBound bound;
    unsigned long long heads;
    unsigned long long bits;
    unsigned long long totals;
} ExactFramesArithFrame;

// A lifted frame `values` through one arithmetic stream, each level one group. The decode reads it back from its bits
// alone, then lowers it against `original`. The code is at max its C0 bits by level, its counts' and its heads', plus
// 1 and the loss. 0, 1 where the code does not read back or passes its bound, or 2 where a step does not fit
static int exact_frames_arith_frame(ExactFramesArith *work, const ExactTower *tower, int *values, const int *original,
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
static int exact_frames_arith(char **argv)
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
static int exact_frames_by_level(char **argv)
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
static int exact_frames_fixed(char **argv)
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
static int exact_frames_by_level_code(char **argv)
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

// ---- DICOM series read from a zip by the tree's own zip and DICOM modules, each slice coded ----

// the platform's file read, as the zip module reads an archive
static long long exact_dicom_read(const EngineFileRange *range)
{
    unsigned long long got = 0ULL;
    if (!platform_file_read_at(range->path, range->offset, range->out, range->bytes, &got))
    {
        return -1LL;
    }
    return (long long)got;
}

static long long exact_dicom_size(const char *path)
{
    unsigned long long bytes = 0ULL;
    return platform_file_size(path, &bytes) ? (long long)bytes : -1LL;
}

// a stored member's bytes, copied as they are
static long long exact_dicom_raw(const EngineBytesRequest *request)
{
    if ((request == 0) || (request->in_bytes > request->out_capacity))
    {
        return ENGINE_BYTES_ERROR;
    }
    for (unsigned long long at = 0ULL; at < request->in_bytes; at += 1ULL)
    {
        request->out[at] = request->in[at];
    }
    return (long long)request->in_bytes;
}

// Candidate contexts for the steps and the two modeled mantissa bits, each counted by Laplace's rule as kcr's own
// are. A step candidate keys class with the bucket, the third model's west and north lengths, the parent's length or
// the second model's context. Each then takes the step. A mantissa candidate keys class with the bucket, the lengths
// or the parent. Each then takes the length and the bit's place
#define EXACT_STEP_CANDIDATES 5u
#define EXACT_MANTISSA_CANDIDATES 3u
#define EXACT_CANDIDATES (EXACT_STEP_CANDIDATES + EXACT_MANTISSA_CANDIDATES)
#define EXACT_STEP_KEYS_BUCKET_LENGTHS (KCR_CLASSES * KCR_BUCKETS * KCR_THIRD_CONTEXTS)
#define EXACT_STEP_KEYS_LENGTHS (KCR_CLASSES * KCR_THIRD_CONTEXTS)
#define EXACT_STEP_KEYS_BUCKET_PARENT (KCR_CLASSES * KCR_BUCKETS * KCR_PARENT_LENGTHS)
#define EXACT_STEP_KEYS_LENGTHS_PARENT (KCR_CLASSES * KCR_THIRD_CONTEXTS * KCR_PARENT_LENGTHS)
#define EXACT_STEP_KEYS_SECOND (KCR_CLASSES * KCR_SECOND_CONTEXTS)
#define EXACT_MANTISSA_KEYS_BUCKET (KCR_CLASSES * KCR_BUCKETS)
#define EXACT_MANTISSA_KEYS_LENGTHS (KCR_CLASSES * KCR_THIRD_CONTEXTS)
#define EXACT_MANTISSA_KEYS_PARENT (KCR_CLASSES * KCR_PARENT_LENGTHS)

// The sums of the series that passed: F1, F2 by level with its counts, the heads, the code, kcr's bytes and the raw
// bytes
typedef struct
{
    ExactCountsBound f1;
    ExactCountsBound f2;
    unsigned long long heads;
    unsigned long long code_bits;
    unsigned long long code_bytes;
    unsigned long long kcr_bytes;
    ExactCountsBound f3;
    unsigned long long f3_heads;
    unsigned long long f3_bits;
    unsigned long long f3_bytes;
    unsigned long long token_bits;
    unsigned long long mantissa_bits;
    unsigned long long even_bits;
    unsigned long long sign_bits;
    unsigned long long even_context_bits;
    unsigned long long sign_decisions;
    // kcr's first model counted over the whole series. First each slice lifts alone, and the counts carry from slice
    // to slice. Then the series lifts as one volume, as the engine codes it, and kcr's own bytes on that volume follow
    unsigned long long carried_steps;
    unsigned long long carried_mantissas;
    unsigned long long carried_signs;
    unsigned long long volume_kcr_bytes;
    unsigned long long volume_steps;
    unsigned long long volume_mantissas;
    unsigned long long volume_even_bits;
    unsigned long long volume_signs;
    unsigned long long candidate_bits[EXACT_CANDIDATES];
    unsigned long long raw;
} ExactDicomTotals;

// kcr's binary decisions in the first model's contexts, as kcr_value_code makes them. The unary steps of a bit length
// take class, bucket and step. The two mantissa bits under the leading one take class, length and the bit above. The
// rest go at even odds. The sign takes class and its sign context
#define EXACT_TOKEN_STEPS (KCR_CLASSES * KCR_BUCKETS * KCR_TOKENS)
#define EXACT_TOKEN_MANTISSAS (KCR_CLASSES * KCR_TOKENS * 3u)
#define EXACT_TOKEN_SIGNS (KCR_CLASSES * KCR_SIGN_CONTEXTS)
// The bits that kcr codes at even odds, counted again in contexts of class, length and bit position. A count near
// the bits themselves says they are the noise's own draw. A count under them says a model has room there
#define EXACT_TOKEN_BIT_POSITIONS 32u
#define EXACT_TOKEN_EVENS (KCR_CLASSES * KCR_TOKENS * EXACT_TOKEN_BIT_POSITIONS)
#define EXACT_TOKEN_EVEN_FIRST (EXACT_TOKEN_STEPS + EXACT_TOKEN_MANTISSAS + EXACT_TOKEN_SIGNS)
#define EXACT_TOKEN_CONTEXTS (EXACT_TOKEN_EVEN_FIRST + EXACT_TOKEN_EVENS)

// Each binary context's decisions and its ones, and the bits at even odds. A context of n decisions with k ones
// codes them in ceil(log2((n + 1)! / (k! (n - k)!))) bits by Laplace's rule: the decoder counts as it goes, and so
// the code needs no sizes. That is C(n, k) and the k of n + 1 counts it spends
typedef struct
{
    unsigned long long decisions[EXACT_TOKEN_CONTEXTS];
    unsigned long long ones[EXACT_TOKEN_CONTEXTS];
    unsigned long long even;
    // the slices' decisions and ones summed over the series
    unsigned long long carried_decisions[EXACT_TOKEN_CONTEXTS];
    unsigned long long carried_ones[EXACT_TOKEN_CONTEXTS];
    // the candidates' decisions and ones, each candidate's contexts from its first, in cells of their own
    unsigned long long *candidate_decisions;
    unsigned long long *candidate_ones;
    unsigned long long first[EXACT_CANDIDATES + 1u];
} ExactDicomTokens;

// F3 in kcr's contexts: a context is the first model's class and bucket, as kcr_context_walk gives them
#define EXACT_DICOM_CONTEXTS (KCR_CLASSES * KCR_BUCKETS)

// The cells of F3. The walk gives each value's context and index in its order. The indexes then go in groups by
// context, in that order, and the decoded values take the same groups. Each context has its size, start and place
typedef struct
{
    unsigned int *context;
    unsigned long long *turn_at;
    unsigned long long *order;
    unsigned long long *identity;
    int *pool;
    unsigned long long sizes[EXACT_DICOM_CONTEXTS];
    unsigned long long decoded_sizes[EXACT_DICOM_CONTEXTS];
    unsigned long long starts[EXACT_DICOM_CONTEXTS + 1u];
    unsigned long long cursor[EXACT_DICOM_CONTEXTS];
    unsigned long long turns;
    int placing;
    int wrong;
} ExactDicomContexts;

// The cells of the series' work
typedef struct
{
    ExactFramesArith arith;
    unsigned char *volume;
    unsigned long long capacity;
    int *values;
    int *original;
    int *line;
    unsigned long long *index;
    unsigned char *bytes;
    unsigned long long bytes_capacity;
    KcrModel *model;
    ExactDicomContexts *contexts;
    ExactDicomTokens *tokens;
} ExactDicomWork;

// One slice through kcr's context coder on the same 5/3 coefficients, its model mixed as bench_kcr runs it, then
// decoded and lowered against its samples. The bytes, or 0 where the coder refuses the slice or it does not read back
static unsigned long long exact_dicom_kcr(ExactDicomWork *work, unsigned long long rows, unsigned long long columns)
{
    const unsigned long long pixels = rows * columns;
    const unsigned long long frame[4] = {1ULL, 1ULL, rows, columns};
    ExactTower tower;
    exact_tower_plan(frame, &tower);
    for (unsigned long long i = 0ULL; i < pixels; i += 1ULL)
    {
        work->values[i] = work->original[i];
    }
    if (!exact_tower_lift(&tower, work->values, work->line))
    {
        return 0ULL;
    }
    const KcrContextSource source = {0};
    KcrRange range;
    kcr_model_reset(work->model, 1u);
    kcr_range_start(&range, KCR_ROLE_ENCODE, work->bytes, work->bytes_capacity);
    kcr_context_code(tower.extent, tower.plan.count, work->values, &source, work->model, &range);
    const unsigned long long length = kcr_range_finish(&range);
    if (range.overflow != 0)
    {
        return 0ULL;
    }
    for (unsigned long long i = 0ULL; i < pixels; i += 1ULL)
    {
        work->values[i] = 0;
    }
    kcr_model_reset(work->model, 1u);
    kcr_range_start(&range, KCR_ROLE_DECODE, work->bytes, length);
    kcr_context_code(tower.extent, tower.plan.count, work->values, &source, work->model, &range);
    exact_tower_lower(&tower, work->values, work->line);
    for (unsigned long long i = 0ULL; i < pixels; i += 1ULL)
    {
        if (work->values[i] != work->original[i])
        {
            return 0ULL;
        }
    }
    return length;
}

// The visit of F3's walk. Before the code, the visit keeps each value's context and index. After the decode, it takes
// the next decoded value of its context, as a decoder does. The context reads only values that the walk put before it
static void exact_dicom_visit(void *user, int *values, unsigned long long at, const KcrContexts *contexts)
{
    ExactDicomContexts *walk = (ExactDicomContexts *)user;
    const unsigned int context = (contexts->class_at * KCR_BUCKETS) + contexts->bucket;
    if (walk->placing == 0)
    {
        walk->context[walk->turns] = context;
        walk->turn_at[walk->turns] = at;
        walk->turns += 1ULL;
        return;
    }
    if (walk->cursor[context] >= walk->starts[context + 1u])
    {
        walk->wrong = 1;
        values[at] = 0;
        return;
    }
    values[at] = walk->pool[walk->cursor[context]];
    walk->cursor[context] += 1ULL;
}

// The starts of the contexts' groups from their sizes, and each cursor at its start
static void exact_dicom_starts(ExactDicomContexts *walk, const unsigned long long *sizes)
{
    walk->starts[0] = 0ULL;
    for (unsigned int context = 0u; context < EXACT_DICOM_CONTEXTS; context += 1u)
    {
        walk->starts[context + 1u] = walk->starts[context] + sizes[context];
        walk->cursor[context] = walk->starts[context];
    }
}

// One slice's F3 in kcr's contexts, in one arithmetic stream. The stream holds the contexts' sizes as stars and bars,
// then each context's group as F2 codes a level. Its bound is the groups' C0 bits, their counts', their heads' and the
// sizes'. The decode places each value by the walk, and the slice lowers against its samples. 0, 1 where it does not
// read back or passes its bound, or 2 where a step does not fit
static int exact_dicom_f3(ExactDicomWork *work, unsigned long long rows, unsigned long long columns,
                          ExactDicomTotals *series)
{
    ExactDicomContexts *walk = work->contexts;
    const unsigned long long pixels = rows * columns;
    const unsigned long long frame[4] = {1ULL, 1ULL, rows, columns};
    ExactTower tower;
    exact_tower_plan(frame, &tower);
    for (unsigned long long i = 0ULL; i < pixels; i += 1ULL)
    {
        work->values[i] = work->original[i];
    }
    if (!exact_tower_lift(&tower, work->values, work->line))
    {
        return 2;
    }
    const KcrContextSource source = {0};
    walk->turns = 0ULL;
    walk->placing = 0;
    walk->wrong = 0;
    kcr_context_walk(tower.extent, tower.plan.count, work->values, &source, exact_dicom_visit, walk);
    if (walk->turns != pixels)
    {
        return 2;
    }
    for (unsigned int context = 0u; context < EXACT_DICOM_CONTEXTS; context += 1u)
    {
        walk->sizes[context] = 0ULL;
    }
    for (unsigned long long turn = 0ULL; turn < pixels; turn += 1ULL)
    {
        walk->sizes[walk->context[turn]] += 1ULL;
    }
    exact_dicom_starts(walk, walk->sizes);
    for (unsigned long long turn = 0ULL; turn < pixels; turn += 1ULL)
    {
        const unsigned int context = walk->context[turn];
        walk->order[walk->cursor[context]] = walk->turn_at[turn];
        walk->cursor[context] += 1ULL;
    }
    // the sizes over the contexts cost ceil(log2 C(n + K - 1, K - 1)) bits, the multinomial of n and K - 1
    ExactCountsBound bound = {0ULL, 0ULL};
    const unsigned long long parts[2] = {pixels, EXACT_DICOM_CONTEXTS - 1ULL};
    if (!exact_counts_multinomial_bits(work->arith.counts, pixels + EXACT_DICOM_CONTEXTS - 1ULL, parts, 2ULL,
                                       &bound.count_bits))
    {
        return 2;
    }
    unsigned long long heads = 0ULL;
    exact_arith_encode_start(work->arith.arith, work->bytes, work->bytes_capacity);
    if (!exact_arith_encode_counts(work->arith.arith, walk->sizes, EXACT_DICOM_CONTEXTS, pixels))
    {
        return 2;
    }
    for (unsigned int context = 0u; context < EXACT_DICOM_CONTEXTS; context += 1u)
    {
        const unsigned long long n = walk->sizes[context];
        if (n == 0ULL)
        {
            continue;
        }
        heads += 64ULL;
        if (!exact_frames_arith_group(&work->arith, work->values, &walk->order[walk->starts[context]], n, &bound))
        {
            return 2;
        }
    }
    unsigned long long bits = 0ULL;
    unsigned long long totals = 0ULL;
    if (!exact_arith_encode_finish(work->arith.arith, &bits, &totals))
    {
        return 2;
    }
    const unsigned long long ideal = bound.bits + bound.count_bits + heads;
    if (bits > (ideal + 1ULL + (totals >> 55) + 1ULL))
    {
        exact_frames_say("exact_counts: a slice's F3 code passes its bound\n");
        return 1;
    }
    // the decode knows only the stream: the sizes, each context's values in the walk's order, then the walk places
    // them
    exact_arith_decode_start(work->arith.arith, work->bytes, bits);
    if (!exact_arith_decode_counts(work->arith.arith, EXACT_DICOM_CONTEXTS, pixels, walk->decoded_sizes))
    {
        return 1;
    }
    exact_dicom_starts(walk, walk->decoded_sizes);
    for (unsigned int context = 0u; context < EXACT_DICOM_CONTEXTS; context += 1u)
    {
        const unsigned long long n = walk->decoded_sizes[context];
        if ((n != 0ULL) &&
            !exact_frames_arith_ungroup(&work->arith, walk->pool, &walk->identity[walk->starts[context]], n))
        {
            return 1;
        }
    }
    for (unsigned long long i = 0ULL; i < pixels; i += 1ULL)
    {
        work->values[i] = 0;
    }
    walk->placing = 1;
    kcr_context_walk(tower.extent, tower.plan.count, work->values, &source, exact_dicom_visit, walk);
    exact_tower_lower(&tower, work->values, work->line);
    if (walk->wrong != 0)
    {
        return 1;
    }
    for (unsigned long long i = 0ULL; i < pixels; i += 1ULL)
    {
        if (work->values[i] != work->original[i])
        {
            return 1;
        }
    }
    series->f3.bits += bound.bits;
    series->f3.count_bits += bound.count_bits;
    series->f3_heads += heads;
    series->f3_bits += bits;
    series->f3_bytes += (bits + 7ULL) / 8ULL;
    return 0;
}

// One decision of each candidate from `first`, `count` of them, at its key's context and `tail` within it
static void exact_dicom_candidates(ExactDicomTokens *tokens, unsigned int first, unsigned int count,
                                   const unsigned long long *keys, unsigned long long tail_size,
                                   unsigned long long tail, unsigned int bit)
{
    for (unsigned int candidate = 0u; candidate < count; candidate += 1u)
    {
        const unsigned long long context = tokens->first[first + candidate] + (keys[candidate] * tail_size) + tail;
        tokens->candidate_decisions[context] += 1ULL;
        tokens->candidate_ones[context] += bit;
    }
}

// The visit of the token walk: one value's decisions, as kcr_value_code makes them, each counted in its context
static void exact_dicom_token_visit(void *user, int *values, unsigned long long at, const KcrContexts *contexts)
{
    ExactDicomTokens *tokens = (ExactDicomTokens *)user;
    const unsigned int class_at = contexts->class_at;
    const unsigned long long by_bucket = ((unsigned long long)class_at * KCR_BUCKETS) + contexts->bucket;
    const unsigned long long by_lengths = ((unsigned long long)class_at * KCR_THIRD_CONTEXTS) + contexts->third;
    const unsigned long long step_keys[EXACT_STEP_CANDIDATES] = {
        (by_bucket * KCR_THIRD_CONTEXTS) + contexts->third, by_lengths,
        (by_bucket * KCR_PARENT_LENGTHS) + contexts->parent, (by_lengths * KCR_PARENT_LENGTHS) + contexts->parent,
        ((unsigned long long)class_at * KCR_SECOND_CONTEXTS) + contexts->second};
    const unsigned long long mantissa_keys[EXACT_MANTISSA_CANDIDATES] = {
        by_bucket, by_lengths, ((unsigned long long)class_at * KCR_PARENT_LENGTHS) + contexts->parent};
    const int value = values[at];
    const unsigned long long magnitude =
        (value >= 0) ? (unsigned long long)value : (unsigned long long)(-(long long)value);
    unsigned int length_in = 0u;
    while ((magnitude >> length_in) != 0ULL)
    {
        length_in += 1u;
    }
    // the unary steps stop at the first 0, or at 32 with none
    unsigned int length = 0u;
    while (length < 32u)
    {
        const unsigned int step = (length < (KCR_TOKENS - 1u)) ? length : (KCR_TOKENS - 1u);
        const unsigned int context = (((class_at * KCR_BUCKETS) + contexts->bucket) * KCR_TOKENS) + step;
        const unsigned int bit = (length_in > length) ? 1u : 0u;
        tokens->decisions[context] += 1ULL;
        tokens->ones[context] += bit;
        exact_dicom_candidates(tokens, 0u, EXACT_STEP_CANDIDATES, step_keys, KCR_TOKENS, step, bit);
        if (bit == 0u)
        {
            break;
        }
        length += 1u;
    }
    if (length == 0u)
    {
        return;
    }
    const unsigned int mantissa = EXACT_TOKEN_STEPS + (((class_at * KCR_TOKENS) + length) * 3u);
    if (length >= 2u)
    {
        const unsigned int first = (unsigned int)((magnitude >> (length - 2u)) & 1ULL);
        tokens->decisions[mantissa] += 1ULL;
        tokens->ones[mantissa] += first;
        exact_dicom_candidates(tokens, EXACT_STEP_CANDIDATES, EXACT_MANTISSA_CANDIDATES, mantissa_keys,
                               KCR_TOKENS * 3ULL, length * 3ULL, first);
        if (length >= 3u)
        {
            const unsigned int context = mantissa + 1u + first;
            const unsigned int second = (unsigned int)((magnitude >> (length - 3u)) & 1ULL);
            tokens->decisions[context] += 1ULL;
            tokens->ones[context] += second;
            exact_dicom_candidates(tokens, EXACT_STEP_CANDIDATES, EXACT_MANTISSA_CANDIDATES, mantissa_keys,
                                   KCR_TOKENS * 3ULL, (length * 3ULL) + 1ULL + first, second);
            tokens->even += (unsigned long long)(length - 3u);
            const unsigned int evens =
                EXACT_TOKEN_EVEN_FIRST + (((class_at * KCR_TOKENS) + length) * EXACT_TOKEN_BIT_POSITIONS);
            for (unsigned int position = 0u; (position + 3u) < length; position += 1u)
            {
                tokens->decisions[evens + position] += 1ULL;
                tokens->ones[evens + position] += (magnitude >> position) & 1ULL;
            }
        }
    }
    const unsigned int sign =
        EXACT_TOKEN_STEPS + EXACT_TOKEN_MANTISSAS + (class_at * KCR_SIGN_CONTEXTS) + contexts->sign;
    tokens->decisions[sign] += 1ULL;
    tokens->ones[sign] += (value < 0) ? 1ULL : 0ULL;
}

// A context of n decisions costs under n + 26 bits. The batch takes contexts while their sum of that stays under this.
// Thus each batch's product stays under the limbs of the counts. A context past it takes a batch of its own
#define EXACT_DICOM_BATCH_BITS (1ULL << 25)

// The bits of `count` contexts by Laplace's rule, in batches whose products fit. Each batch rounds up once. Thus the
// sum stays a code length: the batches' codes put end to end
static int exact_dicom_laplace(ExactDicomWork *work, const unsigned long long *decisions,
                               const unsigned long long *ones, unsigned long long count, unsigned long long *bits)
{
    unsigned long long start = 0ULL;
    while (start < count)
    {
        unsigned long long end = start;
        unsigned long long budget = 0ULL;
        while ((end < count) && ((end == start) || ((budget + decisions[end] + 26ULL) <= EXACT_DICOM_BATCH_BITS)))
        {
            budget += decisions[end] + 26ULL;
            end += 1ULL;
        }
        unsigned long long part = 0ULL;
        if (!exact_counts_laplace_bits(work->arith.counts, &decisions[start], &ones[start], end - start, &part))
        {
            return 0;
        }
        *bits += part;
        start = end;
    }
    return 1;
}

// The bits of one part of the token contexts, from `first`, `count` of them
static int exact_dicom_token_part(ExactDicomWork *work, unsigned int first, unsigned int count,
                                  unsigned long long *bits)
{
    return exact_dicom_laplace(work, &work->tokens->decisions[first], &work->tokens->ones[first], count, bits);
}

// The bits of one part of the carried contexts, from `first`, `count` of them
static int exact_dicom_carried_part(ExactDicomWork *work, unsigned int first, unsigned int count,
                                    unsigned long long *bits)
{
    return exact_dicom_laplace(work, &work->tokens->carried_decisions[first], &work->tokens->carried_ones[first], count,
                               bits);
}

// One slice's decisions in kcr's first model, counted by Laplace's rule. The steps, the mantissas and the signs are
// each a product over their contexts. The bits at even odds count as they are. The slice lifts as
// kcr's does, and the walk is kcr's own. 1, or 0 where the lift or a count does not fit
static int exact_dicom_tokens(ExactDicomWork *work, unsigned long long rows, unsigned long long columns,
                              ExactDicomTotals *series)
{
    ExactDicomTokens *tokens = work->tokens;
    const unsigned long long pixels = rows * columns;
    const unsigned long long frame[4] = {1ULL, 1ULL, rows, columns};
    ExactTower tower;
    exact_tower_plan(frame, &tower);
    for (unsigned long long i = 0ULL; i < pixels; i += 1ULL)
    {
        work->values[i] = work->original[i];
    }
    if (!exact_tower_lift(&tower, work->values, work->line))
    {
        return 0;
    }
    for (unsigned int context = 0u; context < EXACT_TOKEN_CONTEXTS; context += 1u)
    {
        tokens->decisions[context] = 0ULL;
        tokens->ones[context] = 0ULL;
    }
    tokens->even = 0ULL;
    for (unsigned long long context = 0ULL; context < tokens->first[EXACT_CANDIDATES]; context += 1ULL)
    {
        tokens->candidate_decisions[context] = 0ULL;
        tokens->candidate_ones[context] = 0ULL;
    }
    const KcrContextSource source = {0};
    kcr_context_walk(tower.extent, tower.plan.count, work->values, &source, exact_dicom_token_visit, tokens);
    for (unsigned int candidate = 0u; candidate < EXACT_CANDIDATES; candidate += 1u)
    {
        const unsigned long long first = tokens->first[candidate];
        unsigned long long bits = 0ULL;
        if (!exact_counts_laplace_bits(work->arith.counts, &tokens->candidate_decisions[first],
                                       &tokens->candidate_ones[first], tokens->first[candidate + 1u] - first, &bits))
        {
            return 0;
        }
        series->candidate_bits[candidate] += bits;
    }
    if (!exact_dicom_token_part(work, 0u, EXACT_TOKEN_STEPS, &series->token_bits) ||
        !exact_dicom_token_part(work, EXACT_TOKEN_STEPS, EXACT_TOKEN_MANTISSAS, &series->mantissa_bits) ||
        !exact_dicom_token_part(work, EXACT_TOKEN_STEPS + EXACT_TOKEN_MANTISSAS, EXACT_TOKEN_SIGNS,
                                &series->sign_bits) ||
        !exact_dicom_token_part(work, EXACT_TOKEN_EVEN_FIRST, EXACT_TOKEN_EVENS, &series->even_context_bits))
    {
        return 0;
    }
    series->even_bits += tokens->even;
    for (unsigned int sign = 0u; sign < EXACT_TOKEN_SIGNS; sign += 1u)
    {
        series->sign_decisions += tokens->decisions[EXACT_TOKEN_STEPS + EXACT_TOKEN_MANTISSAS + sign];
    }
    for (unsigned int context = 0u; context < EXACT_TOKEN_CONTEXTS; context += 1u)
    {
        tokens->carried_decisions[context] += tokens->decisions[context];
        tokens->carried_ones[context] += tokens->ones[context];
    }
    return 1;
}

// The series' sample at `at` from the read volume, as the slices take it
static int exact_dicom_sample(const unsigned char *volume, unsigned long long at, int is_signed)
{
    const int word = (int)volume[2ULL * at] | ((int)volume[(2ULL * at) + 1ULL] << 8);
    return (is_signed && (word >= 32768)) ? (word - 65536) : word;
}

// The series lifted as one volume of `slices` x `rows` x `columns`, as the engine's ingest lifts it, and coded once
// with one model. Laplace's rule counts kcr's first model over it. kcr then codes it, decodes it and lowers it
// against the series' samples. 1, or 0 where a cell, the lift or a count does not fit or the volume does not read back
static int exact_dicom_volume(ExactDicomWork *work, unsigned long long slices, unsigned long long rows,
                              unsigned long long columns, int is_signed, ExactDicomTotals *series)
{
    ExactDicomTokens *tokens = work->tokens;
    const unsigned long long count = slices * rows * columns;
    const unsigned long long capacity = (count * 3ULL) + 4096ULL;
    // the volume's values and its code end with this call: cells of the temporary tier
    int *values = (int *)platform_cell_taken(count * EMBED_SIZEOF(int), EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned char *bytes = (unsigned char *)platform_cell_taken(capacity, EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    const unsigned long long frame[4] = {1ULL, slices, rows, columns};
    ExactTower tower;
    exact_tower_plan(frame, &tower);
    int good = (values != 0) && (bytes != 0);
    for (unsigned long long at = 0ULL; good && (at < count); at += 1ULL)
    {
        values[at] = exact_dicom_sample(work->volume, at, is_signed);
    }
    good = good && exact_tower_lift(&tower, values, work->line);
    for (unsigned int context = 0u; good && (context < EXACT_TOKEN_CONTEXTS); context += 1u)
    {
        tokens->decisions[context] = 0ULL;
        tokens->ones[context] = 0ULL;
    }
    tokens->even = 0ULL;
    const KcrContextSource source = {0};
    if (good)
    {
        kcr_context_walk(tower.extent, tower.plan.count, values, &source, exact_dicom_token_visit, tokens);
    }
    good = good && exact_dicom_token_part(work, 0u, EXACT_TOKEN_STEPS, &series->volume_steps) &&
           exact_dicom_token_part(work, EXACT_TOKEN_STEPS, EXACT_TOKEN_MANTISSAS, &series->volume_mantissas) &&
           exact_dicom_token_part(work, EXACT_TOKEN_STEPS + EXACT_TOKEN_MANTISSAS, EXACT_TOKEN_SIGNS,
                                  &series->volume_signs);
    series->volume_even_bits += good ? tokens->even : 0ULL;
    KcrRange range;
    unsigned long long length = 0ULL;
    if (good)
    {
        kcr_model_reset(work->model, 1u);
        kcr_range_start(&range, KCR_ROLE_ENCODE, bytes, capacity);
        kcr_context_code(tower.extent, tower.plan.count, values, &source, work->model, &range);
        length = kcr_range_finish(&range);
        good = (range.overflow == 0);
    }
    if (good)
    {
        for (unsigned long long at = 0ULL; at < count; at += 1ULL)
        {
            values[at] = 0;
        }
        kcr_model_reset(work->model, 1u);
        kcr_range_start(&range, KCR_ROLE_DECODE, bytes, length);
        kcr_context_code(tower.extent, tower.plan.count, values, &source, work->model, &range);
        exact_tower_lower(&tower, values, work->line);
        for (unsigned long long at = 0ULL; good && (at < count); at += 1ULL)
        {
            good = (values[at] == exact_dicom_sample(work->volume, at, is_signed));
        }
    }
    series->volume_kcr_bytes += good ? length : 0ULL;
    platform_cell_released(bytes, EXACT_FRAMES_PLACE);
    platform_cell_released(values, EXACT_FRAMES_PLACE);
    return good;
}

// The counted columns of a row, after its raw bytes, and the row's end
static void exact_dicom_columns(const ExactDicomTotals *sums)
{
    const unsigned long long columns_out[27] = {sums->f1.bits,
                                                sums->f1.count_bits,
                                                sums->f2.bits,
                                                sums->f2.count_bits,
                                                sums->heads,
                                                sums->code_bits,
                                                sums->code_bytes,
                                                sums->kcr_bytes,
                                                sums->f3.bits,
                                                sums->f3.count_bits,
                                                sums->f3_heads,
                                                sums->f3_bits,
                                                sums->f3_bytes,
                                                sums->token_bits,
                                                sums->mantissa_bits,
                                                sums->even_bits,
                                                sums->sign_bits,
                                                sums->even_context_bits,
                                                sums->sign_decisions,
                                                sums->carried_steps,
                                                sums->carried_mantissas,
                                                sums->carried_signs,
                                                sums->volume_kcr_bytes,
                                                sums->volume_steps,
                                                sums->volume_mantissas,
                                                sums->volume_even_bits,
                                                sums->volume_signs};
    for (unsigned int part = 0u; part < 27u; part += 1u)
    {
        exact_frames_say("\t");
        exact_frames_number(columns_out[part]);
    }
    for (unsigned int candidate = 0u; candidate < EXACT_CANDIDATES; candidate += 1u)
    {
        exact_frames_say("\t");
        exact_frames_number(sums->candidate_bits[candidate]);
    }
    exact_frames_say("\n");
}

// One series' row: its slices, rows and columns and its raw bytes. Each slice is a frame of its own. The row sums F1,
// F2 by level and its arithmetic code, kcr's bytes, and F3 in kcr's contexts and its arithmetic code over the slices.
// Each slice reads back sample for sample through each coder. A series is its folder in the zip, the series' UID. 0,
// or the exit code of the failure
static int exact_dicom_series(const EngineIngestTools *tools, const char *zip, const char *member, ExactDicomWork *work,
                              ExactDicomTotals *totals)
{
    EngineError error;
    EngineArrayExtent extent;
    EngineDescribeRequest describe = {zip, member, tools, &extent, &error};
    error.type = ENGINE_ERROR_NONE;
    if (dicom_describe(&describe) != 0L)
    {
        exact_frames_say("exact_counts: the series does not open: ");
        exact_frames_say(member);
        exact_frames_say(", error type ");
        exact_frames_number((unsigned long long)error.type);
        exact_frames_say(" of module ");
        exact_frames_number((unsigned long long)error.module);
        exact_frames_say(" at line ");
        exact_frames_number(error.site);
        exact_frames_say(", status ");
        exact_frames_number((unsigned long long)(unsigned int)error.status);
        exact_frames_say("\n");
        return 2;
    }
    const unsigned long long slices = extent.sizes[1];
    const unsigned long long rows = extent.sizes[2];
    const unsigned long long columns = extent.sizes[3];
    const unsigned long long pixels = rows * columns;
    const unsigned long long bytes = slices * pixels * extent.element_bytes;
    if ((extent.element_bytes != 2u) || (bytes > work->capacity) || (pixels > EXACT_COUNTS_TOTAL_MAX) ||
        (((pixels * 3ULL) + 4096ULL) > work->bytes_capacity))
    {
        exact_frames_say("exact_counts: the series is not 16-bit samples that fit: ");
        exact_frames_say(member);
        exact_frames_say("\n");
        return 2;
    }
    EngineArrayRead read = {zip,          member,         tools, &extent, 0ULL, extent.sizes[0],
                            work->volume, work->capacity, 0,     &error};
    if (dicom_read(&read) < 0LL)
    {
        exact_frames_say("exact_counts: the series does not read: ");
        exact_frames_say(member);
        exact_frames_say("\n");
        return 2;
    }
    const int is_signed = (extent.element_type == ENGINE_ELEMENT_SIGNED);
    ExactDicomTotals series = {{0ULL, 0ULL}, {0ULL, 0ULL}, 0ULL, 0ULL, 0ULL, 0ULL, {0ULL, 0ULL}, 0ULL, 0ULL,
                               0ULL,         0ULL,         0ULL, 0ULL, 0ULL, 0ULL, 0ULL,         0ULL, 0ULL,
                               0ULL,         0ULL,         0ULL, 0ULL, 0ULL, 0ULL, {0ULL},       0ULL};
    series.raw = bytes;
    for (unsigned int context = 0u; context < EXACT_TOKEN_CONTEXTS; context += 1u)
    {
        work->tokens->carried_decisions[context] = 0ULL;
        work->tokens->carried_ones[context] = 0ULL;
    }
    for (unsigned long long slice = 0ULL; slice < slices; slice += 1ULL)
    {
        const unsigned char *at = &work->volume[slice * pixels * 2ULL];
        for (unsigned long long i = 0ULL; i < pixels; i += 1ULL)
        {
            const int word = (int)at[2ULL * i] | ((int)at[(2ULL * i) + 1ULL] << 8);
            work->original[i] = (is_signed && (word >= 32768)) ? (word - 65536) : word;
            work->values[i] = work->original[i];
        }
        if (!exact_counts_group(work->arith.counts, work->values, 0, pixels, &series.f1))
        {
            exact_frames_say("exact_counts: a slice's values do not fit\n");
            return 2;
        }
        const unsigned long long frame[4] = {1ULL, 1ULL, rows, columns};
        ExactTower tower;
        exact_tower_plan(frame, &tower);
        if (!exact_tower_lift(&tower, work->values, work->line))
        {
            exact_frames_say("exact_counts: the tower refuses a slice\n");
            return 2;
        }
        ExactFramesArithFrame one = {
            work->bytes, work->bytes_capacity, work->index, work->line, {0ULL, 0ULL}, 0ULL, 0ULL, 0ULL};
        const int status = exact_frames_arith_frame(&work->arith, &tower, work->values, work->original, &one);
        if (status != 0)
        {
            exact_frames_say("exact_counts: a slice of the series fails: ");
            exact_frames_say(member);
            exact_frames_say("\n");
            return status;
        }
        series.f2.bits += one.bound.bits;
        series.f2.count_bits += one.bound.count_bits;
        series.heads += one.heads;
        series.code_bits += one.bits;
        series.code_bytes += (one.bits + 7ULL) / 8ULL;
        const unsigned long long kcr = exact_dicom_kcr(work, rows, columns);
        if (kcr == 0ULL)
        {
            exact_frames_say("exact_counts: kcr refuses a slice or it does not read back: ");
            exact_frames_say(member);
            exact_frames_say("\n");
            return 1;
        }
        series.kcr_bytes += kcr;
        const int f3 = exact_dicom_f3(work, rows, columns, &series);
        if (f3 != 0)
        {
            exact_frames_say("exact_counts: a slice's F3 code fails: ");
            exact_frames_say(member);
            exact_frames_say("\n");
            return f3;
        }
        if (!exact_dicom_tokens(work, rows, columns, &series))
        {
            exact_frames_say("exact_counts: a slice's token count does not fit: ");
            exact_frames_say(member);
            exact_frames_say("\n");
            return 2;
        }
    }
    if (!exact_dicom_carried_part(work, 0u, EXACT_TOKEN_STEPS, &series.carried_steps) ||
        !exact_dicom_carried_part(work, EXACT_TOKEN_STEPS, EXACT_TOKEN_MANTISSAS, &series.carried_mantissas) ||
        !exact_dicom_carried_part(work, EXACT_TOKEN_STEPS + EXACT_TOKEN_MANTISSAS, EXACT_TOKEN_SIGNS,
                                  &series.carried_signs))
    {
        exact_frames_say("exact_counts: the series' carried count does not fit: ");
        exact_frames_say(member);
        exact_frames_say("\n");
        return 2;
    }
    if (!exact_dicom_volume(work, slices, rows, columns, is_signed, &series))
    {
        exact_frames_say("exact_counts: the series as one volume does not fit or does not read back: ");
        exact_frames_say(member);
        exact_frames_say("\n");
        return 1;
    }
    exact_frames_say(member);
    exact_frames_say("\t");
    exact_frames_number(slices);
    exact_frames_say("\t");
    exact_frames_number(rows);
    exact_frames_say("\t");
    exact_frames_number(columns);
    exact_frames_say(is_signed ? "\tsigned\t" : "\tunsigned\t");
    exact_frames_number(bytes);
    exact_dicom_columns(&series);
    totals->f1.bits += series.f1.bits;
    totals->f1.count_bits += series.f1.count_bits;
    totals->f2.bits += series.f2.bits;
    totals->f2.count_bits += series.f2.count_bits;
    totals->heads += series.heads;
    totals->code_bits += series.code_bits;
    totals->code_bytes += series.code_bytes;
    totals->kcr_bytes += series.kcr_bytes;
    totals->f3.bits += series.f3.bits;
    totals->f3.count_bits += series.f3.count_bits;
    totals->f3_heads += series.f3_heads;
    totals->f3_bits += series.f3_bits;
    totals->f3_bytes += series.f3_bytes;
    totals->token_bits += series.token_bits;
    totals->mantissa_bits += series.mantissa_bits;
    totals->even_bits += series.even_bits;
    totals->sign_bits += series.sign_bits;
    totals->even_context_bits += series.even_context_bits;
    totals->sign_decisions += series.sign_decisions;
    totals->carried_steps += series.carried_steps;
    totals->carried_mantissas += series.carried_mantissas;
    totals->carried_signs += series.carried_signs;
    totals->volume_kcr_bytes += series.volume_kcr_bytes;
    totals->volume_steps += series.volume_steps;
    totals->volume_mantissas += series.volume_mantissas;
    totals->volume_even_bits += series.volume_even_bits;
    totals->volume_signs += series.volume_signs;
    for (unsigned int candidate = 0u; candidate < EXACT_CANDIDATES; candidate += 1u)
    {
        totals->candidate_bits[candidate] += series.candidate_bits[candidate];
    }
    totals->raw += bytes;
    return 0;
}

// Each series that a list file names, one folder of the zip a line, counted and coded. 0, or 1 where any failed
static int exact_frames_dicom(char **argv)
{
    unsigned long long list_bytes = 0ULL;
    if (!platform_file_size(argv[3], &list_bytes))
    {
        exact_frames_say("exact_counts dicom <archive.zip> <series list>\n");
        return 2;
    }
    // each cell of a command ends with the command: the temporary tier
    char *list = (char *)platform_cell_taken(list_bytes + 1ULL, EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    // the largest series of the knee set is near 318 MB, and a slice at max 960 x 960
    const unsigned long long pixels_max = 1ULL << 21;
    ExactDicomWork work;
    work.capacity = 1ULL << 29;
    work.bytes_capacity = (pixels_max * 3ULL) + 4096ULL;
    work.volume = (unsigned char *)platform_cell_taken(work.capacity, EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    work.values =
        (int *)platform_cell_taken(pixels_max * EMBED_SIZEOF(int), EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    work.original =
        (int *)platform_cell_taken(pixels_max * EMBED_SIZEOF(int), EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    // the tower's scratch is at most two ints a pixel of the lattice it lifts (tower_host_scratch_ints)
    work.line =
        (int *)platform_cell_taken(2ULL * pixels_max * EMBED_SIZEOF(int), EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    work.index = (unsigned long long *)platform_cell_taken(pixels_max * EMBED_SIZEOF(unsigned long long),
                                                           EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    work.bytes = (unsigned char *)platform_cell_taken(work.bytes_capacity, EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    // a series' decisions in one context run past a slice's, and the sieve then runs to the series' cap
    work.arith.counts = exact_counts_open(EXACT_COUNTS_SIEVE_MAX);
    work.arith.arith = exact_arith_open(EXACT_COUNTS_SPAN_MAX);
    work.arith.symbols = (unsigned int *)platform_cell_taken(pixels_max * EMBED_SIZEOF(unsigned int),
                                                             EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    work.arith.histogram = (unsigned long long *)platform_cell_taken(
        EXACT_COUNTS_SPAN_MAX * EMBED_SIZEOF(unsigned long long), EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    work.arith.decoded = (unsigned long long *)platform_cell_taken(
        EXACT_COUNTS_SPAN_MAX * EMBED_SIZEOF(unsigned long long), EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    work.model = (KcrModel *)platform_cell_taken(EMBED_SIZEOF(KcrModel), EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    ExactDicomContexts *walk = (ExactDicomContexts *)platform_cell_cleared(1ULL, EMBED_SIZEOF(ExactDicomContexts),
                                                                           EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    work.contexts = walk;
    work.tokens = (ExactDicomTokens *)platform_cell_cleared(1ULL, EMBED_SIZEOF(ExactDicomTokens), EXACT_FRAMES_PLACE,
                                                            PLATFORM_TIER_TEMPORARY);
    if (work.tokens != 0)
    {
        const unsigned long long sizes[EXACT_CANDIDATES] = {EXACT_STEP_KEYS_BUCKET_LENGTHS * KCR_TOKENS,
                                                            EXACT_STEP_KEYS_LENGTHS * KCR_TOKENS,
                                                            EXACT_STEP_KEYS_BUCKET_PARENT * KCR_TOKENS,
                                                            EXACT_STEP_KEYS_LENGTHS_PARENT * KCR_TOKENS,
                                                            EXACT_STEP_KEYS_SECOND * KCR_TOKENS,
                                                            EXACT_MANTISSA_KEYS_BUCKET * KCR_TOKENS * 3ULL,
                                                            EXACT_MANTISSA_KEYS_LENGTHS * KCR_TOKENS * 3ULL,
                                                            EXACT_MANTISSA_KEYS_PARENT * KCR_TOKENS * 3ULL};
        work.tokens->first[0] = 0ULL;
        for (unsigned int candidate = 0u; candidate < EXACT_CANDIDATES; candidate += 1u)
        {
            work.tokens->first[candidate + 1u] = work.tokens->first[candidate] + sizes[candidate];
        }
        const unsigned long long cells = work.tokens->first[EXACT_CANDIDATES] * EMBED_SIZEOF(unsigned long long);
        work.tokens->candidate_decisions =
            (unsigned long long *)platform_cell_taken(cells, EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
        work.tokens->candidate_ones =
            (unsigned long long *)platform_cell_taken(cells, EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    }
    if (walk != 0)
    {
        walk->context = (unsigned int *)platform_cell_taken(pixels_max * EMBED_SIZEOF(unsigned int), EXACT_FRAMES_PLACE,
                                                            PLATFORM_TIER_TEMPORARY);
        walk->turn_at = (unsigned long long *)platform_cell_taken(pixels_max * EMBED_SIZEOF(unsigned long long),
                                                                  EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
        walk->order = (unsigned long long *)platform_cell_taken(pixels_max * EMBED_SIZEOF(unsigned long long),
                                                                EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
        walk->identity = (unsigned long long *)platform_cell_taken(pixels_max * EMBED_SIZEOF(unsigned long long),
                                                                   EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
        walk->pool =
            (int *)platform_cell_taken(pixels_max * EMBED_SIZEOF(int), EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    }
    unsigned long long got = 0ULL;
    int status = 0;
    if ((list == 0) || (work.volume == 0) || (work.values == 0) || (work.original == 0) || (work.line == 0) ||
        (work.index == 0) || (work.bytes == 0) || (work.arith.counts == 0) || (work.arith.arith == 0) ||
        (work.arith.symbols == 0) || (work.arith.histogram == 0) || (work.arith.decoded == 0) || (work.model == 0) ||
        (walk == 0) || (work.tokens == 0) || (work.tokens->candidate_decisions == 0) ||
        (work.tokens->candidate_ones == 0) || (walk->context == 0) || (walk->turn_at == 0) || (walk->order == 0) ||
        (walk->identity == 0) || (walk->pool == 0) || !platform_file_read(argv[3], list, list_bytes, &got) ||
        (got != list_bytes))
    {
        exact_frames_say("exact_counts: the list or the work does not fit\n");
        status = 2;
    }
    // the decode of F3 writes each context's values to their place in the pool, the place its own index
    for (unsigned long long i = 0ULL; (status == 0) && (i < pixels_max); i += 1ULL)
    {
        walk->identity[i] = i;
    }
    EngineIngestTools tools;
    for (unsigned int codec = 0u; codec < ENGINE_CODECS; codec += 1u)
    {
        tools.decode[codec] = 0;
    }
    tools.decode[ENGINE_CODEC_RAW] = exact_dicom_raw;
    tools.decode[ENGINE_CODEC_DEFLATE] = inflate_raw_decode;
    tools.read = exact_dicom_read;
    tools.size = exact_dicom_size;
    tools.each = 0;
    ExactDicomTotals totals = {{0ULL, 0ULL}, {0ULL, 0ULL}, 0ULL, 0ULL, 0ULL, 0ULL, {0ULL, 0ULL}, 0ULL, 0ULL,
                               0ULL,         0ULL,         0ULL, 0ULL, 0ULL, 0ULL, 0ULL,         0ULL, 0ULL,
                               0ULL,         0ULL,         0ULL, 0ULL, 0ULL, 0ULL, {0ULL},       0ULL};
    unsigned long long series = 0ULL;
    unsigned long long failed = 0ULL;
    if (status == 0)
    {
        list[list_bytes] = '\0';
        exact_frames_say("series\tslices\trows\tcolumns\tsign\traw bytes\tF1\tF1 counts\tF2 by level\tF2 counts"
                         "\theads\tcode bits\tcode bytes\tkcr bytes\tF3 kcr contexts\tF3 counts\tF3 heads"
                         "\tF3 code bits\tF3 code bytes\tkcr steps\tkcr mantissas\tkcr even bits\tkcr signs"
                         "\tkcr even bits in contexts\tkcr sign decisions\tcarried steps\tcarried mantissas"
                         "\tcarried signs\tvolume kcr bytes\tvolume steps\tvolume mantissas\tvolume even bits"
                         "\tvolume signs\tsteps by bucket and lengths"
                         "\tsteps by lengths\tsteps by bucket and parent\tsteps by lengths and parent"
                         "\tsteps by second\tmantissas by bucket\tmantissas by lengths\tmantissas by parent\n");
    }
    // a series that fails names its error and counts, and the rest still run: the totals hold the series that passed
    for (unsigned long long at = 0ULL; (status == 0) && (at < list_bytes);)
    {
        unsigned long long end = at;
        while ((end < list_bytes) && (list[end] != '\n'))
        {
            end += 1ULL;
        }
        list[end] = '\0';
        if (end > at)
        {
            if (exact_dicom_series(&tools, argv[2], &list[at], &work, &totals) == 0)
            {
                series += 1ULL;
            }
            else
            {
                failed += 1ULL;
            }
        }
        at = end + 1ULL;
    }
    if (status == 0)
    {
        status = (failed == 0ULL) ? 0 : 1;
        exact_frames_say("failed\t");
        exact_frames_number(failed);
        exact_frames_say("\ntotal\t");
        exact_frames_number(series);
        exact_frames_say("\t\t\t\t");
        exact_frames_number(totals.raw);
        exact_dicom_columns(&totals);
    }
    exact_counts_close(work.arith.counts);
    exact_arith_close(work.arith.arith);
    if (walk != 0)
    {
        platform_cell_released(walk->pool, EXACT_FRAMES_PLACE);
        platform_cell_released(walk->identity, EXACT_FRAMES_PLACE);
        platform_cell_released(walk->order, EXACT_FRAMES_PLACE);
        platform_cell_released(walk->turn_at, EXACT_FRAMES_PLACE);
        platform_cell_released(walk->context, EXACT_FRAMES_PLACE);
        platform_cell_released(walk, EXACT_FRAMES_PLACE);
    }
    if (work.tokens != 0)
    {
        platform_cell_released(work.tokens->candidate_ones, EXACT_FRAMES_PLACE);
        platform_cell_released(work.tokens->candidate_decisions, EXACT_FRAMES_PLACE);
    }
    platform_cell_released(work.tokens, EXACT_FRAMES_PLACE);
    platform_cell_released(work.model, EXACT_FRAMES_PLACE);
    platform_cell_released(work.arith.decoded, EXACT_FRAMES_PLACE);
    platform_cell_released(work.arith.histogram, EXACT_FRAMES_PLACE);
    platform_cell_released(work.arith.symbols, EXACT_FRAMES_PLACE);
    platform_cell_released(work.bytes, EXACT_FRAMES_PLACE);
    platform_cell_released(work.index, EXACT_FRAMES_PLACE);
    platform_cell_released(work.line, EXACT_FRAMES_PLACE);
    platform_cell_released(work.original, EXACT_FRAMES_PLACE);
    platform_cell_released(work.values, EXACT_FRAMES_PLACE);
    platform_cell_released(work.volume, EXACT_FRAMES_PLACE);
    platform_cell_released(list, EXACT_FRAMES_PLACE);
    return status;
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

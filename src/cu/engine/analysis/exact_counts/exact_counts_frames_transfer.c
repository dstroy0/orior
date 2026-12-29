// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// exact_counts_frames_transfer.c: the transfer of frames, each level with its exact sums and the fits over them
#include "exact_counts_frames.h"

// The quiet static pixels are those of the runs of the noise detector on the cell tracking set (track_driver.cu). The
// transfer pools no level, and the range of the levels stays at that of those runs
static const NoiseSettings EXACT_TRANSFER_SETTINGS = {4ULL, 32ULL, 4ULL, 40u, 200u};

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
int exact_frames_transfer(char **argv)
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
    if ((status == 0) &&
        !noise_static_mask(volume, frames, pixels, &EXACT_TRANSFER_SETTINGS, 1u, mask, &ceiling, EXACT_FRAMES_PLACE))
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

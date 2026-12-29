// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
//
// A statistic that goes up with the amount of data, against one that must not (theory/workbooks/orior, Section 4.11).
//
//   Usage:  utils/maint/analysis/build_analysis.sh read_length_stability
//
// The first one is the distance of a measurement from the same corpus with drawn numbers for its levels, in deviations
// of those. The deviation comes down as the length goes up, and the distance thus goes up with no change in the corpus.
// It can say if an effect is there, and it cannot say how large the effect is.
//
// The second one is the ratio of the measurement to the mean of the drawn ones. It has no deviation in it, and it must
// hold. The program takes both at four lengths of the same files.
#include "base/arith/arith.h"
#include "compute/instrument/bit_volume/bit_volume.h"

#include "../survey_files.h"

#define STABLE_FOLDER "build/corpora"
#define STABLE_SEED 0x51F7u
#define STABLE_DRAWS 8u
#define STABLE_DRAWS_LEAST 3u
#define STABLE_WIDTH 32u
#define STABLE_LENGTHS 4u
#define STABLE_MOST 600000u
#define STABLE_CORPORA 5u
#define STABLE_VALUES_LEAST 3u

static const unsigned int s_lengths[STABLE_LENGTHS] = {75000u, 150000u, 300000u, STABLE_MOST};
static const char *const s_corpora[STABLE_CORPORA] = {"art_seurat", "art_starry", "art_hokusai", "art_turner",
                                                      "art_vermeer"};

// The two statistics of a corpus at each length, and if it has them
typedef struct
{
    const char *name;
    double distances[STABLE_LENGTHS];
    double ratios[STABLE_LENGTHS];
    int has_distance[STABLE_LENGTHS];
    int has_ratio[STABLE_LENGTHS];
} StableRow;

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 27u;
}

// both statistics at each length. 0 where the pool cannot meet a cell
static int stable_measured(const unsigned int *symbols, unsigned int *room, StableRow *row)
{
    Pcg64 draw;
    pcg64_seeded(&draw, STABLE_SEED);
    for (unsigned int at = 0u; at < STABLE_LENGTHS; at += 1u)
    {
        const BitVolumeCfg volume = {.values = symbols,
                                     .count = s_lengths[at],
                                     .width = STABLE_WIDTH,
                                     .seed = STABLE_SEED,
                                     .place = SURVEY_PLACE};
        BitVolumeRenumbered other;
        const BitVolumeAnswer answer = bit_volume_renumbered(&volume, &draw, STABLE_DRAWS, room, &other);
        if (answer == BIT_VOLUME_NO_ROOM)
        {
            return 0;
        }
        const int made = (answer == BIT_VOLUME_MADE) && (other.drawn >= STABLE_DRAWS_LEAST);
        row->has_distance[at] = made && (other.deviation > 0.0);
        row->has_ratio[at] = made && (other.mean != 0.0);
        row->distances[at] = row->has_distance[at] ? (arith_abs(other.given - other.mean) / other.deviation) : 0.0;
        row->ratios[at] = row->has_ratio[at] ? (other.given / other.mean) : 0.0;
    }
    return 1;
}

static void stable_values_put(VerbaLinea *line, const char *name, const double *values, const int *has,
                              unsigned int decimals)
{
    mmgr_line_put(line, "  ");
    mmgr_line_put_columns(line, name, 19u);
    for (unsigned int at = 0u; at < STABLE_LENGTHS; at += 1u)
    {
        mmgr_line_put(line, (at != 0u) ? "  " : "");
        if (has[at])
        {
            survey_value_right_put(line, values[at], decimals, 9u);
        }
        else
        {
            mmgr_line_put(line, "     none");
        }
    }
    mmgr_line_ch(line, '\n');
}

static void stable_titles_put(VerbaLinea *line)
{
    mmgr_line_put(line, "  corpus             ");
    for (unsigned int at = 0u; at < STABLE_LENGTHS; at += 1u)
    {
        mmgr_line_put(line, (at != 0u) ? "  " : "");
        survey_value_right_put(line, (double)s_lengths[at], 0u, 9u);
    }
    mmgr_line_ch(line, '\n');
}

// The deviation of the values over the size of their mean. 0 where fewer than STABLE_VALUES_LEAST of them are there
static int stable_spread(const double *values, const int *has, double *spread)
{
    double mean = 0.0;
    double squares = 0.0;
    double held = 0.0;
    for (unsigned int at = 0u; at < STABLE_LENGTHS; at += 1u)
    {
        mean += has[at] ? values[at] : 0.0;
        held += has[at] ? 1.0 : 0.0;
    }
    mean = (held > 0.0) ? (mean / held) : 0.0;
    for (unsigned int at = 0u; at < STABLE_LENGTHS; at += 1u)
    {
        squares += has[at] ? ((values[at] - mean) * (values[at] - mean)) : 0.0;
    }
    *spread = (held > 0.0) ? (arith_root(squares / held) / arith_abs(mean)) : 0.0;
    return held >= (double)STABLE_VALUES_LEAST;
}

// The first bytes of a corpus as symbols. The answer is how many bytes the file has, or 0 where it is not there
static unsigned long long stable_read(const char *name, unsigned char *bytes, unsigned int *symbols)
{
    char file[SURVEY_NAME];
    char path[SURVEY_PATH];
    unsigned long long size = 0ULL;
    unsigned long long got = 0ULL;
    VerbaLinea words = mmgr_line_over(file, SURVEY_NAME);
    mmgr_line_put(&words, name);
    mmgr_line_put(&words, ".sym");
    (void)mmgr_line_finish(&words);
    if (!survey_path(STABLE_FOLDER, file, path) || !platform_file_size(path, &size) ||
        !platform_file_read_at(path, 0ULL, bytes, STABLE_MOST, &got))
    {
        return 0ULL;
    }
    for (unsigned long long at = 0ULL; at < got; at += 1ULL)
    {
        symbols[at] = bytes[at];
    }
    return size;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    StableRow rows[STABLE_CORPORA] = {{0}};
    unsigned int count = 0u;
    unsigned char *const bytes =
        (unsigned char *)platform_cell_taken(STABLE_MOST, SURVEY_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned int *const symbols = (unsigned int *)platform_cell_taken(2ULL * STABLE_MOST * EMBED_SIZEOF(unsigned int),
                                                                      SURVEY_PLACE, PLATFORM_TIER_TEMPORARY);
    int ok = (bytes != EMBED_NULL) && (symbols != EMBED_NULL);
    mmgr_line_put(line, "  distance in standard deviations, which is expected to climb with the length\n");
    stable_titles_put(line);
    for (unsigned int at = 0u; ok && (at < STABLE_CORPORA); at += 1u)
    {
        const unsigned long long size = stable_read(s_corpora[at], bytes, symbols);
        if (size < STABLE_MOST)
        {
            mmgr_line_put(line, "  ");
            mmgr_line_put_columns(line, s_corpora[at], 19u);
            if (size == 0ULL)
            {
                mmgr_line_put(line, "not present\n");
            }
            else
            {
                mmgr_line_put(line, "holds ");
                mmgr_line_decimal(line, size, 1u);
                mmgr_line_put(line, " bytes, short of ");
                mmgr_line_decimal(line, STABLE_MOST, 1u);
                mmgr_line_ch(line, '\n');
            }
            continue;
        }
        rows[count].name = s_corpora[at];
        ok = stable_measured(symbols, &symbols[STABLE_MOST], &rows[count]);
        stable_values_put(line, rows[count].name, rows[count].distances, rows[count].has_distance, 1u);
        count += 1u;
    }
    mmgr_line_put(line, "\n  ratio to the renumbered mean, which has no denominator that narrows\n");
    stable_titles_put(line);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        stable_values_put(line, rows[at].name, rows[at].ratios, rows[at].has_ratio, 2u);
    }
    mmgr_line_put(line, "\n  corpus             distance, spread share ratio, spread share\n");
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        double distance = 0.0;
        double ratio = 0.0;
        const int first = stable_spread(rows[at].distances, rows[at].has_distance, &distance);
        const int second = stable_spread(rows[at].ratios, rows[at].has_ratio, &ratio);
        if (first && second)
        {
            mmgr_line_put(line, "  ");
            mmgr_line_put_columns(line, rows[at].name, 19u);
            survey_value_put(line, distance, 3u, 23u);
            survey_value_put(line, ratio, 3u, 0u);
            mmgr_line_ch(line, '\n');
        }
    }
    platform_cell_released(symbols, SURVEY_PLACE);
    platform_cell_released(bytes, SURVEY_PLACE);
    if (!ok)
    {
        mmgr_line_put(line, "  the pool has no room for a corpus\n");
    }
    return ok ? 0 : 1;
}

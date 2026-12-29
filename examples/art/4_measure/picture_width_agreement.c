// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: ART-4-002
//
// Two instruments on one picture, and if they agree on its width (theory/workbooks/orior, Section 4.11).
//
//   Usage:  examples/art/build_art.sh picture_width_agreement
//
// The first instrument takes the share of the bytes that equal the byte one width on. Its answer is the width with the
// largest share. The second one puts the file into rows of a width. It takes the vector from each point to the nearest
// point with the same value. At the true width those vectors should be short and in a few directions, and a shuffle of
// the values has neither. Its answer is the width whose directions are farthest from those of the shuffle.
//
// The two share neither code nor a null nor a statistic. One width from both is thus a measured link between them.
// Two widths say that one of them, or neither, finds the width of a picture.
//
// The candidates are the widths that divide the length of the file with no rest. No instrument gets the true width.
#include "base/arith/arith.h"
#include "compute/instrument/pcg64/pcg64.h"
#include "memoria_operor/memoria_operor.h"

#include "../painting.h"

#define AGREE_PLACE platform_place_g_program_owner
#define AGREE_LOW 200u
#define AGREE_HIGH 2000u
#define AGREE_WIDTHS (AGREE_HIGH - AGREE_LOW + 1u)
#define AGREE_WIDTHS_LEAST 3u
#define AGREE_STRIDE 7u
#define AGREE_TOP 6u
#define AGREE_SEED 0x51F7u
// a plane keeps about this many columns, and it needs so many of each side
#define AGREE_ACROSS 180u
#define AGREE_SIDE_LEAST 24u
// The levels of a value, the fewest points of one, and the fewest levels with a measurement. Then the points of a level
// that the search takes
#define AGREE_LEVELS 32u
#define AGREE_LEVEL_SHIFT 3u
#define AGREE_POINTS_LEAST 32u
#define AGREE_LEVELS_LEAST 8u
#define AGREE_SAMPLE 600u

typedef struct
{
    double score;
    unsigned int width;
    double length;
} AgreeMark;

// A plane of values with every point in it, and the cells of the search
typedef struct
{
    unsigned int columns;
    unsigned int count;
    unsigned int *values;
    unsigned int *shuffled;
    unsigned int *points;
    unsigned int *places;
} AgreeCloud;

// The nearest neighbors of one level. The spread is the deviation of their distances over the mean. The direction is
// how much of them is along one line, 0 for none and 1 for all
typedef struct
{
    double spread;
    double direction;
} AgreeNear;

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return painting_pool(4u);
}

// the highest score first, and the larger width first of two that are equal
static int agree_order(const void *left, const void *right)
{
    const AgreeMark *const one = (const AgreeMark *)left;
    const AgreeMark *const other = (const AgreeMark *)right;
    if (one->score != other->score)
    {
        return (one->score > other->score) ? -1 : 1;
    }
    return (one->width > other->width) ? -1 : ((one->width < other->width) ? 1 : 0);
}

static void agree_sorted(AgreeMark *marks, unsigned int count)
{
    static AgreeMark s_spare[AGREE_WIDTHS];
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = marks, .bytes = EMBED_SIZEOF(AgreeMark), .scratch = s_spare,
                     .count = (embed_word)count, .order = agree_order);
}

static double agree_shift(const Painting *painting, unsigned int width)
{
    unsigned int same = 0u;
    unsigned int tried = 0u;
    for (unsigned int at = 0u; (at + width) < painting->count; at += AGREE_STRIDE)
    {
        same += (painting->symbols[at] == painting->symbols[at + width]) ? 1u : 0u;
        tried += 1u;
    }
    return (double)same / (double)tried;
}

// The nearest neighbor of each of `count` points among the others, by the square of the distance. 1, or 0 where the
// distances are all alike or too few
static int agree_nearest(const unsigned int *points, unsigned int count, unsigned int columns, AgreeNear *near)
{
    double sum = 0.0;
    double squares = 0.0;
    double across = 0.0;
    double down = 0.0;
    double both = 0.0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // Explicit casts of a column and a row below 2000
        const int column = (int)(points[at] % columns);
        const int row = (int)(points[at] / columns);
        int best = 0;
        int best_column = 0;
        int best_row = 0;
        for (unsigned int other = 0u; other < count; other += 1u)
        {
            const int wide = column - (int)(points[other] % columns);
            const int low = row - (int)(points[other] / columns);
            const int apart = (wide * wide) + (low * low);
            if ((other != at) && ((best == 0) || (apart < best)))
            {
                best = apart;
                best_column = wide;
                best_row = low;
            }
        }
        // the square of a distance is a whole number above 0, as no two points are at one place
        sum += arith_root((double)best);
        squares += (double)best;
        across += (double)(best_column * best_column) / (double)best;
        down += (double)(best_row * best_row) / (double)best;
        both += (double)(best_column * best_row) / (double)best;
    }
    const double points_held = (double)count;
    const double mean = sum / points_held;
    const double variance = arith_max((squares / points_held) - (mean * mean), 0.0);
    // the larger root of the two by two matrix of the directions, whose trace is 1
    const double half = (across - down) / (2.0 * points_held);
    const double largest = 0.5 + arith_hypot(half, both / points_held);
    *near = (AgreeNear){.spread = arith_root(variance) / mean, .direction = (largest - 0.5) / 0.5};
    return count >= AGREE_POINTS_LEAST;
}

// The points of one level in their order, or a drawn part of them where there are more than AGREE_SAMPLE
static int agree_level(const AgreeCloud *cloud, const unsigned int *values, unsigned int level, Pcg64 *draw,
                       AgreeNear *near)
{
    unsigned int sample[AGREE_SAMPLE];
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < cloud->count; at += 1u)
    {
        if (values[at] == level)
        {
            cloud->points[count] = at;
            count += 1u;
        }
    }
    if (count <= AGREE_SAMPLE)
    {
        return agree_nearest(cloud->points, count, cloud->columns, near);
    }
    const unsigned int *const chosen = pcg64_chosen(draw, count, AGREE_SAMPLE, cloud->places);
    for (unsigned int at = 0u; at < AGREE_SAMPLE; at += 1u)
    {
        sample[at] = cloud->points[chosen[at]];
    }
    return agree_nearest(sample, AGREE_SAMPLE, cloud->columns, near);
}

// The mean over the rare half of the levels of the spread against the shuffle, and the mean over all of them of the
// direction. 0 where too few levels have a measurement
static int agree_reduced(const AgreeCloud *cloud, AgreeMark *mark)
{
    unsigned int counts[AGREE_LEVELS] = {0u};
    unsigned int sizes[AGREE_LEVELS];
    double lengths[AGREE_LEVELS];
    double directions = 0.0;
    unsigned int directed = 0u;
    unsigned int held = 0u;
    Pcg64 draw;
    for (unsigned int at = 0u; at < cloud->count; at += 1u)
    {
        counts[cloud->values[at]] += 1u;
        cloud->shuffled[at] = cloud->values[at];
    }
    pcg64_seeded(&draw, AGREE_SEED);
    pcg64_shuffled(&draw, cloud->shuffled, cloud->count);
    pcg64_seeded(&draw, AGREE_SEED);
    for (unsigned int level = 0u; level < AGREE_LEVELS; level += 1u)
    {
        AgreeNear live;
        AgreeNear dead;
        if ((counts[level] >= AGREE_POINTS_LEAST) && agree_level(cloud, cloud->values, level, &draw, &live) &&
            agree_level(cloud, cloud->shuffled, level, &draw, &dead) && (live.spread > 0.0))
        {
            sizes[held] = counts[level];
            lengths[held] = dead.spread / live.spread;
            held += 1u;
            directions += (dead.direction > 0.0) ? (live.direction / dead.direction) : 0.0;
            directed += (dead.direction > 0.0) ? 1u : 0u;
        }
    }
    const unsigned int rare = held / 2u;
    mark->length = 0.0;
    for (unsigned int at = 0u; at < held; at += 1u)
    {
        unsigned int below = 0u;
        for (unsigned int other = 0u; other < held; other += 1u)
        {
            below += ((sizes[other] < sizes[at]) || ((sizes[other] == sizes[at]) && (other < at))) ? 1u : 0u;
        }
        mark->length += (below < rare) ? (lengths[at] / (double)rare) : 0.0;
    }
    mark->score = (directed != 0u) ? (directions / (double)directed) : 0.0;
    return (held >= AGREE_LEVELS_LEAST) && (directed != 0u);
}

// The file as a plane of a width, with each side thinned by one step, through the search
static int agree_cloud(const Painting *painting, unsigned int width, AgreeCloud *cloud, AgreeMark *mark)
{
    const unsigned int step = (width >= AGREE_ACROSS) ? (width / AGREE_ACROSS) : 1u;
    const unsigned int rows = ((painting->count / width) + step - 1u) / step;
    cloud->columns = (width + step - 1u) / step;
    cloud->count = 0u;
    if ((rows < AGREE_SIDE_LEAST) || (cloud->columns < AGREE_SIDE_LEAST))
    {
        return 0;
    }
    for (unsigned int row = 0u; row < rows; row += 1u)
    {
        for (unsigned int column = 0u; column < cloud->columns; column += 1u)
        {
            const unsigned int at = (row * step * width) + (column * step);
            cloud->values[cloud->count] = painting->symbols[at] >> AGREE_LEVEL_SHIFT;
            cloud->count += 1u;
        }
    }
    mark->width = width;
    return agree_reduced(cloud, mark);
}

static void agree_ranking_put(VerbaLinea *line, const char *title, const AgreeMark *marks, unsigned int count,
                              unsigned int decimals)
{
    mmgr_line_put(line, title);
    for (unsigned int at = 0u; (at < count) && (at < AGREE_TOP); at += 1u)
    {
        mmgr_line_ch(line, ' ');
        mmgr_line_decimal(line, marks[at].width, 1u);
        mmgr_line_ch(line, ':');
        painting_number_put(line, marks[at].score, decimals, 0u);
    }
    mmgr_line_ch(line, '\n');
}

static void agree_width_put(VerbaLinea *line, unsigned int width)
{
    char cell[16];
    VerbaLinea words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
    mmgr_line_decimal(&words, width, 1u);
    (void)mmgr_line_finish(&words);
    mmgr_line_put_columns(line, cell, 10u);
}

static void agree_row_put(VerbaLinea *line, const char *name, const Painting *painting, AgreeCloud *cloud)
{
    static AgreeMark s_shift[AGREE_WIDTHS];
    static AgreeMark s_cloud[AGREE_WIDTHS];
    unsigned int widths = 0u;
    unsigned int clouds = 0u;
    mmgr_line_put(line, "  ");
    mmgr_line_put_columns(line, name, 15u);
    for (unsigned int width = AGREE_LOW; width <= AGREE_HIGH; width += 1u)
    {
        if ((painting->count % width) == 0u)
        {
            s_shift[widths] = (AgreeMark){.score = 0.0, .width = width};
            widths += 1u;
        }
    }
    if (widths < AGREE_WIDTHS_LEAST)
    {
        mmgr_line_put(line, "only ");
        mmgr_line_decimal(line, widths, 1u);
        mmgr_line_put(line, " candidate widths, nothing to choose between\n");
        return;
    }
    for (unsigned int at = 0u; at < widths; at += 1u)
    {
        s_shift[at].score = agree_shift(painting, s_shift[at].width);
        clouds += agree_cloud(painting, s_shift[at].width, cloud, &s_cloud[clouds]) ? 1u : 0u;
    }
    agree_sorted(s_shift, widths);
    agree_sorted(s_cloud, clouds);
    agree_width_put(line, s_shift[0].width);
    if (clouds == 0u)
    {
        mmgr_line_put(line, "none      cloud found no scorable width\n");
        return;
    }
    agree_width_put(line, s_cloud[0].width);
    mmgr_line_put_columns(line, (s_shift[0].width == s_cloud[0].width) ? "yes" : "no", 11u);
    mmgr_line_put(line, "length ");
    painting_number_put(line, s_cloud[0].length, 3u, 0u);
    mmgr_line_put(line, ", orientation ");
    painting_number_put(line, s_cloud[0].score, 3u, 0u);
    mmgr_line_ch(line, '\n');
    agree_ranking_put(line, "      shift ranking", s_shift, widths, 4u);
    agree_ranking_put(line, "      cloud ranking", s_cloud, clouds, 3u);
}

static unsigned int *agree_taken(unsigned long long count)
{
    return (unsigned int *)platform_cell_taken(count * EMBED_SIZEOF(unsigned int), AGREE_PLACE,
                                               PLATFORM_TIER_TEMPORARY);
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    int ok = 1;
    mmgr_line_put(line, "  picture        shift w   cloud w   agree      cloud departure at its peak\n");
    for (unsigned int at = 0u; ok && (at < PAINTING_COUNT); at += 1u)
    {
        Painting painting;
        const PaintingAnswer answer = painting_read(g_paintings[at], 0u, &painting);
        ok = answer != PAINTING_NO_ROOM;
        if (answer == PAINTING_READ)
        {
            AgreeCloud cloud = {.values = agree_taken(painting.count),
                                .shuffled = agree_taken(painting.count),
                                .points = agree_taken(painting.count),
                                .places = agree_taken((unsigned long long)painting.count + AGREE_SAMPLE)};
            ok = (cloud.values != EMBED_NULL) && (cloud.shuffled != EMBED_NULL) && (cloud.points != EMBED_NULL) &&
                 (cloud.places != EMBED_NULL);
            if (ok)
            {
                agree_row_put(line, g_paintings[at], &painting, &cloud);
            }
            platform_cell_released(cloud.places, AGREE_PLACE);
            platform_cell_released(cloud.points, AGREE_PLACE);
            platform_cell_released(cloud.shuffled, AGREE_PLACE);
            platform_cell_released(cloud.values, AGREE_PLACE);
        }
        painting_released(&painting);
    }
    if (!ok)
    {
        mmgr_line_put(line, "  the pool has no room for a painting\n");
    }
    return ok ? 0 : 1;
}

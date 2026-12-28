// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: ANY-4-006
//
// One representation and one reduction for every corpus of this work. For Section 4.2 of theory/workbooks/orior.
//
//   Usage:  examples/any_corpus/build_any_corpus.sh point_cloud [corpora]     (writes build/point_cloud.csv)
//
// Two instruments are in use here, and three claims took one for the other. Both give a ratio near one for nothing and
// a departure for something. A row of a table does not say which one made it. The cause is that each domain had a
// reader of its own. Text was a sequence, a picture a raster and a structure a grid.
//
// None of that is necessary. Every corpus is a cloud of points with values. Text is places on a line with symbols, and
// sound is the same with amplitudes. A picture is places on a plane, and a structure is places in space. In that form
// one instrument is enough.
//
// The reduction is a sum over vectors. Each point takes the step to the nearest point with the same value. The lengths
// of the steps have a spread. The directions cancel in a plain sum, as two near points reach for each other. They go
// into a sum of outer products, which a sign does not change. That sum is the tensor of orientation, and its largest
// eigenvalue says if the steps share a direction.
//
// A line has one direction, and its tensor is always one. The orientation then does not exist, and the report says so
// and gives no zero. The lengths exist everywhere. The null is that of the other examples: the values in a drawn order
// over the points, with every point in its place.
#include "base/arith/arith.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "compute/instrument/pcg64/pcg64.h"
#include "compute/instrument/symbol_web/symbol_web.h"
#include "compute/instrument/text_corpus/text_corpus.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

#include "../byte_corpus.h"

#define CLOUD_PLACE platform_place_g_program_owner
#define CLOUD_TABLE "build/point_cloud.csv"
#define CLOUD_CAP 200000u
// the least bytes of a file, and the least points of a line
#define CLOUD_LEAST 20000u
// the fewest points of a value that count, and the fewest values of a corpus
#define CLOUD_USES_LEAST 32u
#define CLOUD_VALUES_LEAST 8u
// the points of a value that a plane compares with each other
#define CLOUD_SAMPLE 600u
// The least side of a picture, the points of a side that it keeps, and its levels. A value must come often enough to
// have neighbors of its own
#define CLOUD_SIDE_LEAST 64u
#define CLOUD_SIDE_POINTS 200u
#define CLOUD_LEVELS 32u
#define CLOUD_LEVEL_SHIFT 3u

// A corpus: the label, the points and the values with a score, the two channels, and 1 in `plane` where the second one
// exists
typedef struct
{
    char label[TEXT_CORPUS_NAME];
    unsigned int points;
    unsigned int scored;
    double length;
    double orientation;
    int plane;
    int oriented;
} CloudRow;

// The points of one value on a line, in one walk: the last place, the last step, and the steps to the nearest neighbors
typedef struct
{
    unsigned int count;
    unsigned int last;
    unsigned int step;
    unsigned int first;
    unsigned long long sum;
    unsigned long long squares;
} CloudLine;

// a value by its count and the null over the corpus. `at` is its place among the values
typedef struct
{
    unsigned int count;
    unsigned int at;
    double ratio;
} CloudRatio;

// a name of a file and 1 where it is a text
typedef struct
{
    TextCorpusLanguage name;
    int text;
} CloudName;

// a walk of the folder, which counts with no `names` and keeps them with some
typedef struct
{
    CloudName *names;
    unsigned int count;
    int ok;
} CloudWalk;

// the largest text at 4 bytes a symbol with its copies, and the records of each of its values
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

static int cloud_starts(const char *text, const char *start)
{
    return EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = start,
                      .other_cap = PLATFORM_TEXT_TO_TERMINATOR)
               ? 1
               : 0;
}

static void cloud_entry(void *context, const char *name, int folder)
{
    CloudWalk *const walk = (CloudWalk *)context;
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if ((folder != 0) || (length < 4u))
    {
        return;
    }
    const int text = cloud_starts(&name[length - 4u], ".txt");
    if (!text && !cloud_starts(&name[length - 4u], ".sym"))
    {
        return;
    }
    walk->ok = walk->ok && (length < TEXT_CORPUS_NAME);
    if (walk->ok && (walk->names != EMBED_NULL))
    {
        walk->names[walk->count] = (CloudName){.text = text};
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = walk->names[walk->count].name.name, .src = name, .bytes = length);
    }
    walk->count += 1u;
}

// the names fill to their bound with zeros, and the order of the bound is that of the names
static int cloud_name_order(const void *left, const void *right)
{
    const embed_iword differs = EMBED_CALL(memor.cmp, MemoriaCfg, .src = ((const CloudName *)left)->name.name,
                                           .other = ((const CloudName *)right)->name.name, .bytes = TEXT_CORPUS_NAME);
    return (differs == 0) ? 0 : ((differs < 0) ? -1 : 1);
}

// the smaller count first, and the first value where two counts are equal
static int cloud_ratio_order(const void *left, const void *right)
{
    const CloudRatio *const one = (const CloudRatio *)left;
    const CloudRatio *const other = (const CloudRatio *)right;
    if (one->count != other->count)
    {
        return (one->count < other->count) ? -1 : 1;
    }
    return (one->at < other->at) ? -1 : ((one->at > other->at) ? 1 : 0);
}

// The mean ratio of the rare half of the values. 1, or 0 where the values are too few. `ratios` has room for twice them
static int cloud_rare_half(CloudRatio *ratios, unsigned int count, double *mean)
{
    if (count < CLOUD_VALUES_LEAST)
    {
        return 0;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = ratios, .bytes = EMBED_SIZEOF(CloudRatio),
                     .scratch = &ratios[count], .count = (embed_word)count, .order = cloud_ratio_order);
    *mean = 0.0;
    for (unsigned int at = 0u; at < (count / 2u); at += 1u)
    {
        *mean += ratios[at].ratio / (double)(count / 2u);
    }
    return 1;
}

static void cloud_step_added(CloudLine *line, unsigned int step)
{
    line->sum += step;
    line->squares += (unsigned long long)step * step;
}

// The steps of each value along a line into `lines`. The nearest neighbor of a point is over the smaller of its two
// steps, and each end has one step alone
static void cloud_lines(const unsigned int *values, unsigned int count, unsigned int width, CloudLine *lines)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = lines, .bytes = (embed_word)width * EMBED_SIZEOF(CloudLine), .val = 0u);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        CloudLine *const one = &lines[values[at]];
        const unsigned int step = at - one->last;
        one->first = (one->count == 0u) ? at : one->first;
        if (one->count != 0u)
        {
            cloud_step_added(one, ((one->count == 1u) || (step < one->step)) ? step : one->step);
            one->step = step;
        }
        one->last = at;
        one->count += 1u;
    }
    for (unsigned int value = 0u; value < width; value += 1u)
    {
        if (lines[value].count > 1u)
        {
            cloud_step_added(&lines[value], lines[value].step);
        }
    }
}

// the deviation of the steps of a value over their mean
static double cloud_line_spread(const CloudLine *line)
{
    const double mean = (double)line->sum / (double)line->count;
    const double squares = (double)line->squares / (double)line->count;
    return (mean > 0.0) ? (arith_root(arith_max(squares - (mean * mean), 0.0)) / mean) : 0.0;
}

// The length channel of the values on a line. 1, 0 where too few values count, or -1 with no room
static int cloud_line_reduced(const unsigned int *values, unsigned int count, unsigned int width, CloudRow *row)
{
    // the cells go back at the end of this call: the temporary tier
    unsigned int *const shuffled = (unsigned int *)platform_cell_taken(
        (unsigned long long)count * EMBED_SIZEOF(unsigned int), CLOUD_PLACE, PLATFORM_TIER_TEMPORARY);
    CloudLine *const lines =
        (CloudLine *)platform_cell_taken(2ULL * width * EMBED_SIZEOF(CloudLine), CLOUD_PLACE, PLATFORM_TIER_TEMPORARY);
    CloudRatio *const ratios = (CloudRatio *)platform_cell_taken(2ULL * width * EMBED_SIZEOF(CloudRatio), CLOUD_PLACE,
                                                                 PLATFORM_TIER_TEMPORARY);
    int answer = ((shuffled != EMBED_NULL) && (lines != EMBED_NULL) && (ratios != EMBED_NULL)) ? 0 : -1;
    if (answer == 0)
    {
        Pcg64 draw;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shuffled, .src = values,
                   .bytes = (embed_word)count * EMBED_SIZEOF(unsigned int));
        pcg64_seeded(&draw, BYTE_CORPUS_SEED);
        pcg64_shuffled(&draw, shuffled, count);
        cloud_lines(values, count, width, lines);
        cloud_lines(shuffled, count, width, &lines[width]);
        row->scored = 0u;
        for (unsigned int value = 0u; value < width; value += 1u)
        {
            const double live = (lines[value].count >= CLOUD_USES_LEAST) ? cloud_line_spread(&lines[value]) : 0.0;
            if (live > 0.0)
            {
                ratios[row->scored] = (CloudRatio){.count = lines[value].count,
                                                   .at = lines[value].first,
                                                   .ratio = cloud_line_spread(&lines[width + value]) / live};
                row->scored += 1u;
            }
        }
        answer = cloud_rare_half(ratios, row->scored, &row->length);
    }
    platform_cell_released(ratios, CLOUD_PLACE);
    platform_cell_released(lines, CLOUD_PLACE);
    platform_cell_released(shuffled, CLOUD_PLACE);
    return answer;
}

// The steps between the points of one value on a plane: their spread, and how much they share a direction, from 0 to 1.
// The points come from `points` as places in a grid of `across` columns, at max CLOUD_SAMPLE of them that the generator
// draws. 1, or 0 where too few of them have a neighbor
static int cloud_plane_steps(const unsigned int *points, unsigned int count, unsigned int across, Pcg64 *draw,
                             unsigned int *room, double *spread, double *bias)
{
    const unsigned int *chosen = EMBED_NULL;
    unsigned int held = count;
    double lengths = 0.0;
    double squares = 0.0;
    double tensor[3] = {0.0, 0.0, 0.0};
    unsigned int alive = 0u;
    if (count < CLOUD_USES_LEAST)
    {
        return 0;
    }
    if (count > CLOUD_SAMPLE)
    {
        chosen = pcg64_chosen(draw, count, CLOUD_SAMPLE, room);
        held = CLOUD_SAMPLE;
    }
    for (unsigned int one = 0u; one < held; one += 1u)
    {
        const unsigned int here = points[(chosen != EMBED_NULL) ? chosen[one] : one];
        long long best = 0LL;
        double step[2] = {0.0, 0.0};
        for (unsigned int other = 0u; other < held; other += 1u)
        {
            const unsigned int there = points[(chosen != EMBED_NULL) ? chosen[other] : other];
            const long long right = (long long)(here % across) - (long long)(there % across);
            const long long down = (long long)(here / across) - (long long)(there / across);
            const long long apart = (right * right) + (down * down);
            if ((other != one) && ((best == 0LL) || (apart < best)))
            {
                best = apart;
                step[0] = (double)right;
                step[1] = (double)down;
            }
        }
        // two points of a grid are never at one place, and so each point has a neighbor
        const double length = arith_root((double)best);
        lengths += length;
        squares += (double)best;
        tensor[0] += (step[0] * step[0]) / (double)best;
        tensor[1] += (step[0] * step[1]) / (double)best;
        tensor[2] += (step[1] * step[1]) / (double)best;
        alive += 1u;
    }
    const double mean = lengths / (double)alive;
    *spread = arith_root(arith_max((squares / (double)alive) - (mean * mean), 0.0)) / mean;
    // the larger eigenvalue of two rows, less the half that no direction gives, over the other half
    const double middle = (tensor[0] + tensor[2]) / (2.0 * (double)alive);
    const double half = (tensor[0] - tensor[2]) / (2.0 * (double)alive);
    const double top = middle + arith_hypot(half, tensor[1] / (double)alive);
    *bias = (top - 0.5) / 0.5;
    return 1;
}

// the points of each level in order, those of a level after those of the one before it
static void cloud_levels(const unsigned int *values, unsigned int count, unsigned int *points,
                         unsigned int firsts[CLOUD_LEVELS + 1u])
{
    unsigned int next[CLOUD_LEVELS + 1u] = {0u};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        next[values[at] + 1u] += 1u;
    }
    firsts[0] = 0u;
    for (unsigned int level = 0u; level < CLOUD_LEVELS; level += 1u)
    {
        firsts[level + 1u] = firsts[level] + next[level + 1u];
        next[level] = firsts[level];
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        points[next[values[at]]] = at;
        next[values[at]] += 1u;
    }
}

// Both channels of a picture, where `cells` has room for four of it and a sample. 1, or 0 where too few levels count
static int cloud_plane_reduced(unsigned int *cells, unsigned int count, unsigned int across, CloudRow *row)
{
    unsigned int *const live_points = &cells[count];
    unsigned int *const dead_points = &cells[2ULL * count];
    unsigned int *const room = &cells[3ULL * count];
    unsigned int live_firsts[CLOUD_LEVELS + 1u];
    unsigned int dead_firsts[CLOUD_LEVELS + 1u];
    CloudRatio ratios[2u * CLOUD_LEVELS];
    unsigned int oriented = 0u;
    Pcg64 draw;
    cloud_levels(cells, count, live_points, live_firsts);
    pcg64_seeded(&draw, BYTE_CORPUS_SEED);
    pcg64_shuffled(&draw, cells, count);
    cloud_levels(cells, count, dead_points, dead_firsts);
    pcg64_seeded(&draw, BYTE_CORPUS_SEED);
    row->scored = 0u;
    row->orientation = 0.0;
    for (unsigned int level = 0u; level < CLOUD_LEVELS; level += 1u)
    {
        const unsigned int held = live_firsts[level + 1u] - live_firsts[level];
        double spreads[2] = {0.0, 0.0};
        double biases[2] = {0.0, 0.0};
        const int live =
            cloud_plane_steps(&live_points[live_firsts[level]], held, across, &draw, room, &spreads[0], &biases[0]);
        const int dead =
            cloud_plane_steps(&dead_points[dead_firsts[level]], held, across, &draw, room, &spreads[1], &biases[1]);
        if (!live || !dead || (spreads[0] <= 0.0))
        {
            continue;
        }
        ratios[row->scored] = (CloudRatio){.count = held, .at = level, .ratio = spreads[1] / spreads[0]};
        row->scored += 1u;
        row->orientation += (biases[1] > 0.0) ? (biases[0] / biases[1]) : 0.0;
        oriented += (biases[1] > 0.0) ? 1u : 0u;
    }
    row->oriented = oriented != 0u;
    row->orientation /= row->oriented ? (double)oriented : 1.0;
    return cloud_rare_half(ratios, row->scored, &row->length);
}

// A square picture of bytes, with about CLOUD_SIDE_POINTS points to a side. 1, 0 where it is no picture or too few
// levels count, or -1 with no room
static int cloud_picture(const unsigned char *bytes, unsigned long long size, CloudRow *row)
{
    // Explicit cast of a side, which the root of a size of 64 bits holds to 32
    const unsigned int side = (unsigned int)arith_root_whole(size);
    if ((((unsigned long long)side * side) != size) || (side < CLOUD_SIDE_LEAST))
    {
        return 0;
    }
    const unsigned int step = (side >= (2u * CLOUD_SIDE_POINTS)) ? (side / CLOUD_SIDE_POINTS) : 1u;
    const unsigned int across = (side + step - 1u) / step;
    const unsigned int count = across * across;
    // the cell goes back at the end of this call: the temporary tier
    unsigned int *const cells = (unsigned int *)platform_cell_cleared(
        (4ULL * count) + CLOUD_SAMPLE, EMBED_SIZEOF(unsigned int), CLOUD_PLACE, PLATFORM_TIER_TEMPORARY);
    for (unsigned int at = 0u; (cells != EMBED_NULL) && (at < count); at += 1u)
    {
        const unsigned long long down = (unsigned long long)(at / across) * step;
        cells[at] =
            (unsigned int)bytes[(down * side) + ((unsigned long long)(at % across) * step)] >> CLOUD_LEVEL_SHIFT;
    }
    row->plane = 1;
    row->points = count;
    const int answer = (cells != EMBED_NULL) ? cloud_plane_reduced(cells, count, across, row) : -1;
    platform_cell_released(cells, CLOUD_PLACE);
    return answer;
}

// A text or a file of bytes as points on a line. A text takes its characters, as Chinese has no other width. The rank
// of a character stands for it. 1, 0 where too few values count, or -1 with no room
static int cloud_sequence(const unsigned char *bytes, unsigned long long size, int text, CloudRow *row)
{
    int answer = -1;
    // the cell goes back at the end of this call: the temporary tier
    unsigned int *const symbols = (unsigned int *)platform_cell_taken(CLOUD_CAP * EMBED_SIZEOF(unsigned int),
                                                                      CLOUD_PLACE, PLATFORM_TIER_TEMPORARY);
    if (symbols == EMBED_NULL)
    {
        return -1;
    }
    if (text)
    {
        SymbolRanking ranking;
        row->points = text_corpus_symbols(bytes, size, symbols, CLOUD_CAP);
        answer = (row->points < CLOUD_LEAST) ? 0 : -1;
        if ((answer != 0) && symbol_ranking_made(&(SymbolRankingCfg){
                                 .symbols = symbols, .count = row->points, .place = CLOUD_PLACE, .ranking = &ranking}))
        {
            answer = cloud_line_reduced(ranking.ranks, row->points, ranking.distinct, row);
            symbol_ranking_released(&ranking);
        }
    }
    else
    {
        // Explicit cast of a count that the cap bounds
        row->points = (size < CLOUD_CAP) ? (unsigned int)size : CLOUD_CAP;
        for (unsigned int at = 0u; at < row->points; at += 1u)
        {
            symbols[at] = bytes[at];
        }
        answer = (row->points < CLOUD_LEAST) ? 0 : cloud_line_reduced(symbols, row->points, BYTE_CORPUS_WIDTH, row);
    }
    platform_cell_released(symbols, CLOUD_PLACE);
    return answer;
}

// the row of one file. 1, 0 where the file has none, or -1 where it does not read or the pool has no room
static int cloud_file(const char *folder, const CloudName *name, CloudRow *row)
{
    char path[TEXT_CORPUS_PATH];
    unsigned long long size = 0ULL;
    VerbaLinea words = mmgr_line_over(path, TEXT_CORPUS_PATH);
    mmgr_line_put(&words, folder);
    mmgr_line_ch(&words, '/');
    mmgr_line_put(&words, name->name.name);
    const int formed = mmgr_line_ok(&words);
    (void)mmgr_line_finish(&words);
    *row = (CloudRow){.points = 0u};
    words = mmgr_line_over(row->label, TEXT_CORPUS_NAME);
    (void)mmgr_line_put_max(&words, name->name.name,
                            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name->name.name, .cap = TEXT_CORPUS_NAME) -
                                4u);
    (void)mmgr_line_finish(&words);
    if (!formed || !platform_file_size(path, &size))
    {
        return -1;
    }
    if (size < CLOUD_LEAST)
    {
        return 0;
    }
    const unsigned char *const bytes = platform_file_mapped(path, &size);
    if (bytes == EMBED_NULL)
    {
        return -1;
    }
    const int picture = cloud_starts(row->label, "art_") || cloud_starts(row->label, "img_");
    const int answer = picture ? cloud_picture(bytes, size, row) : cloud_sequence(bytes, size, name->text, row);
    platform_file_unmapped(bytes, size);
    return answer;
}

static int cloud_table_written(const CloudRow *rows, unsigned int count)
{
    PlatformFile *const file = platform_file_open(CLOUD_TABLE, "wb");
    if (file == EMBED_NULL)
    {
        return 0;
    }
    VerbaLinea *const table = platform_file_line(file);
    mmgr_line_put(table, "corpus,dims,points,values,length,orientation\n");
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(table, rows[at].label);
        mmgr_line_put(table, rows[at].plane ? ",2," : ",1,");
        mmgr_line_decimal(table, rows[at].points, 1u);
        mmgr_line_ch(table, ',');
        mmgr_line_decimal(table, rows[at].scored, 1u);
        mmgr_line_ch(table, ',');
        mmgr_line_fixed(table, rows[at].length, 6u, 0u, EMBED_FALSE);
        mmgr_line_ch(table, ',');
        if (rows[at].oriented)
        {
            mmgr_line_fixed(table, rows[at].orientation, 6u, 0u, EMBED_FALSE);
        }
        mmgr_line_ch(table, '\n');
    }
    return platform_file_close(file) == 0;
}

// the bytes of a label before its first "_", which name its family
static embed_word cloud_family(const CloudRow *row)
{
    return EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = row->label, .cap = TEXT_CORPUS_NAME, .other = "_",
                      .other_cap = 2u);
}

// the order of the families of two rows by their names
static int cloud_family_order(const CloudRow *one, const CloudRow *other)
{
    const embed_word first = cloud_family(one);
    const embed_word second = cloud_family(other);
    const embed_iword differs = EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->label, .other = other->label,
                                           .bytes = (first < second) ? first : second);
    if (differs != 0)
    {
        return (differs < 0) ? -1 : 1;
    }
    return (first < second) ? -1 : ((first > second) ? 1 : 0);
}

// The line of each family, in the order of their names. The order of the files can put one family between two parts of
// another, and each family gathers its own rows
static void cloud_families_put(VerbaLinea *line, const CloudRow *rows, unsigned int count)
{
    unsigned int first = count;
    for (;;)
    {
        // the row of the next family by name, after the one that went out last
        unsigned int next = count;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            const int after = (first == count) || (cloud_family_order(&rows[at], &rows[first]) > 0);
            next = (after && ((next == count) || (cloud_family_order(&rows[at], &rows[next]) < 0))) ? at : next;
        }
        if (next == count)
        {
            return;
        }
        first = next;
        double sum = 0.0;
        double squares = 0.0;
        double orientation = 0.0;
        unsigned int members = 0u;
        unsigned int oriented = 0u;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            const int member = cloud_family_order(&rows[first], &rows[at]) == 0;
            sum += member ? rows[at].length : 0.0;
            members += member ? 1u : 0u;
            orientation += (member && rows[at].oriented) ? rows[at].orientation : 0.0;
            oriented += (member && rows[at].oriented) ? 1u : 0u;
        }
        const double mean = sum / (double)members;
        for (unsigned int at = first; at < count; at += 1u)
        {
            const double apart = rows[at].length - mean;
            squares += (cloud_family_order(&rows[first], &rows[at]) == 0) ? (apart * apart) : 0.0;
        }
        char cell[TEXT_CORPUS_NAME];
        VerbaLinea words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
        (void)mmgr_line_put_max(&words, rows[first].label, cloud_family(&rows[first]));
        (void)mmgr_line_finish(&words);
        mmgr_line_put(line, "  ");
        byte_corpus_name_put(line, cell, 12u);
        byte_corpus_count_put(line, members, 7u);
        byte_corpus_count_put(line, rows[first].plane ? 2u : 1u, 5u);
        words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
        mmgr_line_fixed(&words, mean, 3u, 0u, EMBED_FALSE);
        mmgr_line_put(&words, ", ");
        mmgr_line_fixed(&words, arith_root(squares / (double)members), 3u, 0u, EMBED_FALSE);
        (void)mmgr_line_finish(&words);
        byte_corpus_name_put(line, cell, 16u);
        if (oriented != 0u)
        {
            mmgr_line_fixed(line, orientation / (double)oriented, 3u, 0u, EMBED_FALSE);
            mmgr_line_ch(line, '\n');
        }
        else
        {
            mmgr_line_put(line, "not defined on a line\n");
        }
    }
}

// The correlation of the ranks of the alphabets with the ranks of the lengths, two equal values in the order of the
// names. A channel that follows the size of the alphabet compares alphabets, and no corpora
static double cloud_correlation(const CloudRow *rows, unsigned int count)
{
    const double middle = ((double)count - 1.0) / 2.0;
    double products = 0.0;
    double squares = 0.0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        unsigned int scored = 0u;
        unsigned int length = 0u;
        for (unsigned int other = 0u; other < count; other += 1u)
        {
            const int before = other < at;
            scored += ((rows[other].scored < rows[at].scored) || (before && (rows[other].scored == rows[at].scored)))
                          ? 1u
                          : 0u;
            length += ((rows[other].length < rows[at].length) || (before && (rows[other].length == rows[at].length)))
                          ? 1u
                          : 0u;
        }
        products += ((double)scored - middle) * ((double)length - middle);
        squares += ((double)scored - middle) * ((double)scored - middle);
    }
    return products / squares;
}

static void cloud_report_put(VerbaLinea *line, const CloudRow *rows, unsigned int count)
{
    unsigned int least = rows[0].scored;
    unsigned int most = rows[0].scored;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        least = (rows[at].scored < least) ? rows[at].scored : least;
        most = (rows[at].scored > most) ? rows[at].scored : most;
    }
    mmgr_line_put(line, "  ");
    byte_corpus_name_put(line, "family", 12u);
    byte_corpus_name_put(line, "corpora", 7u);
    byte_corpus_name_put(line, "dims", 5u);
    byte_corpus_name_put(line, "length mean, sd", 16u);
    mmgr_line_put(line, "orientation\n");
    cloud_families_put(line, rows, count);
    mmgr_line_put(line, "\n  alphabet size against the length channel, over ");
    mmgr_line_decimal(line, count, 1u);
    mmgr_line_put(line, " corpora: rho ");
    mmgr_line_fixed(line, cloud_correlation(rows, count), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(line, "\n  values scored run ");
    mmgr_line_decimal(line, least, 1u);
    mmgr_line_put(line, " to ");
    mmgr_line_decimal(line, most, 1u);
    mmgr_line_put(line, "\n\n  wrote " CLOUD_TABLE " with ");
    mmgr_line_decimal(line, count, 1u);
    mmgr_line_put(line, " rows\n");
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    CloudWalk walk = {.ok = 1};
    if (!platform_folder_listed(folder, cloud_entry, &walk) || !walk.ok || (walk.count == 0u))
    {
        mmgr_line_put(line, "  no corpora in the folder\n");
        return 1;
    }
    // Both cells last to the end of the program and grow with the folder: the persistent tier
    const unsigned int named = walk.count;
    walk.names = (CloudName *)platform_cell_cleared(2ULL * named, EMBED_SIZEOF(CloudName), CLOUD_PLACE,
                                                    PLATFORM_TIER_PERSISTENT);
    CloudRow *const rows =
        (CloudRow *)platform_cell_cleared(named, EMBED_SIZEOF(CloudRow), CLOUD_PLACE, PLATFORM_TIER_PERSISTENT);
    walk.count = 0u;
    int ok = (walk.names != EMBED_NULL) && (rows != EMBED_NULL) && platform_folder_listed(folder, cloud_entry, &walk) &&
             walk.ok && (walk.count == named);
    if (ok)
    {
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = walk.names, .bytes = EMBED_SIZEOF(CloudName),
                         .scratch = &walk.names[named], .count = (embed_word)named, .order = cloud_name_order);
    }
    unsigned int count = 0u;
    for (unsigned int at = 0u; ok && (at < named); at += 1u)
    {
        const int answer = cloud_file(folder, &walk.names[at], &rows[count]);
        ok = answer >= 0;
        count += (answer > 0) ? 1u : 0u;
    }
    if (!ok || (count == 0u) || !cloud_table_written(rows, count))
    {
        mmgr_line_put(line, "  a corpus did not read, the table did not write, or the pool has no room\n");
        return 1;
    }
    cloud_report_put(line, rows, count);
    return 0;
}

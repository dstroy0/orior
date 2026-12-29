// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// painting.c: the read of a corpus into its two cells, the two correlations, and the columns of a report
#include "painting.h"

#include "base/arith/arith.h"
#include "cellularum_laboro/cellularum_laboro.h"

#define PAINTING_PLACE platform_place_g_program_owner
#define PAINTING_PATH 256u
#define PAINTING_CELL 48u
// the bytes of a complex number
#define PAINTING_COMPLEX 16ULL

const char *const g_paintings[PAINTING_COUNT] = {"art_hokusai", "art_mondrian", "art_seurat",  "art_starry",
                                                 "art_turner",  "art_vermeer",  "art_whistler"};

static void painting_path(const char *name, char path[PAINTING_PATH])
{
    VerbaLinea words = mmgr_line_over(path, PAINTING_PATH);
    mmgr_line_put(&words, PAINTING_FOLDER);
    mmgr_line_put(&words, name);
    mmgr_line_put(&words, ".sym");
    (void)mmgr_line_finish(&words);
}

unsigned long long painting_pool(unsigned int times)
{
    unsigned long long most = 0ULL;
    for (unsigned int at = 0u; at < PAINTING_COUNT; at += 1u)
    {
        char path[PAINTING_PATH];
        unsigned long long bytes = 0ULL;
        painting_path(g_paintings[at], path);
        most = (platform_file_size(path, &bytes) && (bytes > most)) ? bytes : most;
    }
    return (most * times * PAINTING_COMPLEX) + (1ULL << 26u);
}

PaintingAnswer painting_read(const char *name, unsigned int cap, Painting *painting)
{
    char path[PAINTING_PATH];
    unsigned long long size = 0ULL;
    unsigned long long got = 0ULL;
    *painting = (Painting){0};
    painting_path(name, path);
    if (!platform_file_size(path, &size) || (size == 0ULL))
    {
        return PAINTING_ABSENT;
    }
    const unsigned long long count = ((cap != 0u) && (size > cap)) ? cap : size;
    unsigned char *const bytes = (unsigned char *)platform_cell_taken(count, PAINTING_PLACE, PLATFORM_TIER_TEMPORARY);
    // the values outlast this call, and their caller gives them back
    painting->values =
        (double *)platform_cell_taken(count * EMBED_SIZEOF(double), PAINTING_PLACE, PLATFORM_TIER_PERSISTENT);
    painting->symbols = (unsigned int *)platform_cell_taken(count * EMBED_SIZEOF(unsigned int), PAINTING_PLACE,
                                                            PLATFORM_TIER_PERSISTENT);
    const int ok = (bytes != EMBED_NULL) && (painting->values != EMBED_NULL) && (painting->symbols != EMBED_NULL);
    const int read = ok && platform_file_read_at(path, 0ULL, bytes, count, &got) && (got == count);
    for (unsigned long long at = 0ULL; read && (at < count); at += 1ULL)
    {
        painting->values[at] = (double)bytes[at];
        painting->symbols[at] = bytes[at];
    }
    platform_cell_released(bytes, PAINTING_PLACE);
    if (!read)
    {
        painting_released(painting);
        return ok ? PAINTING_ABSENT : PAINTING_NO_ROOM;
    }
    // Explicit cast of a count of pixels below 2 to the 32
    painting->count = (unsigned int)count;
    painting->rows = painting->count / PAINTING_WIDTH;
    return PAINTING_READ;
}

void painting_released(Painting *painting)
{
    platform_cell_released(painting->symbols, PAINTING_PLACE);
    platform_cell_released(painting->values, PAINTING_PLACE);
    *painting = (Painting){0};
}

double painting_correlation(const double *left, const double *right, unsigned int count)
{
    double left_mean = 0.0;
    double right_mean = 0.0;
    double products = 0.0;
    double left_squares = 0.0;
    double right_squares = 0.0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        left_mean += left[at];
        right_mean += right[at];
    }
    left_mean /= (double)count;
    right_mean /= (double)count;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        products += (left[at] - left_mean) * (right[at] - right_mean);
        left_squares += (left[at] - left_mean) * (left[at] - left_mean);
        right_squares += (right[at] - right_mean) * (right[at] - right_mean);
    }
    const double spread = arith_root(left_squares) * arith_root(right_squares);
    return (spread > 0.0) ? (products / spread) : 0.0;
}

static void painting_ranked(const double *values, unsigned int count, double ranks[PAINTING_COUNT])
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        unsigned int below = 0u;
        for (unsigned int other = 0u; other < count; other += 1u)
        {
            below += ((values[other] < values[at]) || ((values[other] == values[at]) && (other < at))) ? 1u : 0u;
        }
        ranks[at] = (double)below;
    }
}

double painting_rank_correlation(const double *left, const double *right, unsigned int count)
{
    double one[PAINTING_COUNT];
    double other[PAINTING_COUNT];
    painting_ranked(left, count, one);
    painting_ranked(right, count, other);
    return painting_correlation(one, other, count);
}

void painting_number_put(VerbaLinea *line, double value, unsigned int decimals, unsigned int columns)
{
    char cell[PAINTING_CELL];
    VerbaLinea words = mmgr_line_over(cell, PAINTING_CELL);
    mmgr_line_fixed(&words, value, decimals, 0u, EMBED_FALSE);
    (void)mmgr_line_finish(&words);
    mmgr_line_put_columns(line, cell, columns);
}

void painting_text_right_put(VerbaLinea *line, const char *text, unsigned int columns)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PAINTING_CELL);
    for (embed_word at = length; at < columns; at += 1u)
    {
        mmgr_line_ch(line, ' ');
    }
    mmgr_line_put(line, text);
}

void painting_right_put(VerbaLinea *line, double value, unsigned int decimals, unsigned int columns)
{
    char cell[PAINTING_CELL];
    VerbaLinea words = mmgr_line_over(cell, PAINTING_CELL);
    mmgr_line_fixed(&words, value, decimals, 0u, EMBED_FALSE);
    (void)mmgr_line_finish(&words);
    painting_text_right_put(line, cell, columns);
}

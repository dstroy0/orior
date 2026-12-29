// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: ART-2-001
//
// A plane through one dimension, with the bits of its two coordinates in turn (theory/workbooks/orior, Section 4.2).
//
//   Usage:  examples/art/build_art.sh morton_squash
//
// A picture goes into a file row after row. Two pixels one above the other are thus a whole width apart in the file. A
// reader with no width in it does not see the second dimension.
//
// An index with one bit of the column and then one bit of the row, up to their last bits, needs no width. Two pixels
// near each other in the plane are near each other in the index. The plane is inside one dimension, and nothing of it
// goes away.
//
// The program takes three exponents of each picture: over the plane, along that index, and along the file as it is.
// The plane has the true answer. A curve that fills a plane covers its area with a length. The exponent along the index
// must thus be one half of that of the plane. The order of the file is the control, and it must fail.
#include "base/arith/arith.h"
#include "compute/instrument/spectral_exponent/spectral_exponent.h"

#include "../painting.h"

#define SQUASH_PLACE platform_place_g_program_owner
// the bits of the longer side of a picture
#define SQUASH_BITS 16u
#define SQUASH_LEAST 5u

typedef struct
{
    const char *names[PAINTING_COUNT];
    double planes[PAINTING_COUNT];
    double walks[PAINTING_COUNT];
    double stored[PAINTING_COUNT];
    unsigned int count;
} SquashRows;

// a complex transform with its work past a power of two, beside the values and the walk
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return painting_pool(16u);
}

// the bits of a coordinate that an index has in every second place, from the first one on
static unsigned int squash_side(unsigned long long index)
{
    unsigned int side = 0u;
    for (unsigned int bit = 0u; bit < SQUASH_BITS; bit += 1u)
    {
        // Explicit cast of one bit
        side |= (unsigned int)((index >> (2u * bit)) & 1ULL) << bit;
    }
    return side;
}

// The values in the order of the index. An index past a side of the plane is no pixel
static void squash_walked(const Painting *painting, double *walk)
{
    const unsigned int count = painting->rows * PAINTING_WIDTH;
    unsigned int found = 0u;
    for (unsigned long long index = 0ULL; found < count; index += 1ULL)
    {
        const unsigned int column = squash_side(index);
        const unsigned int row = squash_side(index >> 1u);
        if ((column < PAINTING_WIDTH) && (row < painting->rows))
        {
            walk[found] = painting->values[(row * PAINTING_WIDTH) + column];
            found += 1u;
        }
    }
}

// one picture as a row of the report. 0 where the pool cannot meet a cell
static int squash_row_put(VerbaLinea *line, const char *name, const Painting *painting, SquashRows *rows)
{
    const unsigned int count = painting->rows * PAINTING_WIDTH;
    double *const walk =
        (double *)platform_cell_taken(count * EMBED_SIZEOF(double), SQUASH_PLACE, PLATFORM_TIER_TEMPORARY);
    double plane = 0.0;
    double stored = 0.0;
    SpectralFit fit = {0};
    if (walk == EMBED_NULL)
    {
        return 0;
    }
    squash_walked(painting, walk);
    const SpectralAnswer first =
        spectral_exponent_plane(painting->values, painting->rows, PAINTING_WIDTH, SQUASH_PLACE, &plane);
    const SpectralAnswer second = spectral_line_fit(walk, count, SQUASH_PLACE, &fit);
    const SpectralAnswer third = spectral_exponent_line(painting->values, count, SQUASH_PLACE, &stored);
    platform_cell_released(walk, SQUASH_PLACE);
    if ((first == SPECTRAL_MADE) && (second == SPECTRAL_MADE) && (third == SPECTRAL_MADE))
    {
        rows->names[rows->count] = name;
        rows->planes[rows->count] = plane;
        rows->walks[rows->count] = fit.exponent;
        rows->stored[rows->count] = stored;
        rows->count += 1u;
        mmgr_line_put(line, "  ");
        mmgr_line_put_columns(line, name, 17u);
        painting_number_put(line, plane, 3u, 12u);
        painting_number_put(line, fit.exponent, 3u, 12u);
        painting_number_put(line, stored, 3u, 12u);
        painting_number_put(line, fit.quality, 3u, 10u);
        painting_number_put(line, fit.exponent / plane, 3u, 0u);
        mmgr_line_ch(line, '\n');
    }
    return (first != SPECTRAL_NO_ROOM) && (second != SPECTRAL_NO_ROOM) && (third != SPECTRAL_NO_ROOM);
}

static void squash_rank_put(VerbaLinea *line, const char *title, const double *series, const SquashRows *rows)
{
    mmgr_line_put(line, "\n  ");
    mmgr_line_put(line, title);
    mmgr_line_put(line, " against the plane over ");
    mmgr_line_decimal(line, rows->count, 1u);
    mmgr_line_put(line, " paintings: rho ");
    painting_number_put(line, painting_rank_correlation(rows->planes, series, rows->count), 3u, 0u);
}

static void squash_shares_put(VerbaLinea *line, const SquashRows *rows)
{
    double mean = 0.0;
    double squares = 0.0;
    for (unsigned int at = 0u; at < rows->count; at += 1u)
    {
        mean += (rows->walks[at] / rows->planes[at]) / (double)rows->count;
    }
    for (unsigned int at = 0u; at < rows->count; at += 1u)
    {
        const double apart = (rows->walks[at] / rows->planes[at]) - mean;
        squares += (apart * apart) / (double)rows->count;
    }
    mmgr_line_put(line, "\n  interleaved over plane: mean ");
    painting_number_put(line, mean, 3u, 0u);
    mmgr_line_put(line, ", spread ");
    painting_number_put(line, arith_root(squares), 3u, 0u);
    mmgr_line_put(line, " over ");
    mmgr_line_decimal(line, rows->count, 1u);
    mmgr_line_put(line, " paintings\n  picture          twice walked  plane         miss\n");
    for (unsigned int at = 0u; at < rows->count; at += 1u)
    {
        const double twice = 2.0 * rows->walks[at];
        mmgr_line_put(line, "  ");
        mmgr_line_put_columns(line, rows->names[at], 17u);
        painting_number_put(line, twice, 3u, 14u);
        painting_number_put(line, rows->planes[at], 3u, 14u);
        painting_number_put(line, twice - rows->planes[at], 3u, 0u);
        mmgr_line_ch(line, '\n');
    }
    squash_rank_put(line, "interleaved", rows->walks, rows);
    squash_rank_put(line, "as stored", rows->stored, rows);
    mmgr_line_ch(line, '\n');
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    SquashRows rows = {0};
    int ok = 1;
    mmgr_line_put(line, "  picture          plane       interleaved as stored   fit r2    interleaved vs plane\n");
    for (unsigned int at = 0u; ok && (at < PAINTING_COUNT); at += 1u)
    {
        Painting painting;
        const PaintingAnswer answer = painting_read(g_paintings[at], 0u, &painting);
        if (answer == PAINTING_ABSENT)
        {
            mmgr_line_put(line, "  ");
            mmgr_line_put_columns(line, g_paintings[at], 17u);
            mmgr_line_put(line, "not present\n");
        }
        ok = (answer != PAINTING_NO_ROOM) && ((answer != PAINTING_READ) || (painting.rows < PAINTING_ROWS_LEAST) ||
                                              squash_row_put(line, g_paintings[at], &painting, &rows));
        painting_released(&painting);
    }
    if (!ok)
    {
        mmgr_line_put(line, "  the pool has no room for a painting\n");
        return 1;
    }
    if (rows.count >= SQUASH_LEAST)
    {
        squash_shares_put(line, &rows);
    }
    return 0;
}

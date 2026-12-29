// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: ART-4-003
//
// How much of a picture comes back from a part of it (theory/workbooks/orior, Section 4.11).
//
//   Usage:  examples/art/build_art.sh regeneration_limit
//
// The Fourier transform of a picture has an amount for each frequency and an angle, which is where the wave of that
// frequency stands. An exponent is a summary of the amounts, and it says nothing about the angles. Oppenheim and Lim
// (1981) found that the angles of a picture carry nearly all of it.
//
// The program makes each picture again from four parts of it. The first one is a random field with the exponent of the
// picture, and it costs one number. The second one is every amount, with random angles. The third one is every angle,
// with one amount for all of them. The last one is the whole set.
//
// The measurement is the correlation with the picture, beside how many numbers each one needs. Two tables then round
// each angle to a few steps of the circle, as the cost of an angle is its count of bits.
#include "base/arith/arith.h"
#include "compute/instrument/fourier/fourier.h"
#include "compute/instrument/pcg64/pcg64.h"
#include "compute/instrument/spectral_exponent/spectral_exponent.h"

#include "../painting.h"

#define AGAIN_PLACE platform_place_g_program_owner
#define AGAIN_SEED 0x51F7u
#define AGAIN_PI 3.141592653589793
#define AGAIN_BITS 5u

static const unsigned int s_bits[AGAIN_BITS] = {1u, 2u, 3u, 4u, 6u};

// The transform of one picture, a second one of the same size, and the values that come back. The two plans are
// those of its sides
typedef struct
{
    FourierPlan down;
    FourierPlan across;
    FourierValue *spectrum;
    FourierValue *work;
    double *back;
    double mean_amount;
    unsigned int count;
} AgainField;

// two transforms, the work of the exponent, and the values
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return painting_pool(8u);
}

static void again_released(AgainField *field)
{
    platform_cell_released(field->back, AGAIN_PLACE);
    platform_cell_released(field->work, AGAIN_PLACE);
    platform_cell_released(field->spectrum, AGAIN_PLACE);
    fourier_released(&field->across);
    fourier_released(&field->down);
}

static double again_amount(FourierValue value)
{
    return arith_root((value.real * value.real) + (value.imaginary * value.imaginary));
}

// The transform of a picture less its mean. 1, or 0 where the pool cannot meet a cell
static int again_made(const Painting *painting, AgainField *field)
{
    double mean = 0.0;
    field->count = painting->rows * PAINTING_WIDTH;
    const unsigned long long complex = (unsigned long long)field->count * EMBED_SIZEOF(FourierValue);
    const int down = fourier_planned(painting->rows, AGAIN_PLACE, &field->down);
    const int across = fourier_planned(PAINTING_WIDTH, AGAIN_PLACE, &field->across);
    field->spectrum = (FourierValue *)platform_cell_taken(complex, AGAIN_PLACE, PLATFORM_TIER_TEMPORARY);
    field->work = (FourierValue *)platform_cell_taken(complex, AGAIN_PLACE, PLATFORM_TIER_TEMPORARY);
    field->back = (double *)platform_cell_taken((unsigned long long)field->count * EMBED_SIZEOF(double), AGAIN_PLACE,
                                                PLATFORM_TIER_TEMPORARY);
    if (!down || !across || (field->spectrum == EMBED_NULL) || (field->work == EMBED_NULL) ||
        (field->back == EMBED_NULL))
    {
        again_released(field);
        return 0;
    }
    for (unsigned int at = 0u; at < field->count; at += 1u)
    {
        mean += painting->values[at] / (double)field->count;
    }
    for (unsigned int at = 0u; at < field->count; at += 1u)
    {
        field->spectrum[at] = (FourierValue){.real = painting->values[at] - mean};
    }
    fourier_plane(&field->down, &field->across, field->spectrum, 0);
    field->mean_amount = 0.0;
    for (unsigned int at = 0u; at < field->count; at += 1u)
    {
        field->mean_amount += again_amount(field->spectrum[at]) / (double)field->count;
    }
    return 1;
}

// The correlation of the picture with the field that the work turns back into
static double again_agreement(const Painting *painting, AgainField *field)
{
    fourier_plane(&field->down, &field->across, field->work, 1);
    for (unsigned int at = 0u; at < field->count; at += 1u)
    {
        field->back[at] = field->work[at].real;
    }
    return painting_correlation(painting->values, field->back, field->count);
}

static double again_frequency(unsigned int at, unsigned int side)
{
    // the upper half of a side has the frequencies below zero
    return (at >= ((side + 1u) / 2u)) ? ((double)at - (double)side) : (double)at;
}

// normal noise with the exponent of the picture alone
static double again_from_exponent(const Painting *painting, AgainField *field, double exponent, Pcg64 *draw)
{
    for (unsigned int at = 0u; at < field->count; at += 1u)
    {
        field->work[at] = (FourierValue){.real = pcg64_normal(draw)};
    }
    fourier_plane(&field->down, &field->across, field->work, 0);
    for (unsigned int at = 0u; at < field->count; at += 1u)
    {
        const double low = again_frequency(at / PAINTING_WIDTH, painting->rows);
        const double wide = again_frequency(at % PAINTING_WIDTH, PAINTING_WIDTH);
        const double radius = (at == 0u) ? 1.0 : arith_root((low * low) + (wide * wide));
        const double share = arith_pow(radius, -exponent / 2.0);
        field->work[at].real *= share;
        field->work[at].imaginary *= share;
    }
    return again_agreement(painting, field);
}

static double again_from_amounts(const Painting *painting, AgainField *field, Pcg64 *draw)
{
    for (unsigned int at = 0u; at < field->count; at += 1u)
    {
        const double amount = again_amount(field->spectrum[at]);
        const double angle = -AGAIN_PI + ((2.0 * AGAIN_PI) * pcg64_unit(draw));
        field->work[at] = (FourierValue){.real = amount * arith_cos(angle), .imaginary = amount * arith_sin(angle)};
    }
    return again_agreement(painting, field);
}

// The angles alone, or rounded to `steps` steps of the circle where that is not 0. Each has its own amount where
// `amounts` is 1, and the mean amount where it is 0
static double again_from_positions(const Painting *painting, AgainField *field, unsigned int steps, int amounts)
{
    for (unsigned int at = 0u; at < field->count; at += 1u)
    {
        const FourierValue value = field->spectrum[at];
        const double angle = arith_atan2(value.imaginary, value.real);
        const double turn = 2.0 * AGAIN_PI;
        const double rounded =
            (steps == 0u) ? angle : (arith_round_even((angle / turn) * (double)steps) * (turn / (double)steps));
        const double amount = amounts ? again_amount(value) : field->mean_amount;
        field->work[at] = (FourierValue){.real = amount * arith_cos(rounded), .imaginary = amount * arith_sin(rounded)};
    }
    return again_agreement(painting, field);
}

static int again_parts_put(VerbaLinea *line, const char *name, const Painting *painting, Pcg64 *draw, int *measured)
{
    AgainField field;
    double exponent = 0.0;
    const SpectralAnswer answer =
        spectral_exponent_plane(painting->values, painting->rows, PAINTING_WIDTH, AGAIN_PLACE, &exponent);
    if (answer != SPECTRAL_MADE)
    {
        return answer == SPECTRAL_NONE;
    }
    if (!again_made(painting, &field))
    {
        return 0;
    }
    mmgr_line_put(line, "  ");
    mmgr_line_put_columns(line, name, 17u);
    painting_number_put(line, exponent, 3u, 10u);
    painting_number_put(line, again_from_exponent(painting, &field, exponent, draw), 3u, 13u);
    painting_number_put(line, again_from_amounts(painting, &field, draw), 3u, 13u);
    painting_number_put(line, again_from_positions(painting, &field, 0u, 0), 3u, 13u);
    mmgr_line_put(line, "1 against ");
    mmgr_line_decimal(line, field.count, 1u);
    mmgr_line_ch(line, '\n');
    *measured = 1;
    again_released(&field);
    return 1;
}

static int again_steps_put(VerbaLinea *line, const char *name, const Painting *painting, int amounts)
{
    AgainField field;
    if (!again_made(painting, &field))
    {
        return 0;
    }
    mmgr_line_put(line, "  ");
    mmgr_line_put_columns(line, name, 17u);
    for (unsigned int at = 0u; at < AGAIN_BITS; at += 1u)
    {
        mmgr_line_put(line, (at != 0u) ? "  " : "");
        painting_right_put(line, again_from_positions(painting, &field, 1u << s_bits[at], amounts), 3u, 9u);
    }
    mmgr_line_ch(line, '\n');
    again_released(&field);
    return 1;
}

// one table of angles in a few steps, for each picture of the first table
static int again_table_put(VerbaLinea *line, const char *title, const int *measured, int amounts)
{
    int ok = 1;
    mmgr_line_put(line, title);
    mmgr_line_put(line, "  picture              1 bit      2 bit      3 bit      4 bit      6 bit\n");
    for (unsigned int at = 0u; ok && (at < PAINTING_COUNT); at += 1u)
    {
        Painting painting;
        if (measured[at])
        {
            ok = (painting_read(g_paintings[at], 0u, &painting) == PAINTING_READ) &&
                 again_steps_put(line, g_paintings[at], &painting, amounts);
            painting_released(&painting);
        }
    }
    return ok;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    int measured[PAINTING_COUNT] = {0};
    Pcg64 draw;
    int ok = 1;
    pcg64_seeded(&draw, AGAIN_SEED);
    mmgr_line_put(line, "  picture          exponent  one number   amounts only positions only numbers retained\n");
    for (unsigned int at = 0u; ok && (at < PAINTING_COUNT); at += 1u)
    {
        Painting painting;
        const PaintingAnswer answer = painting_read(g_paintings[at], 0u, &painting);
        ok = (answer != PAINTING_NO_ROOM) && ((answer != PAINTING_READ) || (painting.rows < PAINTING_ROWS_LEAST) ||
                                              again_parts_put(line, g_paintings[at], &painting, &draw, &measured[at]));
        painting_released(&painting);
    }
    mmgr_line_put(line, "\n  One number and every amount both rebuild the roughness and none of the picture.\n"
                        "  Positions carry it, and the question left is at what precision.\n\n");
    ok = ok && again_table_put(line, "  positions rounded to a few steps around the circle, amounts retained flat\n",
                               measured, 0);
    ok = ok && again_table_put(line, "\n  positions rounded the same way, with every amount retained\n", measured, 1);
    if (!ok)
    {
        mmgr_line_put(line, "  the pool has no room for a painting\n");
    }
    return ok ? 0 : 1;
}

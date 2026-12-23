// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// noise_catalog.h: the catalog of noise categories, the set N*, an instrument. Each row names one category of noise. It
// gives the law of a draw, its support, its memory, the sums that read it, its strip and the shape of its term. The
// rows and their order are those of theory/noise_catalog/NoiseCatalog/Catalog.lean. A check holds the C table to the
// Lean.
//
// A term takes one of four shapes. A page holds one value at each pixel, the same in each frame. A depth holds one
// value at each index of one axis, in each frame. A coordinate holds a list of points, each a place and a value. A
// scalar holds one value in each frame. A drawn category has no term, and its draws are the floor.
//
// The strip takes a term out of a set in the 16-bit lane, and the restore puts it back. Shapes.lean proves the rebuild
// for each list of terms, and Strip.lean proves it in the lane. The sieve offers the categories one at a time. It keeps
// a term only where the bytes fall below the count that it holds, and so it never ends above its start.
//
// The scale strips, the step and the ranks, map the samples onto a smaller alphabet and back. Scales.lean proves each
// map a bijection on the samples that it takes, and it proves that the strips of two points apart commute
#ifndef NOISE_CATALOG_H
#define NOISE_CATALOG_H
#include "embed_compiler_directives.h"

EMBED_BEGIN_DECLS

// the laws of a draw, in the order of Catalog.lean
#define NOISE_LAW_COUNT 0u
#define NOISE_LAW_ADDITIVE 1u
#define NOISE_LAW_UNIFORM 2u
#define NOISE_LAW_FIXED 3u
#define NOISE_LAW_SCALE 4u
#define NOISE_LAW_LEVELS 5u
#define NOISE_LAW_SPARSE 6u
#define NOISE_LAW_EXPONENTIAL 7u
#define NOISE_LAW_MAGNITUDE 8u
#define NOISE_LAW_PERIODIC 9u
#define NOISE_LAW_ECHO 10u
#define NOISE_LAW_OPEN 11u
#define NOISE_LAWS 12u

// the samples that one draw reaches
#define NOISE_SUPPORT_VOXEL 0u
#define NOISE_SUPPORT_ROW 1u
#define NOISE_SUPPORT_COLUMN 2u
#define NOISE_SUPPORT_PLANE 3u
#define NOISE_SUPPORT_VOLUME 4u
#define NOISE_SUPPORT_NEIGHBORS 5u
#define NOISE_SUPPORT_EVENTS 6u
#define NOISE_SUPPORTS 7u

// how a draw at one frame ties to a draw at another
#define NOISE_MEMORY_WHITE 0u
#define NOISE_MEMORY_FIXED 1u
#define NOISE_MEMORY_POWER_LAW 2u
#define NOISE_MEMORY_DWELL 3u
#define NOISE_MEMORY_PHASE 4u
#define NOISE_MEMORY_DECAY 5u
#define NOISE_MEMORIES 6u

// the exact sums that measure a category
#define NOISE_READING_TRANSFER_SLOPE 0u
#define NOISE_READING_TRANSFER_INTERCEPT 1u
#define NOISE_READING_STRUCTURE_FUNCTION 2u
#define NOISE_READING_LINE_SUMS 3u
#define NOISE_READING_NEIGHBOR_PRODUCTS 4u
#define NOISE_READING_PIXEL_HALVES 5u
#define NOISE_READING_VALUE_CENSUS 6u
#define NOISE_READING_CLIP_CENSUS 7u
#define NOISE_READING_CUMULANTS 8u
#define NOISE_READING_DWELL_COUNTS 9u
#define NOISE_READING_LAPLACIAN 10u
#define NOISE_READING_PHASE_SUMS 11u
#define NOISE_READING_MOMENT_RATIO 12u
#define NOISE_READING_ECHO_SUMS 13u
#define NOISE_READING_CALIBRATION 14u
#define NOISE_READING_NONE 15u
#define NOISE_READINGS 16u

// how the strip takes a category out of a frame
#define NOISE_STRIP_ADDITIVE 0u
#define NOISE_STRIP_SCALE 1u
#define NOISE_STRIP_SPARSE 2u
#define NOISE_STRIP_DRAWN 3u
#define NOISE_STRIPS 4u

// the shape of a term
#define NOISE_SHAPE_PAGE 0u
#define NOISE_SHAPE_DEPTH 1u
#define NOISE_SHAPE_COORDINATE 2u
#define NOISE_SHAPE_SCALAR 3u
#define NOISE_SHAPE_NONE 4u
#define NOISE_SHAPES 5u

// the axis of a depth
#define NOISE_AXIS_FRAME 0u
#define NOISE_AXIS_ROW 1u
#define NOISE_AXIS_COLUMN 2u
#define NOISE_AXES 3u

// the count of the catalog's rows, which Catalog.lean's `count` proves
#define NOISE_CATALOG_COUNT 45u

// One row of the catalog. `row` is the row of the noise vector integration table, or 0 for a row beyond it
typedef struct
{
    unsigned char row;
    unsigned char law;
    unsigned char support;
    unsigned char memory;
    unsigned char reading;
    unsigned char strip;
    unsigned char shape;
    const char *name;
} NoiseCategory;

// the catalog, the set N*, with Ω last
extern const NoiseCategory noise_catalog[NOISE_CATALOG_COUNT];

// The names that Catalog.lean gives each value of a column, for the check against the Lean. `column` is 0 for the law,
// then the support, the memory, the reading, the strip and the shape. A value past its column has no name: NULL
const char *noise_catalog_value_name(unsigned int column, unsigned int value);

// A set in the 16-bit lane: frame, then row, then column. The caller owns the samples
typedef struct
{
    unsigned short *samples;
    unsigned int frames;
    unsigned int rows;
    unsigned int columns;
} NoiseField;

// one point of a coordinate term: its place, and its value in the lane
typedef struct
{
    unsigned int frame;
    unsigned int row;
    unsigned int column;
    unsigned short value;
} NoisePoint;

// A term, in the lane. A page holds rows times columns values. A depth holds frames times the length of its axis, frame
// first. Along the frame axis a depth holds one value in each frame, as a scalar does. A scalar holds one value in each
// frame. A coordinate holds its points, and two points at one place add.
//
// `parts` splits a term into equal parts, and 0 and 1 both leave it whole. A page of parts holds one page for each run
// of frames / parts frames, page after page. It takes the reads of one integration as such a run. A row depth of parts
// holds, for each row, a value for each run of columns / parts columns: the outputs of a detector. A strip refuses a
// count that does not divide its axis, and it refuses parts on any other term
typedef struct
{
    unsigned int shape;
    unsigned int axis;
    unsigned int parts;
    const unsigned short *values;
    const NoisePoint *points;
    unsigned long long point_count;
} NoiseTerm;

// The term taken out of each sample of the field, modulo 65,536. 1, or 0 where the term has no shape, holds no values
// or names a point off the field. At 0 the field keeps its samples
int noise_term_stripped(NoiseField *field, const NoiseTerm *term);
// the term added back to each sample of the field, modulo 65,536, with the refusals of the strip
int noise_term_restored(NoiseField *field, const NoiseTerm *term);

// The least sample less the term, over the whole field, as exact integers with no wrap. A caller that lowers the term
// by that much leaves a rest whose least sample is 0. The rest then wraps at 0 nowhere. 1, or 0 for a coordinate or a
// term that the strip refuses
int noise_term_lowest(const NoiseField *field, const NoiseTerm *term, long long *lowest);

// The sieve. `held` is the byte count of the set as it stands. `kept` is the caller's array, with room for one entry
// for each offer. It gets the place of each kept offer among the offers
typedef struct
{
    unsigned long long held;
    unsigned int *kept;
    unsigned int kept_count;
    unsigned int offered;
} NoiseSieve;

// One offer: the byte count with one more term taken out. 1 where the offer falls below `held`, which it then becomes
int noise_sieve_offered(NoiseSieve *sieve, unsigned long long offer);

// The readers. Each term departs from `level`, the rounded mean of every sample of the field. The term plus the level
// is then a rounded mean of samples, never below 0, and a coder can price that form with no wrap at 0. A rounded mean
// of n samples with the sum s is (s + n / 2) / n, in exact integers

// the rounded mean of every sample of the field, or 0 for an empty field
unsigned short noise_field_level(const NoiseField *field);

// The page: each pixel's rounded mean over the frames, less `level`, into `page` of rows times columns values. Its sums
// take a temporary cell of the owner at `place`. 1, or 0 for an empty field or where the pool cannot meet the cell
int noise_page_read(const NoiseField *field, unsigned short level, unsigned short *page, unsigned int place);

// The depth along `axis`: in each frame, the rounded mean of each line across the axis, less `level`. `values` holds
// frames times the length of the axis. Along the frame axis it holds one value in each frame, the frame's rounded mean,
// which is also the scalar's term. The column axis takes a temporary cell of the owner at `place`, and the others take
// none. 1, or 0 for an empty field, an axis past the three or a pool that cannot meet the cell
int noise_depth_read(const NoiseField *field, unsigned int axis, unsigned short level, unsigned short *values,
                     unsigned int place);

// The pages of the parts: noise_page_read over each run of frames / parts frames, into `pages` of parts times rows
// times columns values. 1, or 0 for an empty field, a count of 0 or one that does not divide the frames, or where the
// pool cannot meet the cell
int noise_pages_read(const NoiseField *field, unsigned int parts, unsigned short *pages, unsigned int place);

// The lower median of each run of columns / parts columns in each row: the least value that half of the run lies at or
// below. No other value gives the run a smaller sum of distances (Groups.lean's `median_least`). `values` holds
// frames times rows times parts values: frame, then row, then part. 1, or 0 for an empty field, a count of 0 or one
// that does not divide the columns
int noise_row_medians_read(const NoiseField *field, unsigned int parts, unsigned short *values);

// The scale strips. A strip of scale maps the lane's alphabet onto itself by a bijection (C21), and its term is the
// map. The step is the least map: each sample less the least sample, over the greatest common divisor of those
// differences. The ranks are the most: each value present maps to its place among the values present.

// The sites of a color mosaic. A sensor of a mosaic repeats a square of colors over each frame, `side` by `side`. A
// site holds the samples of one color: the samples whose row and column leave the same remainders by the side. A
// Bayer mosaic has the side 2 and four sites. The side 1 makes one site of the whole field. Each site of a camera
// raw holds a census of its own (the ledger, "The 40 camera raws against the general coders")
#define NOISE_MOSAIC_SIDE_MOST 2u
#define NOISE_MOSAIC_SITES_MOST 4u
// the room of one site's values in a table of the ranks
#define NOISE_SITE_VALUES 65536u

// The least sample of the field goes in `least`. At each site, the step is the greatest common divisor of each of its
// samples less that least. `steps` takes them, with room for side times side. A site of one value has the step 1. 1,
// or 0 for an empty field or a side of 0 or past NOISE_MOSAIC_SIDE_MOST
int noise_step_read(const NoiseField *field, unsigned int side, unsigned short *least, unsigned short *steps);
// Each sample as (sample - least) / step. 1, or 0 for a step of 0 or a sample off the grid of the step. The refusal
// checks every sample first, and the field then keeps its samples
int noise_step_stripped(NoiseField *field, unsigned short least, unsigned short step);
// each sample as least + step times sample, the restore of the strip
int noise_step_restored(NoiseField *field, unsigned short least, unsigned short step);

// The step with its remainders, for a step that most samples keep and a few leave. Each sample less `least` splits
// into its quotient by the step and its remainder. The field keeps the quotient, and `remainders` takes the remainder.
// A sample off the grid keeps its offset in its remainder. 1, or 0 for a step of 0 or a sample below the least. The
// refusal checks every sample first, and the field then keeps its samples
int noise_remainders_stripped(NoiseField *field, unsigned short least, unsigned short step, unsigned short *remainders);
// each sample as least + step times sample + its remainder, the restore of the strip. 1, or 0 for a step of 0 or a
// remainder not below the step. The field then keeps its samples
int noise_remainders_restored(NoiseField *field, unsigned short least, unsigned short step,
                              const unsigned short *remainders);

// The values present at each site, in their order, into `values`: site s from values + s * NOISE_SITE_VALUES. The
// count of each site goes in `counts`, with room for side times side. 1, or 0 for an empty field, a side of 0 or past
// NOISE_MOSAIC_SIDE_MOST, or where the pool cannot meet the temporary cell of the owner at `place`
int noise_ranks_read(const NoiseField *field, unsigned int side, unsigned short *values, unsigned int *counts,
                     unsigned int place);
// Each sample as its rank among the values of its site. 1, or 0 for a side that the read refuses. 0 too where a sample
// is not among its site's values, or where the pool cannot meet the temporary cell of the owner at `place`. The field
// then keeps its samples
int noise_ranks_stripped(NoiseField *field, unsigned int side, const unsigned short *values, const unsigned int *counts,
                         unsigned int place);
// each sample, a rank, as the value at that rank at its site. 1, or 0 for a side as the read refuses it or where a rank
// passes its site's count. The field then keeps its samples
int noise_ranks_restored(NoiseField *field, unsigned int side, const unsigned short *values,
                         const unsigned int *counts);

// The ranks in bands of rows. The row r of a field of `rows` lies in the band r * bands / rows. Each band ranks its
// samples in a table of its own. The tables, the counts and the refusals are those of the ranks at each site, with a
// band in place of a site. A count of 0, past NOISE_RANK_BANDS_MOST or past the rows has no bands
#define NOISE_RANK_BANDS_MOST 64u
int noise_band_ranks_read(const NoiseField *field, unsigned int bands, unsigned short *values, unsigned int *counts,
                          unsigned int place);
int noise_band_ranks_stripped(NoiseField *field, unsigned int bands, const unsigned short *values,
                              const unsigned int *counts, unsigned int place);
int noise_band_ranks_restored(NoiseField *field, unsigned int bands, const unsigned short *values,
                              const unsigned int *counts);

// The coordinate readers. A point's value is its sample less its nearer neighbor in the row, the one neighbor at an
// end. The strip then leaves that neighbor's value at the point. The prediction reads the field before any strip,
// and the points thus restore in any order.

// The clipped samples: each sample at 0 or at `top`, the greatest value of the element. Up to `room` points go into
// `points` in raster order. The count of the clipped samples goes in `*count`, past `room` where they do not fit. 1,
// or 0 for an empty field
int noise_clips_read(const NoiseField *field, unsigned short top, NoisePoint *points, unsigned long long room,
                     unsigned long long *count);

// The impulses: each sample whose departure from its nearer row neighbor passes Tukey's far-out fence. The
// fence is Q3 + 3 (Q3 - Q1) over the magnitudes of every departure of the field, its quartiles exact. Up to `room`
// points go into `points`, the count into `*count` as for the clips. The census of the magnitudes takes a temporary
// cell of the owner at `place`. 1, or 0 for an empty field or a pool that cannot meet the cell
int noise_impulses_read(const NoiseField *field, NoisePoint *points, unsigned long long room, unsigned long long *count,
                        unsigned int place);

EMBED_END_DECLS

#endif

// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// What the noise_detector_*.cu pieces share: its includes, types and the functions one piece calls in another
#ifndef NOISE_DETECTOR_INTERNAL_H
#define NOISE_DETECTOR_INTERNAL_H

#include "file_defs/qry/writer/qry_member.h"
#include "platform/platform.h"
#include "noise_detector.h"
#include "noise_detector_static.h"

#include "base/exact_types/integers/exact_integer.h"
#include "compute/tessera/tessera_job.h"

// the status of a call of the platform: 0 for success, and 1 for a refusal
#define NOISE_DETECTOR_STATUS_CHECK(call_, evacaddr_, error_)                                                          \
    engine_status_check((int)(call_), ENGINE_MODULE_NOISE_DETECTOR, (unsigned int)__LINE__, (const void *)(evacaddr_), \
                        (error_))

#define NOISE_DETECTOR_CHECK(condition_, evacaddr_, error_, type_)                                                     \
    engine_error_check((condition_), (type_), ENGINE_MODULE_NOISE_DETECTOR, (unsigned int)__LINE__,                    \
                       (const void *)(evacaddr_), (error_))

#define NOISE_DETECTOR_IO(condition_, evacaddr_, error_)                                                               \
    engine_io_check((condition_), ENGINE_MODULE_NOISE_DETECTOR, (unsigned int)__LINE__, (const void *)(evacaddr_),     \
                    (error_))

// the owner that the cells of the noise detector in the pool of the device count to
#define NOISE_DETECTOR_THREADS 256u

#define NOISE_FLICKER_CELLS (NOISE_FLICKER_LAGS * NOISE_LEVEL_BINS * NOISE_FLICKER_SUMS)

static_assert((NOISE_FLICKER_CELLS * EMBED_SIZEOF(unsigned long long)) <= 49152u,
              "noise_detector: the flicker sums fit one block's shared memory");

// the widest squared difference less its neighbor's: each frame difference lies in [-65535, 65535]
#define NOISE_WIDEST_SQUARE (131070ULL * 131070ULL)

// The voxels of a frame of `extent`, or 0 where an axis is 0 or the count passes a word. Each pass refuses a volume
// with no voxel, and thus one that no word counts
static inline unsigned long long noise_frame_voxels(const unsigned long long extent[4])
{
    unsigned long long voxels = 1ULL;
    for (unsigned int axis = 1u; axis < 4u; axis += 1u)
    {
        const int fits = (extent[axis] != 0ULL) && (voxels <= (~0ULL / extent[axis]));
        voxels = (fits != 0) ? (voxels * extent[axis]) : 0ULL;
    }
    return voxels;
}

// the first level bin that a reading of the settings pools, and the bin past its last
EMBED_HOST_DEVICE static inline unsigned int noise_first_bin(const NoiseSettings *settings)
{
    return settings->level_least / NOISE_LEVEL_GRAIN;
}

EMBED_HOST_DEVICE static inline unsigned int noise_past_bin(const NoiseSettings *settings)
{
    return settings->level_past / NOISE_LEVEL_GRAIN;
}

// the levels that a reading pools, as text. A set of no settings is an error of its call, and gets no text
static inline void noise_levels_put(VerbaLinea *line, const NoiseSettings *settings)
{
    if (settings != EMBED_NULL)
    {
        mmgr_line_put(line, "means ");
        mmgr_line_decimal(line, settings->level_least, 1u);
        mmgr_line_put(line, " to ");
        mmgr_line_decimal(line, settings->level_past - 1u, 1u);
    }
}

// the share of the static voxels, as text
static inline void noise_share_put(VerbaLinea *line, const NoiseSettings *settings)
{
    if (settings != EMBED_NULL)
    {
        mmgr_line_put(line, "the dimmest 1 / ");
        mmgr_line_decimal(line, settings->static_share, 1u);
        mmgr_line_put(line, " by mean of those that change");
    }
}

long noise_flicker_sample(const unsigned short *volume, const unsigned long long extent[4],
                          unsigned long long sums[NOISE_FLICKER_CELLS], unsigned int place, EngineError *error);

// The lanes of a sample crossed into a temporary cell of the pool of the device. An empty cell of `sum_bytes` bytes
// holds its sums, every byte 0. Both cells go in the list `cells`, which the caller gives back before it returns.
// 1, or 0 with the error set where the pool cannot meet the bytes or the crossing errors
int noise_lanes_crossed(TesseraJobCells *cells, const unsigned short *volume, unsigned long long lane_bytes,
                        unsigned long long sum_bytes, unsigned short **lanes, unsigned long long **sums,
                        EngineError *error);

void noise_exact_word(OriorExactInteger *value, unsigned long long word);

int noise_per_mille(unsigned long long squares, unsigned long long pairs, unsigned long long first_squares,
                    unsigned long long first_pairs, unsigned long long *per_mille);

void noise_flicker_pooled(const unsigned long long sums[NOISE_FLICKER_CELLS], const NoiseSettings *settings,
                          unsigned long long pooled[NOISE_FLICKER_LAGS][NOISE_FLICKER_SUMS]);

static_assert(ORIOR_EXACT_LIMBS >= 8u, "noise_detector: a 128 bit sum times 1000 fits the exact integer");

typedef struct
{
    unsigned long long low;
    unsigned long long high;
} NoiseWide;

void noise_wide_add(NoiseWide *sum, unsigned long long low, unsigned long long high);

void noise_wide_add_square(NoiseWide *sum, unsigned long long magnitude);

typedef struct
{
    unsigned long long lines;
    unsigned long long members;
    unsigned long long member_squares;
    NoiseWide line_squares;
} NoiseLineCell;

#define NOISE_LINE_CELLS (NOISE_LINE_TYPES * NOISE_LEVEL_BINS)

// The z plane of one frame pair. It has its frame differences summed, and their squares summed. It has the squares of
// its row sums (along x) and of its column sums (along y), each summed. It has its values summed, which is its level.
// Then it has the count of its static voxels, their frame differences summed and squared, and their values summed,
// which is their level
typedef struct
{
    long long summed;
    unsigned long long squared;
    unsigned long long row_squares;
    unsigned long long column_squares;
    unsigned long long level;
    unsigned long long static_members;
    long long static_summed;
    unsigned long long static_squared;
    unsigned long long static_level;
} NoisePlane;

// The planes of a sample, pooled as the two-way layout that each plane is, rows by columns
// (noise_vector_integration_table.md, rows 8 to 10). A plane has N voxels, H rows and W columns. Its sum is P, its
// squares summed are Q, and its row and column sums, squared and summed, are A and B. Each plane adds `N Q - P^2` to
// spread, `H A - P^2` to rows, `W B - P^2` to columns, and `P^2` to plane_squares. Independent noise that sums to sums
// over a plane gives `spread - rows - columns` its expectation, `(H - 1)(W - 1)` sums. That is true whatever the rows,
// the columns and the plane share.
typedef struct
{
    unsigned long long planes;
    unsigned long long height;
    unsigned long long width;
    OriorExactInteger spread;
    OriorExactInteger rows;
    OriorExactInteger columns;
    OriorExactInteger plane_squares;
} NoisePlanePool;

// The static voxels of a sample as an unbalanced layout, each line with only its static members. Take a line of n of
// them, with frame differences summed to R and squared to S. Then `E[R^2 - S] = (n^2 - n)(var_row + var_plane)` along
// a row, and `(n^2 - n)(var_column + var_plane)` along a column. The static sum P of a plane over N members, squared to
// Q, gives `E[P^2 - Q] = K_row var_row + K_column var_column + (N^2 - N) var_plane`. K sums `n^2 - n` over its rows or
// columns.
//
// Pooled here are the ceiling (the highest voxel mean kept), and the members M and their squares T. Then the `n^2 - n`
// of each type summed, and its squared sums summed.
typedef struct
{
    unsigned long long ceiling;
    unsigned long long members;
    unsigned long long squares;
    unsigned long long row_pairs;
    unsigned long long column_pairs;
    unsigned long long plane_pairs;
    NoiseWide row_squares;
    NoiseWide column_squares;
    NoiseWide plane_squares;
} NoiseStaticPool;

long noise_lines_sample(const unsigned short *volume, const unsigned long long extent[4], const NoiseSettings *settings,
                        NoiseLineCell cells[NOISE_LINE_CELLS], NoisePlanePool *pool, NoiseStaticPool *still,
                        PlatformText *plane_table, const char *name, unsigned int place, EngineError *error);

void noise_exact_wide(OriorExactInteger *value, const NoiseWide *wide);

// The pooled planes as three ratios against the independent part s, the variance of the frame difference of one voxel
// that nothing shares. They are rows `1 + W var_row / s`, columns `1 + H var_col / s` and the plane
// `1 + N var_plane / s`, per mille, each 1000 where nothing shares. Then comes s itself in lane units squared, rounded
// toward zero. With `D = spread - rows - columns`, the row ratio is `rows (W - 1) / D`, and the column ratio is
// `columns (H - 1) / D`. The plane ratio is
// `(plane_squares (H - 1)(W - 1) - rows (W - 1) - columns (H - 1) + 2 D) / D`.
#define NOISE_TWO_WAY_READINGS 4u

static_assert(
    NOISE_TWO_WAY_READINGS == NOISE_STATIC_ROWS,
    "noise_detector: the two-way measurements come first in a volume's measurements, the static ones after them");

void noise_planes_readings(const NoisePlanePool *pool, long long readings[NOISE_TWO_WAY_READINGS],
                           int valid[NOISE_TWO_WAY_READINGS]);

// the static layout's measurements: rows, columns, the plane, and the independent part
#define NOISE_STATIC_READINGS 4u

static_assert((NOISE_TWO_WAY_READINGS + NOISE_STATIC_READINGS) == NOISE_PLANE_READINGS,
              "noise_detector: a volume's line measurements are the two-way ones, then the static ones");

void noise_static_readings(const NoiseStaticPool *still, long long readings[NOISE_STATIC_READINGS],
                           int valid[NOISE_STATIC_READINGS]);

#define NOISE_NEIGHBORS_CELLS (NOISE_NEIGHBOR_RADII * NOISE_LEVEL_BINS * NOISE_NEIGHBORS_SUMS)

static_assert((NOISE_NEIGHBORS_CELLS * EMBED_SIZEOF(unsigned long long)) <= 49152u,
              "noise_detector: the neighbor sums fit one block's shared memory");

static_assert(NOISE_NEIGHBOR_RADII == (NOISE_DETECTOR_AXES + 5u),
              "noise_detector: the radii are one voxel along each axis, then 2 to 32 planes along z");

// the summary's level bins: means 24, 40, 72, 104 and 200, where compression_table.md reads its correlations
#define NOISE_NEIGHBORS_DISPLAYED 5u

long noise_neighbors_sample(const unsigned short *volume, const unsigned long long extent[4],
                            unsigned long long sums[NOISE_NEIGHBORS_CELLS], unsigned int place, EngineError *error);

int noise_neighbors_per_mille(const unsigned long long cell[NOISE_NEIGHBORS_SUMS], long long *per_mille);

#define NOISE_SPIKE_CELLS (NOISE_LEVEL_BINS * NOISE_SPIKE_SUMS)

// the program counts values below this in the shared memory of the block first. The rest go to the counts of the
// sample directly
#define NOISE_SHARED_VALUES 8192u

static_assert(((NOISE_SPIKE_CELLS * EMBED_SIZEOF(unsigned long long)) +
               (NOISE_SHARED_VALUES * EMBED_SIZEOF(unsigned int))) <= 49152u,
              "noise_detector: the spike sums and the shared value counts fit one block's shared memory");

static_assert((NOISE_SPIKE_LEAST << (NOISE_SPIKE_THRESHOLDS - 1u)) == 128u,
              "noise_detector: the spike thresholds are 16, 32, 64 and 128, as the spike table's header names them");

// the clip pass writes three tables
#define NOISE_TABLE_CLIPS 0u

#define NOISE_TABLE_VALUES 1u

#define NOISE_TABLE_SPIKES 2u

#define NOISE_CLIPS_TABLES 3u

typedef struct
{
    unsigned long long counts[NOISE_CLIPS_COUNTS];
    unsigned int box[NOISE_CLIPS_BOX];
    unsigned long long values[NOISE_VALUES];
    unsigned long long constant_values[NOISE_VALUES];
    unsigned long long spikes[NOISE_SPIKE_CELLS];
} NoiseClips;

long noise_clips_sample(const unsigned short *volume, const unsigned long long extent[4], NoiseClips *clips,
                        unsigned int place, EngineError *error);

void noise_spikes_pooled(const NoiseClips *clips, const NoiseSettings *settings,
                         unsigned long long pooled[NOISE_SPIKE_SUMS]);

void noise_clips_summary(const char *name, const NoiseSettings *settings, const NoiseClips *clips);

int noise_clips_rows(PlatformText *tables, const char *name, const NoiseClips *clips);

// The bytes that a table of the noise detector holds at max. A table grows over each sample of a set, thus it is a
// text of the movable tier. It goes whole to the run's writer at its end (noise_table_closed)
#define NOISE_TABLE_BYTES (1ULL << 30u)

// the table `table` begun empty, before its first row, its cell counted to the owner at `place`
static inline void noise_table_begun(PlatformText *table, unsigned int place)
{
    platform_text_begun(table, NOISE_TABLE_BYTES, place, PLATFORM_TIER_MOVABLE);
}

// the line that the rows of the table go through
static inline VerbaLinea *noise_table_line(PlatformText *table)
{
    return &table->line;
}

// the bytes that the table holds, the mark of a row before its write
static inline unsigned long long noise_table_mark(const PlatformText *table)
{
    return platform_text_size(table);
}

// the bytes that went into the table after `mark`: above 0 where the row went
static inline long long noise_table_written_since(const PlatformText *table, unsigned long long mark)
{
    // a table holds at max NOISE_TABLE_BYTES, which a long long counts
    return (long long)(platform_text_size(table) - mark);
}

// the path <set>/<file> into `path`, and the table begun with its header: 1, or 0 where the path does not fit
int noise_table_open(const char *set, const char *file, const char *header, char path[ENGINE_PATH_CAPACITY],
                     PlatformText *table, unsigned int place, EngineError *error);

// The table written as the file at `path` through the run's writer (qry_member_written), where `whole` is 1 and the
// line took each row. The text goes back in each case. The result is 1 where the file went, else 0
int noise_table_closed(PlatformText *table, const char *path, int whole, EngineError *error);

// The moment pass reads the frames of each voxel in blocks of this many, each block about its own mean rounded. A
// level that moves over the frames then adds to a block only what it moves within one. The static level of the set
// moves at max about one lane unit for each frame. That adds about 2 lane units squared to the variance of a block,
// under 2% of that of the shot there, and nothing to its third cumulant.
#define NOISE_MOMENT_BLOCK 5ULL

// the values of a block stay within this many lane units of its rounded mean. Else the program leaves the block out,
// and counts it
#define NOISE_MOMENT_RANGE 255ULL

#define NOISE_MOMENT_POWERS 4u

#define NOISE_SIGNED_TOP 0x7FFFFFFFFFFFFFFFULL

// One level bin of the moment pass, over its blocks. It has their count, their values summed, and these sums: S1,
// `S1^2`, `S1^3`, `S1^4`, S2, `S1 S2`, `S1^2 S2`, S3, `S1 S3` and S4. It has `S2^2` summed 128 bits wide. S1 to S4 are
// the values of a block less its rounded mean, raised to the powers 1 to 4 and summed. Take n frames to a block and V
// blocks. Then the k-statistics, each the mean over the blocks of the unbiased estimate of that block, are
//
//     `k2 = (n sumS2 - sumS1^2) / (V n (n - 1))`
//     `k3 = (2 sumS1^3 - 3 n sumS1 S2 + n^2 sumS3) / (V n (n - 1)(n - 2))`
//     `k4 = (n^2 (n + 1) sumS4 - 4 n (n + 1) sumS1 S3 - 3 n (n - 1) sumS2^2 + 12 n sumS1^2 S2 - 6 sumS1^4)`
//          `/ (V n (n - 1)(n - 2)(n - 3))`
typedef struct
{
    unsigned long long blocks;
    unsigned long long values;
    long long s1;
    unsigned long long s1_squared;
    long long s1_cubed;
    unsigned long long s1_fourth;
    unsigned long long s2;
    long long s1_s2;
    unsigned long long s1_squared_s2;
    long long s3;
    long long s1_s3;
    unsigned long long s4;
    NoiseWide s2_squared;
} NoiseMomentCell;

int noise_exact_add_product(OriorExactInteger *sum, const OriorExactInteger *left, const OriorExactInteger *right);

// A signed sum 128 bits wide, stored as its raised and lowered parts
typedef struct
{
    NoiseWide raised;
    NoiseWide lowered;
} NoiseSignedWide;

void noise_signed_wide_add(NoiseSignedWide *sum, unsigned long long place, long long measurement);

int noise_exact_signed_wide(OriorExactInteger *value, const NoiseSignedWide *wide);

// The sums of the ladder over the kept blocks. The place x of a block is the frames of its voxel, summed over the other
// whole blocks of the voxel. Its measurements e2, e3 and e4 are the numerators of its k-statistics. Each `k_j` is `e_j`
// over `n (n - 1)` down to `n - j + 1` (the formulas at NoiseMomentCell, with `V = 1`). By the bounds that
// noise_ladder_sample enforces, x is below `2^32`, every `|e_j|` below `2^46`, and the blocks below `2^31`. The sum of
// `x^2` stays below `2^95`, and every sum of `x e_j` below `2^109`.
typedef struct
{
    unsigned long long blocks;
    NoiseWide along;
    NoiseWide along_square;
    NoiseSignedWide measured[NOISE_LADDER_ORDERS];
    NoiseSignedWide cross[NOISE_LADDER_ORDERS];
} NoiseLadderSums;

// the crosstalk pass's sums along each axis: the pairs, sum d'^2, then each step's raised and lowered products
#define NOISE_CROSSTALK_SUMS (2u + (2u * NOISE_CROSSTALK_STEPS))

#define NOISE_CROSSTALK_CELLS (NOISE_CROSSTALK_AXES * NOISE_CROSSTALK_SUMS)

// the charge pass's sums over one series: sum I over the voxel-frames, then sum d^2 over the frame differences
#define NOISE_CHARGE_SUMS 2u

// The level bins that one block of the structure pass holds in its shared memory, by the mean level of the pair over
// the frames. Settings of more bins are a request error of the pass
#define NOISE_STRUCTURE_BINS 20u

// the words that each lag and bin holds: the pairs, then the sums of M, `M^2`, q, `q^2`, `M q`, y, `M y` and `q y`.
// Each is 128 bits, as its low word then its high word
#define NOISE_STRUCTURE_PAIRS 0u

#define NOISE_STRUCTURE_LEVEL 1u

#define NOISE_STRUCTURE_LEVEL_SQUARE 3u

#define NOISE_STRUCTURE_ALONG 5u

#define NOISE_STRUCTURE_ALONG_SQUARE 7u

#define NOISE_STRUCTURE_LEVEL_ALONG 9u

#define NOISE_STRUCTURE_MEASURED 11u

#define NOISE_STRUCTURE_LEVEL_MEASURED 13u

#define NOISE_STRUCTURE_CROSS 15u

#define NOISE_STRUCTURE_WORDS 17u

// the five centerd sums a bin gives the fit: M against M, q against q, M against q, M against y and q against y
#define NOISE_STRUCTURE_CENTERD 5u

#define NOISE_STRUCTURE_CELLS (NOISE_FLICKER_LAGS * NOISE_STRUCTURE_BINS * NOISE_STRUCTURE_WORDS)

static_assert((NOISE_STRUCTURE_CELLS * EMBED_SIZEOF(unsigned long long)) <= 49152u,
              "noise_detector: the structure sums fit one block's shared memory");

// A 128 bit sum stored at `cell[0]` (its low word) and `cell[1]` (its high word) gains `high 2^64 + low`. The call
// reads the carry of the low word from the value that the atomic add found there. It counts each carry once, whatever
// the order.
#if defined(__CUDACC__)
__device__ static inline void noise_wide_atomic_add(unsigned long long *cell, unsigned long long low,
                                                    unsigned long long high)
{
    const unsigned long long before = atomicAdd(&cell[0], low);
    const unsigned long long carried = high + (((before + low) < before) ? 1ULL : 0ULL);
    if (carried != 0ULL)
    {
        atomicAdd(&cell[1], carried);
    }
}
#endif

void noise_exact_words(OriorExactInteger *value, const unsigned long long *words);

// the halves pass's sums: sum lo and sum hi, then sum lo hi as 128 bits, its low word then its high word
#define NOISE_HALVES_LOWER 0u

#define NOISE_HALVES_UPPER 1u

#define NOISE_HALVES_PRODUCT 2u

#define NOISE_HALVES_SUMS 4u

// a box contains at max 2^31 voxels. A pattern value's sum of at max that many lanes fits a word
#define NOISE_ROOT_VOXELS_MAX (1ULL << 31u)

// a price past 2^61 bits errors. The box's less a residual's and a pattern's is a long long
#define NOISE_ROOT_BITS_MAX (1ULL << 61u)

extern "C" void noise_root_extent(unsigned int term, const unsigned long long box[4], unsigned long long pattern[4]);

#endif

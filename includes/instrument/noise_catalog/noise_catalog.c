// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// noise_catalog.c: the rows of the set N*, in the order of Catalog.lean, and the names that the Lean gives each value.
// The check reads the Lean and this table, and the two must agree row for row
#include "noise_catalog.h"

// the shorter names keep each row of the table on one line, where the eye can hold it against the Lean
#define L_COUNT NOISE_LAW_COUNT
#define L_ADD NOISE_LAW_ADDITIVE
#define L_UNIFORM NOISE_LAW_UNIFORM
#define L_FIXED NOISE_LAW_FIXED
#define L_SCALE NOISE_LAW_SCALE
#define L_LEVELS NOISE_LAW_LEVELS
#define L_SPARSE NOISE_LAW_SPARSE
#define L_EXP NOISE_LAW_EXPONENTIAL
#define L_MAG NOISE_LAW_MAGNITUDE
#define L_PERIODIC NOISE_LAW_PERIODIC
#define L_ECHO NOISE_LAW_ECHO
#define L_OPEN NOISE_LAW_OPEN
#define S_VOXEL NOISE_SUPPORT_VOXEL
#define S_ROW NOISE_SUPPORT_ROW
#define S_COLUMN NOISE_SUPPORT_COLUMN
#define S_PLANE NOISE_SUPPORT_PLANE
#define S_VOLUME NOISE_SUPPORT_VOLUME
#define S_NEAR NOISE_SUPPORT_NEIGHBORS
#define S_EVENTS NOISE_SUPPORT_EVENTS
#define M_WHITE NOISE_MEMORY_WHITE
#define M_FIXED NOISE_MEMORY_FIXED
#define M_POWER NOISE_MEMORY_POWER_LAW
#define M_DWELL NOISE_MEMORY_DWELL
#define M_PHASE NOISE_MEMORY_PHASE
#define M_DECAY NOISE_MEMORY_DECAY
#define R_SLOPE NOISE_READING_TRANSFER_SLOPE
#define R_INTERCEPT NOISE_READING_TRANSFER_INTERCEPT
#define R_STRUCTURE NOISE_READING_STRUCTURE_FUNCTION
#define R_LINES NOISE_READING_LINE_SUMS
#define R_NEAR NOISE_READING_NEIGHBOR_PRODUCTS
#define R_HALVES NOISE_READING_PIXEL_HALVES
#define R_CENSUS NOISE_READING_VALUE_CENSUS
#define R_CLIPS NOISE_READING_CLIP_CENSUS
#define R_CUMULANTS NOISE_READING_CUMULANTS
#define R_DWELL NOISE_READING_DWELL_COUNTS
#define R_LAPLACIAN NOISE_READING_LAPLACIAN
#define R_PHASE NOISE_READING_PHASE_SUMS
#define R_MOMENTS NOISE_READING_MOMENT_RATIO
#define R_ECHO NOISE_READING_ECHO_SUMS
#define R_CALIBRATION NOISE_READING_CALIBRATION
#define R_NONE NOISE_READING_NONE
#define T_ADD NOISE_STRIP_ADDITIVE
#define T_SCALE NOISE_STRIP_SCALE
#define T_SPARSE NOISE_STRIP_SPARSE
#define T_DRAWN NOISE_STRIP_DRAWN
#define H_PAGE NOISE_SHAPE_PAGE
#define H_DEPTH NOISE_SHAPE_DEPTH
#define H_POINTS NOISE_SHAPE_COORDINATE
#define H_SCALAR NOISE_SHAPE_SCALAR
#define H_NONE NOISE_SHAPE_NONE

// clang-format off
static const NoiseCategory s_rows[NOISE_CATALOG_COUNT] = {
    {1u, L_COUNT, S_VOXEL, M_WHITE, R_SLOPE, T_DRAWN, H_NONE, "photon shot"},
    {2u, L_FIXED, S_VOXEL, M_FIXED, R_CALIBRATION, T_ADD, H_PAGE, "dark current level"},
    {3u, L_COUNT, S_VOXEL, M_WHITE, R_CALIBRATION, T_DRAWN, H_NONE, "dark current shot"},
    {4u, L_ADD, S_VOXEL, M_WHITE, R_INTERCEPT, T_DRAWN, H_NONE, "read"},
    {5u, L_ADD, S_VOXEL, M_WHITE, R_INTERCEPT, T_DRAWN, H_NONE, "thermal, Johnson-Nyquist"},
    {6u, L_ADD, S_VOXEL, M_WHITE, R_INTERCEPT, T_DRAWN, H_NONE, "reset, kTC"},
    {7u, L_ADD, S_VOXEL, M_POWER, R_STRUCTURE, T_DRAWN, H_NONE, "1/f flicker"},
    {8u, L_ADD, S_ROW, M_WHITE, R_LINES, T_ADD, H_DEPTH, "row banding"},
    {9u, L_ADD, S_COLUMN, M_WHITE, R_LINES, T_ADD, H_DEPTH, "column banding"},
    {10u, L_SCALE, S_VOLUME, M_POWER, R_LINES, T_SCALE, H_SCALAR, "shared light scale"},
    {11u, L_SPARSE, S_EVENTS, M_WHITE, R_CUMULANTS, T_SPARSE, H_POINTS, "clock-induced charge"},
    {12u, L_SCALE, S_VOXEL, M_WHITE, R_CUMULANTS, T_DRAWN, H_NONE, "multiplicative excess F"},
    {13u, L_COUNT, S_VOXEL, M_WHITE, R_CALIBRATION, T_DRAWN, H_NONE, "partition"},
    {14u, L_SCALE, S_VOLUME, M_FIXED, R_CALIBRATION, T_SCALE, H_SCALAR, "quantum efficiency"},
    {15u, L_SCALE, S_VOLUME, M_FIXED, R_SLOPE, T_SCALE, H_SCALAR, "gain"},
    {16u, L_FIXED, S_NEAR, M_FIXED, R_CALIBRATION, T_SCALE, H_PAGE, "optical crosstalk"},
    {17u, L_ADD, S_NEAR, M_WHITE, R_NEAR, T_DRAWN, H_NONE, "electrical crosstalk"},
    {18u, L_FIXED, S_VOXEL, M_FIXED, R_HALVES, T_ADD, H_PAGE, "fixed pattern, DSNU"},
    {19u, L_SCALE, S_VOXEL, M_FIXED, R_HALVES, T_SCALE, H_PAGE, "PRNU"},
    {20u, L_FIXED, S_VOXEL, M_FIXED, R_HALVES, T_SPARSE, H_POINTS, "hot pixels"},
    {21u, L_FIXED, S_VOXEL, M_FIXED, R_HALVES, T_SPARSE, H_POINTS, "dust"},
    {22u, L_UNIFORM, S_VOXEL, M_WHITE, R_CENSUS, T_DRAWN, H_NONE, "quantization"},
    {23u, L_FIXED, S_VOXEL, M_FIXED, R_CLIPS, T_SPARSE, H_POINTS, "clipping"},
    {24u, L_FIXED, S_VOXEL, M_FIXED, R_CENSUS, T_ADD, H_PAGE, "constant region"},
    {25u, L_ADD, S_PLANE, M_FIXED, R_NEAR, T_ADD, H_PAGE, "dim z correlation"},
    {26u, L_SCALE, S_VOLUME, M_FIXED, R_SLOPE, T_SCALE, H_SCALAR, "bending transfer curve"},
    {27u, L_ADD, S_VOLUME, M_WHITE, R_CENSUS, T_ADD, H_SCALAR, "sample-wide entropy bump"},
    {28u, L_SPARSE, S_EVENTS, M_WHITE, R_NONE, T_SPARSE, H_POINTS, "mitosis or lysis bump"},
    {29u, L_ADD, S_NEAR, M_WHITE, R_NEAR, T_DRAWN, H_NONE, "fluidic covariance"},
    {30u, L_OPEN, S_VOLUME, M_WHITE, R_NONE, T_DRAWN, H_NONE, "\xCE\xA9 row of the table"},
    {0u, L_LEVELS, S_VOXEL, M_DWELL, R_DWELL, T_SPARSE, H_POINTS, "random telegraph noise"},
    {0u, L_SPARSE, S_EVENTS, M_WHITE, R_LAPLACIAN, T_SPARSE, H_POINTS, "impulses, cosmic rays"},
    {0u, L_ADD, S_VOXEL, M_WHITE, R_STRUCTURE, T_DRAWN, H_NONE, "white frequency noise, \xCE\xB1 = 0"},
    {0u, L_ADD, S_VOLUME, M_POWER, R_STRUCTURE, T_ADD, H_DEPTH, "random walk drift, \xCE\xB1 = -2"},
    {0u, L_EXP, S_VOXEL, M_WHITE, R_MOMENTS, T_DRAWN, H_NONE, "speckle"},
    {0u, L_MAG, S_VOXEL, M_WHITE, R_MOMENTS, T_DRAWN, H_NONE, "Rician"},
    {0u, L_PERIODIC, S_VOLUME, M_PHASE, R_PHASE, T_ADD, H_SCALAR, "periodic interference"},
    {0u, L_ADD, S_ROW, M_POWER, R_LINES, T_ADD, H_DEPTH, "output banding, 1/f"},
    {0u, L_ADD, S_ROW, M_POWER, R_LINES, T_ADD, H_DEPTH, "alternating column noise"},
    {0u, L_ADD, S_VOXEL, M_DWELL, R_HALVES, T_ADD, H_PAGE, "reset over an integration"},
    {0u, L_ECHO, S_VOXEL, M_DECAY, R_ECHO, T_ADD, H_SCALAR, "persistence"},
    {0u, L_ECHO, S_COLUMN, M_WHITE, R_ECHO, T_ADD, H_SCALAR, "charge transfer trail"},
    {0u, L_COUNT, S_NEAR, M_WHITE, R_NEAR, T_DRAWN, H_NONE, "brighter-fatter"},
    {0u, L_UNIFORM, S_VOXEL, M_WHITE, R_CENSUS, T_DRAWN, H_NONE, "uneven converter steps, DNL"},
    {0u, L_OPEN, S_VOLUME, M_WHITE, R_NONE, T_DRAWN, H_NONE, "\xCE\xA9, the open term"},
};

const NoiseCategory *noise_catalog_rows(void)
{
    return s_rows;
}
// clang-format on

// The Lean's names of each column's values, in the order of its inductive types. The check prints a row with these
// names, and so it compares text with the Lean's own source
static const char *const noise_catalog_laws[NOISE_LAWS] = {"count",     "additive", "uniform", "fixed",
                                                           "scale",     "levels",   "sparse",  "exponential",
                                                           "magnitude", "periodic", "echo",    "open"};
static const char *const noise_catalog_supports[NOISE_SUPPORTS] = {"voxel",  "row",       "column", "plane",
                                                                   "volume", "neighbors", "events"};
static const char *const noise_catalog_memories[NOISE_MEMORIES] = {"white", "fixed", "powerLaw",
                                                                   "dwell", "phase", "decay"};
static const char *const noise_catalog_readings[NOISE_READINGS] = {
    "transferSlope", "transferIntercept", "structureFunction", "lineSums",    "neighborProducts", "pixelHalves",
    "valueCensus",   "clipCensus",        "cumulants",         "dwellCounts", "laplacian",        "phaseSums",
    "momentRatio",   "echoSums",          "calibration",       "none"};
static const char *const noise_catalog_strips[NOISE_STRIPS] = {"additive", "scale", "sparse", "drawn"};
static const char *const noise_catalog_shapes[NOISE_SHAPES] = {"page", "depth", "coordinate", "scalar", "none"};

const char *noise_catalog_value_name(unsigned int column, unsigned int value)
{
    static const char *const *const columns[6] = {noise_catalog_laws,     noise_catalog_supports,
                                                  noise_catalog_memories, noise_catalog_readings,
                                                  noise_catalog_strips,   noise_catalog_shapes};
    static const unsigned int counts[6] = {NOISE_LAWS,     NOISE_SUPPORTS, NOISE_MEMORIES,
                                           NOISE_READINGS, NOISE_STRIPS,   NOISE_SHAPES};
    if ((column >= 6u) || (value >= counts[column]))
    {
        return (const char *)0;
    }
    return columns[column][value];
}

// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// What the noise_terms_*.cu pieces share: its includes, types and the functions one piece calls in another
#ifndef NOISE_TERMS_INTERNAL_H
#define NOISE_TERMS_INTERNAL_H

#include "sim_camera.h"

#include "../../../../../../includes/compute/instrument/noise_detector/noise_detector.h"

#define TERMS_KEY 0x5445524D53ULL

// 96 frames of 32 x 128 x 128: the structure function's lag 64 leaves 32 pairs a voxel
#define TERMS_FRAMES 96ULL

#define TERMS_DEPTH 32ULL

#define TERMS_HEIGHT 128ULL

#define TERMS_WIDTH 128ULL

// every measurement pools at one level: an offset of 20 and 100 electrons at gain 1, inside the means 40 to 199
#define TERMS_OFFSET 20ULL

#define TERMS_BACKGROUND 100ULL

#define TERMS_READ_SQUARE 4ULL

#define TERMS_PATTERN_RANGE 8ULL

// a value's independent variance: the shot's S g^2 and the read's r^2, 104 lane units squared
#define TERMS_VALUE_SQUARE (TERMS_BACKGROUND + TERMS_READ_SQUARE)

// the shared offsets planted, each of variance 4 a frame
#define TERMS_SHARED_SQUARE 4ULL

// flicker: octaves 0 to 5, each of variance 16, sustained 1 to 32 frames
#define TERMS_FLICKER_SQUARE 16ULL

#define TERMS_FLICKER_OCTAVES 6u

// spikes of 256 electrons at one voxel-frame in 1024
#define TERMS_SPIKE_DENOMINATOR 1024ULL

#define TERMS_SPIKE_ELECTRONS 256ULL

// the z mix: each plane but the first takes 1/8 of the plane before it, as an interpolation along z would
#define TERMS_MIX_EIGHTHS 1ULL

// the constant boxes: one fixed at 0 and one at the lane's top
#define TERMS_ZERO_BOX_VOXELS (3ULL * 20ULL * 40ULL)

#define TERMS_TOP_BOX_VOXELS (1ULL * 4ULL * 4ULL)

// the tolerances: the whole-plane ratios within 2.5% (rows, columns) and 15% (the plane) of what the plant predicts.
// Each frame difference shares a frame with the next. A ratio read over K lines spreads by about `sqrt(3/K)` of
// itself. The rows and columns sit at about 9.6 standard errors planted and 12.6 in the null. The plane sits at 5.7 in
// the null and 4.8 planted, over its 3040 planes
#define TERMS_LINE_PARTS 25LL

#define TERMS_PLANE_PARTS 150LL

// the sim reads the shot laws at 16 electrons. There, the moment pass resolves the fourth cumulant of a block to about
// 1.4 lane units to the fourth, over the static blocks. It resolves the third to about 0.1
#define TERMS_SHOT_BACKGROUND 16ULL

// the ladder's scene: 1 electron plus 1 a column along x, read at gain 2
#define TERMS_LADDER_BACKGROUND 1ULL

#define TERMS_LADDER_RAMP 1ULL

#define TERMS_LADDER_GAIN 2LL

// the static mask of the noise detector, copied to count its voxels by column. It is the slope and floor of the quiet
// test (noise_detector_lines.cu:159-161), and the dimmest share (:24). Then the top of the lane
// (noise_detector_internal.h:42) and its values (:44), and the block of frames of the moment pass (:232)
#define TERMS_QUIET_SLOPE 4ULL

#define TERMS_QUIET_FLOOR 32ULL

#define TERMS_STATIC_SHARE 4ULL

#define TERMS_LANE_TOP 65535u

#define TERMS_LANE_VALUES 65536ULL

#define TERMS_MOMENT_BLOCK 5ULL

// crosstalk along x: 1/8 of each neighbor's value after the draw
#define TERMS_CROSSTALK_EIGHTHS 1ULL

// the charge before the gain: no light, gain 2, and a reset variance of 4 beside the 4 of the read. Then 16 dark
// electrons for each frame at the first exposure, and 32 at the second, twice as long
#define TERMS_CHARGE_GAIN 2ULL

#define TERMS_RESET_SQUARE 4ULL

#define TERMS_DARK 16ULL

#define TERMS_EXPOSURES 2ULL

// thinning: 64 electrons of light, each counted electron retained with chance a / 4 for a from 1 to 4
#define TERMS_THIN_LIGHT 64ULL

#define TERMS_THIN_BITS 2u

#define TERMS_THIN_STEPS 4ULL

// optical crosstalk: (1, 2, 1) / 4 along x over a plant along x of period 16 and amplitude 64
#define TERMS_BLUR_EIGHTHS 2ULL

#define TERMS_BLUR_PERIOD 16ULL

#define TERMS_BLUR_AMPLITUDE 64ULL

#define TERMS_BLUR_KEY 0x424C5552ULL

// the structure function against the shared scale: a plant along x over the whole width, 60 to 180 electrons. Then a
// scale of 4 octaves of variance 1024 over `2^10`, about `1 +- 6%`
#define TERMS_STRUCTURE_BACKGROUND 60ULL

#define TERMS_STRUCTURE_AMPLITUDE 120ULL

#define TERMS_STRUCTURE_KEY 0x5354525543ULL

#define TERMS_SCALE_SQUARE 1024ULL

#define TERMS_SCALE_OCTAVES 4u

#define TERMS_SCALE_BITS 10u

// the gain pattern: flat lights of 100, 200 and 400 electrons, each pixel's gain (1024 + p) / 1024, p in [-32, 32]
#define TERMS_GAIN_PATTERN_RANGE 32ULL

#define TERMS_GAIN_PATTERN_BITS 10u

#define TERMS_FLAT_LIGHTS 3u

// the offset pattern (DSNU): each pixel's offset in [0, 12], var(o) about 14 lane units squared
#define TERMS_OFFSET_PATTERN_RANGE 12ULL

#define TERMS_MILLION 1000000ULL

// the halves' four cameras: the null, the gain pattern, the offset pattern, and both
#define TERMS_HALVES_CAMERAS 4u

static const unsigned long long TERMS_EXTENT[4] = {TERMS_FRAMES, TERMS_DEPTH, TERMS_HEIGHT, TERMS_WIDTH};

// What the readings of the camera of the sim go by. Its gain is at max 2 and its read variance 4, and a still voxel
// then stays under the bound of a quiet one. The readings pool the means from 40 to below 200
static const NoiseSettings TERMS_SETTINGS = {4ULL, 32ULL, 4ULL, 40u, 200u};

void terms_camera(SimCamera *camera);

int terms_render(SimResults *results, const SimScene *scene, const SimCamera *camera, unsigned short *device_lanes,
                 unsigned short *lanes, unsigned long long count);

void terms_lines(SimResults *results, const unsigned short *lanes, unsigned long long row_square,
                 unsigned long long column_square, unsigned long long plane_square);

void terms_flicker(SimResults *results, const unsigned short *lanes, unsigned long long flicker_square,
                   unsigned int octaves);

void terms_neighbors(SimResults *results, const unsigned short *lanes, long long expected_z);

void terms_shot_law(SimResults *results, const unsigned short *lanes, unsigned long long law);

void terms_ratio_within(SimResults *results, const char *what, const OriorExactInteger *numerator,
                        const OriorExactInteger *denominator, long long expected_numerator,
                        unsigned long long expected_denominator, unsigned long long range_numerator,
                        unsigned long long range_denominator);

void terms_ladder(SimResults *results, const unsigned short *lanes);

void terms_crosstalk_mix(unsigned short *lanes, const unsigned short *drawn);

void terms_crosstalk(SimResults *results, const unsigned short *lanes, unsigned long long along_x_eighths);

void terms_charge(SimResults *results, const unsigned short *bias, const unsigned short *dark, const SimCamera *camera);

void terms_thinned(SimResults *results, const unsigned short *bias, const unsigned short *lit, long long expected,
                   unsigned long long expected_denominator);

void terms_blur(SimResults *results, const unsigned short *lanes, const SimScene *scene, const SimCamera *camera);

void terms_structure(SimResults *results, const unsigned short *lanes, const SimScene *scene, const SimCamera *camera);

int terms_halves(SimResults *results, const unsigned short *lanes, const SimCamera *camera, unsigned long long light,
                 unsigned long long range_numerator, unsigned long long range_denominator,
                 NoiseHalvesMeasurement *measurement);

void terms_halves_line(SimResults *results, const SimCamera *camera, const NoiseHalvesMeasurement *low,
                       unsigned long long low_light, const NoiseHalvesMeasurement *high, unsigned long long high_light);

void terms_spikes(SimResults *results, const unsigned short *lanes, unsigned long long spike_denominator,
                  unsigned long long law);

void terms_boxes(unsigned short *lanes);

void terms_clips(SimResults *results, const unsigned short *lanes);

#endif

// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// What the noise_floor_*.cu pieces share: its includes, types and the functions one piece calls in another
#ifndef NOISE_FLOOR_INTERNAL_H
#define NOISE_FLOOR_INTERNAL_H

#include "../../../../../../includes/platform/platform_device.h"
#include "sim_camera.h"

#include "../../../../../../includes/compute/instrument/noise_detector/noise_detector.h"

#define FLOOR_KEY 0x464C4F4F52ULL

#define FLOOR_STREAM_BITS 512u

#define FLOOR_STREAM_WORDS (FLOOR_STREAM_BITS / 64u)

#define FLOOR_STREAMS 4096u

#define FLOOR_DEGREE_LEAST 8u

#define FLOOR_DEGREE_MAX 64u

#define FLOOR_RANDOM_RANGE 16u

#define FLOOR_PLANES 16u

#define FLOOR_THREADS 128ULL

#define FLOOR_LEVELS 262144ULL

#define FLOOR_ROUTES 3u

#define FLOOR_FOUNDERS 8u

// the neighbor correlation of the static pairs has a bound within `5 / sqrt(N)` of 0, this squared times N. A frame
// difference shares a frame with the next. Over 23 frame pairs for each voxel, the product sum spreads by
// `sqrt(1.478)` of that of an independent one, and the tolerance is about 4.1 standard errors
#define FLOOR_CORRELATION_RANGE_SQUARED 25LL

// the slope and intercept of the truth route have a bound within 5 standard errors of the law, this squared. The
// intercept is at least 5 above 0
#define FLOOR_ERROR_RANGE_SQUARED 25ULL

typedef struct
{
    unsigned long long word[FLOOR_STREAM_WORDS];
} FloorStream;

typedef struct
{
    unsigned long long *count;
    unsigned long long *total;
} FloorBins;

typedef struct
{
    unsigned long long pairs;
    unsigned long long both_static;
    unsigned long long neighbor_product;
    unsigned long long square_here;
    unsigned long long square_beside;
    unsigned long long neighbor_product_all;
    unsigned long long square_here_all;
    unsigned long long square_beside_all;
} FloorCoherence;

void floor_mock(SimResults *results, FloorStream *streams, unsigned int *lengths, unsigned int *regenerated);

void floor_random(SimResults *results, FloorStream *streams, unsigned int *lengths, unsigned int *regenerated);

void floor_planes(SimResults *results, const unsigned short *lanes, unsigned long long lanes_count);

// the bytes of the pool of the device that the Berlekamp-Massey pass takes for `count` streams, each cell as
// platform_cell_bytes counts it
unsigned long long floor_massey_bytes(unsigned int count);

// the streams that floor_planes reads from `lanes_count` lanes, one stream a run of lanes in each bit plane
unsigned int floor_plane_streams(unsigned long long lanes_count);

PLATFORM_DEVICE_KERNEL(floor_transfer_kernel, unsigned short *lanes, const unsigned int *signal,
                       unsigned long long frames, unsigned long long voxels, unsigned long long columns,
                       FloorBins truth, FloorBins level, FloorBins coherent, FloorCoherence *coherence);

typedef struct
{
    OriorExactInteger slope;
    OriorExactInteger intercept;
    OriorExactInteger denominator;
    unsigned long long samples;
} FloorLine;

#endif

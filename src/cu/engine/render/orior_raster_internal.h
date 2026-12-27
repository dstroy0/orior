// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// What the orior_raster_*.c pieces share: its includes, types and the functions one piece calls in another
#ifndef ORIOR_RASTER_INTERNAL_H
#define ORIOR_RASTER_INTERNAL_H

/*
 *
 * Every use falls under AGPL-3.0-or-later unless you have explicit permission. That permission is either a
 * negotiated commercial licensing contract or an educator's license issued to you personally.
 */
/**
 * @file orior_raster_internal.h
 * @brief The host rasterizer and the P5 writer. Integer arithmetic throughout.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * WHY THIS IS FAST, AND IT IS THE SAME REASON THE SEARCH IS. A pixel costs what the alignment under it
 * costs, and a steered probe set rejects most alignments on the first read. The renderer gets the same
 * gain. To bring the reads for each alignment toward one brings the cost of a frame toward one read for
 * each alignment. No code here gets an optimization of its own, apart from the search. There is no
 * second code path to keep in agreement with it.
 */

#include "embed_types.h"
#include "orior_raster.h"

/** @brief Death level step in the gray ramp, chosen so four probes stay far apart in 8 bits. */
#define ORIOR_RASTER_STEP 40u

/** @brief The brightest value that a death level can reach, which leaves ORIOR_RASTER_MATCH above it. */
#define ORIOR_RASTER_CEILING 250u

/**
 * @brief Symbol counts over the object, separated apart from orior_steer so the device links neither.
 *
 * @note The rarity channel needs the same counts orior_steer builds, and the device rasterizer
 *       cannot link the limb library those live behind. Counting bytes is eight lines. The
 *       duplication costs less than the dependency and neither copy can drift into a different
 *       answer: both are a histogram of the same bytes.
 */
typedef struct
{
    embed_u64 occurrences[256];
    embed_u64 total;
} OriorRasterCensus;

void raster_census(OriorRasterCensus *census, const embed_u8 *corpus, embed_word corpus_len);

// `value` reduced into `values[cell]` by `reduce`, the cell's first arrival marked in `filled`
void raster_reduce(embed_u8 *values, embed_u8 *filled, embed_word cell, embed_u8 value, OriorRasterReduce reduce);

embed_u8 orior_raster_sample(const OriorRasterConfig *config, const embed_u8 *corpus, const embed_u8 *needle,
                             embed_word needle_len, const OriorRasterProbe *probes, embed_word probe_count,
                             embed_word at, const embed_u64 *occurrences, embed_u64 total);

const char *orior_raster_channel_name(OriorRasterChannel channel);
#if (!defined(ORIOR_RASTER_HAVE_CUDA) || !ORIOR_RASTER_HAVE_CUDA)

int orior_raster_device_available(void);

int orior_raster_device(embed_u8 *pixels, const OriorRasterConfig *config, const embed_u8 *corpus,
                        embed_word corpus_len, const embed_u8 *needle, embed_word needle_len,
                        const OriorRasterProbe *probes, embed_word probe_count);
#endif

#endif

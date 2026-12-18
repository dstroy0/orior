// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../../../includes/exact_types/integers/exact_integer.h"
#include "../../../../includes/platform/platform.h"
#include "../../../../src/cu/engine/analysis/shift_agreement/shift_agreement.h"
#include "../../../../includes/error_frame/error_note.h"
#include "drift.h"
#include "embed_types.h"
#include "hessian.h"
#include "peaks.h"
#include "scan.h"

#include "memoria_operor/memoria_operor.h"

#define SCAN_MEASUREMENT_MAX 65535u

#define SCAN_SEED_SCALE 100ULL

#define SCAN_SEED_LOW 1ULL

#define SCAN_SEED_HIGH 99ULL

// .points and .shape each open with frames, depth, height, width, the residual's limbs, and a sixth word: the set's
// contrast bits in .points, the shape's limbs (the residual's and one more) in .shape. A .shape frame is its count,
// each point's faces, then each point's six differences, all in the order of the frame's .points
#define SCAN_HEADER_WORDS 6u

// .drift opens with frames, depth, height, width and the three weights; each frame then contains its positive voxels,
// and every frame after the first the lag (z, y, x) carrying the previous frame's positive set onto it and the
// agreement at that lag
#define SCAN_DRIFT_HEADER_WORDS 7u

typedef struct
{
    unsigned long long count;
    unsigned long long sum;
} ScanClass;

typedef struct
{
    unsigned long long found;
    unsigned long long lo;
    unsigned long long hi;
    unsigned long long lo_steps;
    unsigned long long hi_steps;
} ScanFooting;

typedef struct
{
    unsigned long long frames;
    unsigned long long points;
    unsigned long long max;
    unsigned long long least;
    unsigned long long on_face;
    unsigned long long pairs;
    unsigned long long moved;
    unsigned long long residual_microseconds;
    unsigned long long peaks_microseconds;
    unsigned long long hessian_microseconds;
    unsigned long long drift_microseconds;
} ScanResults;

typedef struct
{
    unsigned int capacity;
    unsigned int *voxels;
    unsigned int *levels;
    unsigned int hessian_capacity;
    unsigned int *faces;
    unsigned int *differences;
    size_t positive_capacity;
    unsigned long long *before;
    unsigned long long *after;
} ScanPoints;

typedef struct
{
    unsigned long long extent[4];
    unsigned long long voxels;
    unsigned short *lanes;
} ScanVolume;

typedef struct
{
    const unsigned long long *cumulative;
    unsigned long long readings;
    unsigned int bits;
    unsigned int input_limbs;
    unsigned int residual_limbs;
    unsigned int weights[ENGINE_AXES];
    unsigned int *planes;
    size_t plane_capacity;
} ScanContrast;

static void scan_exact_unsigned(OriorExactInteger *value, unsigned long long number)
{
    orior_exact_zero(value);
    // the low half of a 64-bit word fits one 32-bit limb
    value->limb[0] = (embed_u32)(number & 0xFFFFFFFFULL);
    // the high half, shifted down, is below 2^32
    value->limb[1] = (embed_u32)(number >> 32u);
    value->sign = (number == 0ULL) ? 0 : 1;
}

static void scan_classes(const unsigned long long *counts, unsigned int first, unsigned int split, unsigned int last,
                         ScanClass *lower, ScanClass *upper)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = lower, .bytes = sizeof(*lower), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = upper, .bytes = sizeof(*upper), .val = 0);
    for (unsigned int value = first; value <= last; value += 1u)
    {
        ScanClass *const side = (value <= split) ? lower : upper;
        side->count += counts[value];
        side->sum += counts[value] * value;
    }
}

static int scan_midpoint(const ScanClass *lower, const ScanClass *upper, unsigned int *split)
{
    OriorExactInteger lower_count;
    OriorExactInteger upper_count;
    OriorExactInteger lower_sum;
    OriorExactInteger upper_sum;
    OriorExactInteger two;
    scan_exact_unsigned(&lower_count, lower->count);
    scan_exact_unsigned(&upper_count, upper->count);
    scan_exact_unsigned(&lower_sum, lower->sum);
    scan_exact_unsigned(&upper_sum, upper->sum);
    scan_exact_unsigned(&two, 2ULL);
    OriorExactInteger across;
    OriorExactInteger numerator;
    OriorExactInteger denominator;
    OriorExactInteger remainder;
    const int divided = (orior_exact_multiply(&lower_sum, &upper_count, &numerator) == ORIOR_EXACT_OK) &&
                        (orior_exact_multiply(&upper_sum, &lower_count, &across) == ORIOR_EXACT_OK) &&
                        (orior_exact_add(&numerator, &across, &numerator) == ORIOR_EXACT_OK) &&
                        (orior_exact_multiply(&lower_count, &upper_count, &denominator) == ORIOR_EXACT_OK) &&
                        (orior_exact_multiply(&denominator, &two, &denominator) == ORIOR_EXACT_OK) &&
                        (orior_exact_divide(&numerator, &denominator, &numerator, &remainder) == ORIOR_EXACT_OK);
    int fits = divided;
    for (unsigned int limb = 1u; fits && (limb < ORIOR_EXACT_LIMBS); limb += 1u)
    {
        fits = (numerator.limb[limb] == 0u);
    }
    fits = fits && (numerator.limb[0] <= SCAN_MEASUREMENT_MAX);
    *split = fits ? numerator.limb[0] : *split;
    return fits;
}

static int scan_two_means(const unsigned long long *counts, unsigned int first, unsigned int seed, unsigned int last,
                          unsigned int *split, unsigned long long *steps)
{
    unsigned int at = seed;
    unsigned int next = seed;
    unsigned long long taken = 0ULL;
    int ok = 1;
    do
    {
        at = next;
        ScanClass lower;
        ScanClass upper;
        scan_classes(counts, first, at, last, &lower, &upper);
        ok = (lower.count != 0ULL) && (upper.count != 0ULL) && (scan_midpoint(&lower, &upper, &next) != 0);
        taken += 1ULL;
    } while (ok && (next != at) && (taken <= (last - first + 1u)));
    *split = at;
    *steps = taken;
    return ok && (next == at);
}

static void scan_footing(const unsigned long long *counts, unsigned long long total, ScanFooting *footing)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = footing, .bytes = sizeof(*footing), .val = 0);
    unsigned int least = SCAN_READINGS;
    unsigned int max = 0u;
    unsigned int median = SCAN_READINGS;
    unsigned int low_seed = SCAN_READINGS;
    unsigned int high_seed = SCAN_READINGS;
    unsigned long long running = 0ULL;
    for (unsigned int value = 0u; value < SCAN_READINGS; value += 1u)
    {
        running += counts[value];
        least = ((least == SCAN_READINGS) && (counts[value] != 0ULL)) ? value : least;
        max = (counts[value] != 0ULL) ? value : max;
        median = ((median == SCAN_READINGS) && ((2ULL * running) >= total)) ? value : median;
        low_seed = ((low_seed == SCAN_READINGS) && ((SCAN_SEED_SCALE * running) >= (SCAN_SEED_LOW * total))) ? value
                                                                                                             : low_seed;
        high_seed = ((high_seed == SCAN_READINGS) && ((SCAN_SEED_SCALE * running) >= (SCAN_SEED_HIGH * total)))
                        ? value
                        : high_seed;
    }
    unsigned int above = SCAN_READINGS;
    for (unsigned int value = median + 1u;
         (median < SCAN_MEASUREMENT_MAX) && (above == SCAN_READINGS) && (value < SCAN_READINGS); value += 1u)
    {
        above = (counts[value] != 0ULL) ? value : above;
    }
    const int lower_half = (total != 0ULL) && (median < SCAN_READINGS) && (least < median);
    const int upper_half = lower_half && (above < max);
    unsigned int lo = 0u;
    unsigned int hi = 0u;
    const unsigned int lower_seed = (low_seed < median) ? low_seed : (median - 1u);
    const unsigned int upper_seed = (high_seed < above) ? above : ((high_seed < max) ? high_seed : (max - 1u));
    const int lower_found =
        lower_half && (scan_two_means(counts, least, lower_seed, median, &lo, &footing->lo_steps) != 0);
    const int upper_found =
        upper_half && (scan_two_means(counts, above, upper_seed, max, &hi, &footing->hi_steps) != 0);
    footing->found = (lower_found && upper_found) ? 1ULL : 0ULL;
    footing->lo = lo;
    footing->hi = hi;
}

static int scan_load(const ScanRequest *request, const char *sample, ScanVolume *volume)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = volume, .bytes = sizeof(*volume), .val = 0);
    EngineSignum root;
    const int loaded =
        (engine_iapx_load(request->set, sample, volume->extent, &volume->lanes, &root, NULL, request->error) == 0L) &&
        (volume->extent[0] != 0ULL) && (volume->extent[0] <= 0xFFFFFFFFULL) && (volume->extent[1] != 0ULL) &&
        (volume->extent[2] != 0ULL) && (volume->extent[2] <= 0xFFFFFFFFULL) && (volume->extent[3] != 0ULL) &&
        (volume->extent[3] <= 0xFFFFFFFFULL);
    const unsigned long long plane = loaded ? (volume->extent[2] * volume->extent[3]) : 0ULL;
    const int sized = loaded && (plane <= (0x7FFFFFFFULL / volume->extent[1]));
    volume->voxels = sized ? (plane * volume->extent[1]) : 0ULL;
    const int summed =
        sized && (volume->extent[0] <= ((0xFFFFFFFFFFFFFFFFULL / SCAN_MEASUREMENT_MAX) / volume->voxels));
    if (summed == 0)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  scan: ");
            mmgr_line_put(&engine_note.line, sample);
            mmgr_line_put(&engine_note.line, ": its .iapx in ");
            mmgr_line_put(&engine_note.line, request->set);
            mmgr_line_put(&engine_note.line, " did not load, or its frames are too wide to scan");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        platform_cell_released(volume->lanes, platform_place_g_program_owner);
        volume->lanes = NULL;
    }
    return summed;
}

static int scan_points_reserve(ScanPoints *points, unsigned int capacity, unsigned int limbs)
{
    // The points grow across the frames of a set until scan_set gives them back. The temporary tier would leave a
    // hole at each growth: the persistent tier
    unsigned int *const voxels = (unsigned int *)platform_cell_grown(
        points->voxels, ((size_t)points->capacity + 1u) * sizeof(unsigned int),
        ((size_t)capacity + 1u) * sizeof(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    points->voxels = (voxels != NULL) ? voxels : points->voxels;
    unsigned int *const levels =
        (voxels != NULL)
            ? (unsigned int *)platform_cell_grown(
                  points->levels, (((size_t)points->capacity * limbs) + 1u) * sizeof(unsigned int),
                  (((size_t)capacity * limbs) + 1u) * sizeof(unsigned int), platform_place_g_program_owner,
                  PLATFORM_TIER_PERSISTENT)
            : NULL;
    points->levels = (levels != NULL) ? levels : points->levels;
    points->capacity = (levels != NULL) ? capacity : points->capacity;
    return levels != NULL;
}

static int scan_hessian_reserve(ScanPoints *points, unsigned int count, unsigned int limbs)
{
    if (count <= points->hessian_capacity)
    {
        return 1;
    }
    // The faces and their differences grow across the frames of a set until scan_set gives them back. The temporary
    // tier would leave a hole at each growth: the persistent tier
    unsigned int *const faces = (unsigned int *)platform_cell_grown(
        points->faces, ((size_t)points->hessian_capacity + 1u) * sizeof(unsigned int),
        ((size_t)count + 1u) * sizeof(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    points->faces = (faces != NULL) ? faces : points->faces;
    const size_t words = ((size_t)count * HESSIAN_ENTRIES * ((size_t)limbs + 1u)) + 1u;
    unsigned int *const differences =
        (faces != NULL) ? (unsigned int *)platform_cell_grown(
                              points->differences,
                              (((size_t)points->hessian_capacity * HESSIAN_ENTRIES * ((size_t)limbs + 1u)) + 1u) *
                                  sizeof(unsigned int),
                              words * sizeof(unsigned int), platform_place_g_program_owner,
                              PLATFORM_TIER_PERSISTENT)
                        : NULL;
    points->differences = (differences != NULL) ? differences : points->differences;
    points->hessian_capacity = (differences != NULL) ? count : points->hessian_capacity;
    return differences != NULL;
}

static int scan_positive_reserve(ScanPoints *points, size_t words)
{
    if (words <= points->positive_capacity)
    {
        return 1;
    }
    platform_cell_released(points->before, platform_place_g_program_owner);
    platform_cell_released(points->after, platform_place_g_program_owner);
    // The positive words last across the frames of a set until scan_set gives them back. No call below scan_set
    // holds that life: the persistent tier
    points->before = (unsigned long long *)platform_cell_taken(
        words * sizeof(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    points->after = (unsigned long long *)platform_cell_taken(words * sizeof(unsigned long long),
                                                              platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    const int ok = (points->before != NULL) && (points->after != NULL);
    points->positive_capacity = ok ? words : 0u;
    return ok;
}

static unsigned long long scan_on_face(const unsigned int *voxels, unsigned int count, unsigned int depth,
                                       unsigned int height, unsigned int width)
{
    const unsigned int plane = height * width;
    unsigned long long on_face = 0ULL;
    for (unsigned int point = 0u; point < count; point += 1u)
    {
        const unsigned int z = voxels[point] / plane;
        const unsigned int y = (voxels[point] % plane) / width;
        const unsigned int x = voxels[point] % width;
        on_face += ((z == 0u) || (z + 1u == depth) || (y == 0u) || (y + 1u == height) || (x == 0u) || (x + 1u == width))
                       ? 1ULL
                       : 0ULL;
    }
    return on_face;
}

static int scan_write(PlatformFile *file, const void *words, size_t bytes)
{
    return (bytes == 0u) || (platform_file_write_items(words, 1u, bytes, file) == bytes);
}

static int scan_readings_write(const char *set, const char *sample, const unsigned long long *counts,
                               const ScanFooting *footing)
{
    char path[ENGINE_PATH_CAPACITY];
    PlatformFile *const file =
        engine_sample_path(path, sizeof(path), set, sample, ".readings") ? platform_file_open(path, "wb") : NULL;
    const int written = (file != NULL) && scan_write(file, counts, SCAN_READINGS * sizeof(unsigned long long)) &&
                        scan_write(file, footing, sizeof(*footing));
    const int closed = (file != NULL) && (platform_file_close(file) == 0);
    if ((written == 0) || (closed == 0))
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  scan: ");
        mmgr_line_put(&engine_note.line, sample);
        mmgr_line_put(&engine_note.line, ": the readings could not be written");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    if ((file != NULL) && ((written == 0) || (closed == 0)))
    {
        (void)platform_file_removed(path);
    }
    return written && closed;
}

static int scan_set_write(const ScanRequest *request, const ScanContrast *contrast)
{
    char path[ENGINE_PATH_CAPACITY];
    VerbaLinea formed_line_1 = mmgr_line_over(path, sizeof(path));
    mmgr_line_put(&formed_line_1, request->set);
    mmgr_line_put(&formed_line_1, "/scan.set");
    (void)mmgr_line_finish(&formed_line_1);
    const int written = (int)formed_line_1.at;
    // a non-negative length is compared whole against the capacity
    PlatformFile *const file =
        ((written > 0) && ((size_t)written < sizeof(path))) ? platform_file_open(path, "wb") : NULL;
    unsigned long long formed_mark_1;
    int ok = (file != NULL) &&
             ((formed_mark_1 = platform_file_mark(file), mmgr_line_put(platform_file_line(file), "readings "),
               mmgr_line_decimal(platform_file_line(file), contrast->readings, 1u),
               mmgr_line_put(platform_file_line(file), "\nbits "),
               mmgr_line_decimal(platform_file_line(file), contrast->bits, 1u),
               mmgr_line_put(platform_file_line(file), "\nsamples "),
               mmgr_line_decimal(platform_file_line(file), request->count, 1u),
               mmgr_line_put(platform_file_line(file), "\n"), platform_file_written_since(file, formed_mark_1)) > 0);
    for (unsigned int at = 0u; ok && (at < request->count); at += 1u)
    {
        unsigned long long formed_mark_2;
        ok = ((formed_mark_2 = platform_file_mark(file), mmgr_line_put(platform_file_line(file), request->samples[at]),
               mmgr_line_put(platform_file_line(file), "\n"), platform_file_written_since(file, formed_mark_2)) > 0);
    }
    const int closed = (file != NULL) && (platform_file_close(file) == 0);
    if ((ok == 0) || (closed == 0))
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  scan: the set's contrast could not be written to ");
        mmgr_line_put(&engine_note.line, request->set);
        mmgr_line_put(&engine_note.line, "/scan.set");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    if ((file != NULL) && ((ok == 0) || (closed == 0)))
    {
        (void)platform_file_removed(path);
    }
    return ok && closed;
}

static int scan_ingest(const ScanRequest *request, const char *sample, unsigned long long *set_counts,
                       unsigned long long *sample_counts, unsigned long long *readings)
{
    ScanVolume volume;
    if (scan_load(request, sample, &volume) == 0)
    {
        return 0;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = sample_counts, .bytes = SCAN_READINGS * sizeof(unsigned long long),
               .val = 0);
    const unsigned long long total = volume.extent[0] * volume.voxels;
    for (unsigned long long measurement = 0ULL; measurement < total; measurement += 1ULL)
    {
        sample_counts[volume.lanes[measurement]] += 1ULL;
    }
    platform_cell_released(volume.lanes, platform_place_g_program_owner);
    ScanFooting footing;
    scan_footing(sample_counts, total, &footing);
    const int counted = (total <= (0xFFFFFFFFFFFFFFFFULL - *readings)) &&
                        scan_readings_write(request->set, sample, sample_counts, &footing);
    for (unsigned int value = 0u; counted && (value < SCAN_READINGS); value += 1u)
    {
        set_counts[value] += sample_counts[value];
    }
    *readings += counted ? total : 0ULL;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ingest ");
        mmgr_line_put_columns(output_line, sample, 24u);
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal_columns(output_line, total, 12u);
        mmgr_line_put(output_line, " readings; footing ");
        platform_line_out_ended();
    }
    if (footing.found != 0ULL)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_decimal(output_line, footing.lo, 1u);
        mmgr_line_put(output_line, "..");
        mmgr_line_decimal(output_line, footing.hi, 1u);
        mmgr_line_put(output_line, " (");
        mmgr_line_decimal(output_line, footing.lo_steps, 1u);
        mmgr_line_put(output_line, ", ");
        mmgr_line_decimal(output_line, footing.hi_steps, 1u);
        mmgr_line_put(output_line, " steps)");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    else
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "not found (a half contains one value)");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return counted;
}

static void scan_contrast_map(const ScanContrast *contrast, const unsigned short *frame, size_t voxels)
{
    for (size_t voxel = 0u; voxel < voxels; voxel += 1u)
    {
        const unsigned long long value = contrast->cumulative[frame[voxel]];
        for (unsigned int limb = 0u; limb < contrast->input_limbs; limb += 1u)
        {
            // one 32-bit limb of the count, taken from the bottom after the shift
            contrast->planes[((size_t)limb * voxels) + voxel] = (unsigned int)(value >> (32u * limb));
        }
    }
}

static int scan_frames(const ScanRequest *request, const char *sample, const ScanVolume *volume, ScanContrast *contrast,
                       ScanPoints *points, ScanResults *results)
{
    // every extent is bounded at or below 2^32 - 1 by scan_load. Each narrows to unsigned int exactly
    const unsigned int header[SCAN_HEADER_WORDS] = {(unsigned int)volume->extent[0], (unsigned int)volume->extent[1],
                                                    (unsigned int)volume->extent[2], (unsigned int)volume->extent[3],
                                                    contrast->residual_limbs,        contrast->bits};
    // the residual's limbs are below 2^30 for any orders of 32 bits. One more limb does not wrap
    const unsigned int hessian_header[SCAN_HEADER_WORDS] = {
        header[0], header[1], header[2], header[3], contrast->residual_limbs, contrast->residual_limbs + 1u};
    const unsigned int drift_header[SCAN_DRIFT_HEADER_WORDS] = {
        header[0], header[1], header[2], header[3], contrast->weights[0], contrast->weights[1], contrast->weights[2]};
    const size_t voxels = (size_t)volume->voxels;
    const size_t plane_words = voxels * contrast->input_limbs;
    // The planes grow across the frames of a set until scan_set gives them back. The temporary tier would leave a
    // hole at each growth: the persistent tier
    unsigned int *const planes =
        (plane_words > contrast->plane_capacity)
            ? (unsigned int *)platform_cell_grown(contrast->planes, contrast->plane_capacity * sizeof(unsigned int),
                                                  plane_words * sizeof(unsigned int), platform_place_g_program_owner,
                                                  PLATFORM_TIER_PERSISTENT)
            : contrast->planes;
    contrast->planes = (planes != NULL) ? planes : contrast->planes;
    contrast->plane_capacity =
        ((planes != NULL) && (plane_words > contrast->plane_capacity)) ? plane_words : contrast->plane_capacity;
    char path[ENGINE_PATH_CAPACITY];
    PlatformFile *const file =
        ((planes != NULL) && engine_sample_path(path, sizeof(path), request->set, sample, ".points"))
            ? platform_file_open(path, "wb")
            : NULL;
    char hessian_path[ENGINE_PATH_CAPACITY];
    PlatformFile *const hessian_file =
        ((file != NULL) && engine_sample_path(hessian_path, sizeof(hessian_path), request->set, sample, ".shape"))
            ? platform_file_open(hessian_path, "wb")
            : NULL;
    char drift_path[ENGINE_PATH_CAPACITY];
    PlatformFile *const drift_file =
        ((hessian_file != NULL) && engine_sample_path(drift_path, sizeof(drift_path), request->set, sample, ".drift"))
            ? platform_file_open(drift_path, "wb")
            : NULL;
    int ok = (file != NULL) && (hessian_file != NULL) && (drift_file != NULL) &&
             scan_positive_reserve(points, (size_t)DRIFT_WORDS(voxels)) && scan_write(file, header, sizeof(header)) &&
             scan_write(file, &contrast->readings, sizeof(contrast->readings)) &&
             scan_write(file, contrast->cumulative, SCAN_READINGS * sizeof(unsigned long long)) &&
             scan_write(hessian_file, hessian_header, sizeof(hessian_header)) &&
             scan_write(drift_file, drift_header, sizeof(drift_header));
    for (unsigned int frame = 0u; ok && (frame < header[0]); frame += 1u)
    {
        scan_contrast_map(contrast, &volume->lanes[(size_t)frame * voxels], voxels);
        EngineResidualPlanesRequest residual;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &residual, .bytes = sizeof(residual), .val = 0);
        residual.planes = contrast->planes;
        residual.input_bits = contrast->bits;
        residual.depth = header[1];
        residual.height = header[2];
        residual.width = header[3];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = residual.smooth_orders, .src = request->smooth_orders,
                   .bytes = sizeof(residual.smooth_orders));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = residual.background_orders, .src = request->background_orders,
                   .bytes = sizeof(residual.background_orders));
        residual.error = request->error;
        const unsigned int *device_residual = NULL;
        unsigned int limbs = 0u;
        unsigned long long mark = engine_clock_microseconds();
        ok = (engine_residual_planes(&residual, &device_residual, &limbs) == 0L) && (limbs == contrast->residual_limbs);
        results->residual_microseconds += engine_clock_microseconds() - mark;
        mark = engine_clock_microseconds();
        PeaksRequest peaks = {device_residual, header[1],        header[2],      header[3],
                              limbs,           points->capacity, points->voxels, points->levels};
        long found = ok ? peaks_find(&peaks) : PEAKS_ERROR;
        // a count past the capacity is not negative. It re-signs to unsigned long long exactly
        if ((found != PEAKS_ERROR) && ((unsigned long long)found > points->capacity))
        {
            // the count is at max the frame's voxels, below 2^31. It narrows to unsigned int exactly
            ok = scan_points_reserve(points, (unsigned int)found, limbs);
            peaks.capacity = points->capacity;
            peaks.voxels = points->voxels;
            peaks.levels = points->levels;
            found = ok ? peaks_find(&peaks) : PEAKS_ERROR;
        }
        results->peaks_microseconds += engine_clock_microseconds() - mark;
        // a count within the capacity is not negative and at max the capacity. It narrows to unsigned int exactly
        const unsigned int count =
            ((found != PEAKS_ERROR) && ((unsigned long long)found <= points->capacity)) ? (unsigned int)found : 0u;
        ok = ok && (found != PEAKS_ERROR) && ((unsigned long long)found <= points->capacity) &&
             scan_write(file, &count, sizeof(count)) &&
             scan_write(file, points->voxels, (size_t)count * sizeof(unsigned int)) &&
             scan_write(file, points->levels, (size_t)count * limbs * sizeof(unsigned int));
        // S1b and O4 at each point, read from this frame's residual before the next frame's overwrites it
        mark = engine_clock_microseconds();
        ok = ok && scan_hessian_reserve(points, count, limbs);
        const HessianRequest hessian = {device_residual, header[1],      header[2],     header[3],          limbs,
                                        count,           points->voxels, points->faces, points->differences};
        const long shaped = ok ? hessian_find(&hessian) : HESSIAN_ERROR;
        // a count within the capacity is below 2^31. It widens to long exactly
        ok = ok && (shaped == (long)count) && scan_write(hessian_file, &count, sizeof(count)) &&
             scan_write(hessian_file, points->faces, (size_t)count * sizeof(unsigned int)) &&
             scan_write(hessian_file, points->differences,
                        (size_t)count * HESSIAN_ENTRIES * ((size_t)limbs + 1u) * sizeof(unsigned int));
        results->hessian_microseconds += engine_clock_microseconds() - mark;
        // the faces the device recorded name a face for exactly the points the host finds on one
        const unsigned long long on_face =
            ok ? scan_on_face(points->voxels, count, header[1], header[2], header[3]) : 0ULL;
        unsigned long long faced = 0ULL;
        for (unsigned int point = 0u; ok && (point < count); point += 1u)
        {
            faced += (points->faces[point] != 0u) ? 1ULL : 0ULL;
        }
        if (ok && (faced != on_face))
        {
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  scan: ");
                mmgr_line_put(&engine_note.line, sample);
                mmgr_line_put(&engine_note.line, ": frame ");
                mmgr_line_decimal(&engine_note.line, frame, 1u);
                mmgr_line_put(&engine_note.line, ": ");
                mmgr_line_decimal(&engine_note.line, faced, 1u);
                mmgr_line_put(&engine_note.line, " points have faces from the device, ");
                mmgr_line_decimal(&engine_note.line, on_face, 1u);
                mmgr_line_put(&engine_note.line, " are on a face");
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
            ok = 0;
        }
        // S2: the frame's positive set, and the lag that best carries the previous frame's onto it
        mark = engine_clock_microseconds();
        const DriftPositiveRequest positive = {device_residual, header[1], header[2], header[3], limbs, points->after};
        const long positives = ok ? drift_positive(&positive) : DRIFT_ERROR;
        // a count that is not an error is not negative and is below 2^31. It narrows to unsigned int exactly
        const unsigned int positive_count = (positives >= 0L) ? (unsigned int)positives : 0u;
        ok = ok && (positives >= 0L) && scan_write(drift_file, &positive_count, sizeof(positive_count));
        if (ok && (frame != 0u))
        {
            ShiftAgreementRequest agreement;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &agreement, .bytes = sizeof(agreement), .val = 0);
            agreement.axes = ENGINE_AXES;
            agreement.extents[0] = header[1];
            agreement.extents[1] = header[2];
            agreement.extents[2] = header[3];
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = agreement.weights, .src = contrast->weights,
                       .bytes = sizeof(contrast->weights));
            agreement.before = points->before;
            agreement.after = points->after;
            agreement.counts = NULL;
            const long agreed = shift_agreement_run(&agreement);
            if (agreed != 0L)
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  scan: ");
                mmgr_line_put(&engine_note.line, sample);
                mmgr_line_put(&engine_note.line, ": the drift errored frames ");
                mmgr_line_decimal(&engine_note.line, frame - 1u, 1u);
                mmgr_line_put(&engine_note.line, " and ");
                mmgr_line_decimal(&engine_note.line, frame, 1u);
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
            ok = (agreed == 0L) && scan_write(drift_file, agreement.lag, ENGINE_AXES * sizeof(int)) &&
                 scan_write(drift_file, &agreement.agreement, sizeof(agreement.agreement));
            results->pairs += ok ? 1ULL : 0ULL;
            results->moved +=
                (ok && ((agreement.lag[0] != 0) || (agreement.lag[1] != 0) || (agreement.lag[2] != 0))) ? 1ULL : 0ULL;
        }
        unsigned long long *const carried = points->before;
        points->before = points->after;
        points->after = carried;
        results->drift_microseconds += engine_clock_microseconds() - mark;
        results->frames += ok ? 1ULL : 0ULL;
        results->points += ok ? count : 0ULL;
        results->max = (ok && (count > results->max)) ? count : results->max;
        results->least = (ok && (count < results->least)) ? count : results->least;
        results->on_face += ok ? on_face : 0ULL;
    }
    const int closed = (file != NULL) && (platform_file_close(file) == 0);
    const int hessian_closed = (hessian_file != NULL) && (platform_file_close(hessian_file) == 0);
    const int drift_closed = (drift_file != NULL) && (platform_file_close(drift_file) == 0);
    const int complete = ok && closed && hessian_closed && drift_closed;
    if (complete == 0)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  scan: ");
        mmgr_line_put(&engine_note.line, sample);
        mmgr_line_put(&engine_note.line, ": the points stopped at frame ");
        mmgr_line_decimal(&engine_note.line, results->frames, 1u);
        mmgr_line_put(&engine_note.line, " of ");
        mmgr_line_decimal(&engine_note.line, header[0], 1u);
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    if ((file != NULL) && (complete == 0))
    {
        (void)platform_file_removed(path);
    }
    if ((hessian_file != NULL) && (complete == 0))
    {
        (void)platform_file_removed(hessian_path);
    }
    if ((drift_file != NULL) && (complete == 0))
    {
        (void)platform_file_removed(drift_path);
    }
    return complete;
}

static int scan_sample(const ScanRequest *request, const char *sample, ScanContrast *contrast, ScanPoints *points,
                       ScanResults *results)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = results, .bytes = sizeof(*results), .val = 0);
    results->least = ~0ULL;
    ScanVolume volume;
    const int ok = (scan_load(request, sample, &volume) != 0) &&
                   (scan_frames(request, sample, &volume, contrast, points, results) != 0);
    platform_cell_released(volume.lanes, platform_place_g_program_owner);
    return ok;
}

static unsigned int scan_residual_limbs(const ScanRequest *request, unsigned int bits)
{
    unsigned long long residual_bits = (unsigned long long)bits + 1ULL;
    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
    {
        residual_bits += (unsigned long long)request->smooth_orders[axis] + request->background_orders[axis];
    }
    const unsigned long long limbs = (residual_bits + 31ULL) / 32ULL;
    // a width past 2^32 limbs errors as no width at all; below it the limbs narrow to unsigned int exactly
    return (limbs <= 0xFFFFFFFFULL) ? (unsigned int)limbs : 0u;
}

extern "C" long scan_set(const ScanRequest *request)
{
    if ((request == NULL) || (request->set == NULL) || (request->samples == NULL) || (request->count == 0u) ||
        (request->error == NULL))
    {
        return SCAN_ERROR;
    }
    ScanContrast contrast;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &contrast, .bytes = sizeof(contrast), .val = 0);
    if (drift_weights(request->voxel_pm, contrast.weights) == 0)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  scan: voxel_pm ");
            mmgr_line_decimal(&engine_note.line, request->voxel_pm[0], 1u);
            mmgr_line_put(&engine_note.line, ", ");
            mmgr_line_decimal(&engine_note.line, request->voxel_pm[1], 1u);
            mmgr_line_put(&engine_note.line, ", ");
            mmgr_line_decimal(&engine_note.line, request->voxel_pm[2], 1u);
            mmgr_line_put(&engine_note.line, " gives the drift no weights: a size is zero, or a size over their "
                                             "greatest common divisor squares past 32 bits");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return SCAN_ERROR;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the drift's weights: ");
        mmgr_line_decimal(output_line, contrast.weights[0], 1u);
        mmgr_line_put(output_line, ", ");
        mmgr_line_decimal(output_line, contrast.weights[1], 1u);
        mmgr_line_put(output_line, ", ");
        mmgr_line_decimal(output_line, contrast.weights[2], 1u);
        mmgr_line_put(output_line, ", each the square of voxel_pm ");
        mmgr_line_decimal(output_line, request->voxel_pm[0], 1u);
        mmgr_line_put(output_line, ", ");
        mmgr_line_decimal(output_line, request->voxel_pm[1], 1u);
        mmgr_line_put(output_line, ", ");
        mmgr_line_decimal(output_line, request->voxel_pm[2], 1u);
        mmgr_line_put(output_line, " over their greatest common divisor");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    unsigned long long *const cumulative = (unsigned long long *)platform_cell_cleared(
        SCAN_READINGS, sizeof(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long *const sample_counts = (unsigned long long *)platform_cell_taken(
        SCAN_READINGS * sizeof(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int ok = (cumulative != NULL) && (sample_counts != NULL);
    for (unsigned int at = 0u; ok && (at < request->count); at += 1u)
    {
        ok = scan_ingest(request, request->samples[at], cumulative, sample_counts, &contrast.readings);
    }
    unsigned long long running = 0ULL;
    for (unsigned int value = 0u; ok && (value < SCAN_READINGS); value += 1u)
    {
        running += cumulative[value];
        cumulative[value] = running;
    }
    while (ok && (contrast.bits < 64u) && ((contrast.readings >> contrast.bits) != 0ULL))
    {
        contrast.bits += 1u;
    }
    contrast.cumulative = cumulative;
    contrast.input_limbs = (contrast.bits + 31u) / 32u;
    contrast.residual_limbs = scan_residual_limbs(request, contrast.bits);
    ok = ok && (contrast.bits != 0u) && (contrast.residual_limbs != 0u) && scan_set_write(request, &contrast);
    if (ok == 0)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  scan: the set was not ingested whole, so no frame is scanned");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        platform_cell_released(cumulative, platform_place_g_program_owner);
        platform_cell_released(sample_counts, platform_place_g_program_owner);
        return SCAN_ERROR;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the set: ");
        mmgr_line_decimal(output_line, contrast.readings, 1u);
        mmgr_line_put(output_line, " readings; the contrast is their cumulative count, ");
        mmgr_line_decimal(output_line, contrast.bits, 1u);
        mmgr_line_put(output_line, " bits in ");
        mmgr_line_decimal(output_line, contrast.input_limbs, 1u);
        mmgr_line_put(output_line, " limbs; the residual ");
        mmgr_line_decimal(output_line, contrast.residual_limbs, 1u);
        mmgr_line_put(output_line, " limbs");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, "sample", 24u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "frames", 6u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "points", 10u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put(output_line, "a frame least..max, on a face; pairs moved of"
                                   " pairs; residual us, peaks us, hessian us, drift us");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    ScanPoints points;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &points, .bytes = sizeof(points), .val = 0);
    ScanResults totals;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &totals, .bytes = sizeof(totals), .val = 0);
    totals.least = ~0ULL;
    unsigned int failed = 0u;
    for (unsigned int at = 0u; at < request->count; at += 1u)
    {
        ScanResults results;
        const char *const sample = request->samples[at];
        if (scan_sample(request, sample, &contrast, &points, &results) == 0)
        {
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  scan: ");
                mmgr_line_put(&engine_note.line, sample);
                mmgr_line_put(&engine_note.line, " failed");
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
            failed += 1u;
            continue;
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put_columns(output_line, sample, 24u);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal_columns(output_line, results.frames, 6u);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal_columns(output_line, results.points, 10u);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal(output_line, results.least, 1u);
            mmgr_line_put(output_line, "..");
            mmgr_line_decimal(output_line, results.max, 1u);
            mmgr_line_put(output_line, ", ");
            mmgr_line_decimal(output_line, results.on_face, 1u);
            mmgr_line_put(output_line, "; ");
            mmgr_line_decimal(output_line, results.moved, 1u);
            mmgr_line_put(output_line, " of ");
            mmgr_line_decimal(output_line, results.pairs, 1u);
            mmgr_line_put(output_line, "; ");
            mmgr_line_decimal(output_line, results.residual_microseconds, 1u);
            mmgr_line_put(output_line, ", ");
            mmgr_line_decimal(output_line, results.peaks_microseconds, 1u);
            mmgr_line_put(output_line, ", ");
            mmgr_line_decimal(output_line, results.hessian_microseconds, 1u);
            mmgr_line_put(output_line, ", ");
            mmgr_line_decimal(output_line, results.drift_microseconds, 1u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        totals.frames += results.frames;
        totals.points += results.points;
        totals.max = (results.max > totals.max) ? results.max : totals.max;
        totals.least = (results.least < totals.least) ? results.least : totals.least;
        totals.on_face += results.on_face;
        totals.pairs += results.pairs;
        totals.moved += results.moved;
        totals.residual_microseconds += results.residual_microseconds;
        totals.peaks_microseconds += results.peaks_microseconds;
        totals.hessian_microseconds += results.hessian_microseconds;
        totals.drift_microseconds += results.drift_microseconds;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  scanned ");
        mmgr_line_decimal(output_line, request->count - failed, 1u);
        mmgr_line_put(output_line, " of ");
        mmgr_line_decimal(output_line, request->count, 1u);
        mmgr_line_put(output_line, " samples: ");
        mmgr_line_decimal(output_line, totals.frames, 1u);
        mmgr_line_put(output_line, " frames, ");
        mmgr_line_decimal(output_line, totals.points, 1u);
        mmgr_line_put(output_line, " points, ");
        mmgr_line_decimal(output_line, (totals.frames != 0ULL) ? totals.least : 0ULL, 1u);
        mmgr_line_put(output_line, "..");
        mmgr_line_decimal(output_line, totals.max, 1u);
        mmgr_line_put(output_line, " a frame, ");
        mmgr_line_decimal(output_line, totals.on_face, 1u);
        mmgr_line_put(output_line, " on a face; ");
        mmgr_line_decimal(output_line, totals.moved, 1u);
        mmgr_line_put(output_line, " of ");
        mmgr_line_decimal(output_line, totals.pairs, 1u);
        mmgr_line_put(output_line, " frame pairs moved; residual ");
        mmgr_line_decimal(output_line, totals.residual_microseconds, 1u);
        mmgr_line_put(output_line, " us, peaks ");
        mmgr_line_decimal(output_line, totals.peaks_microseconds, 1u);
        mmgr_line_put(output_line, " us, hessian ");
        mmgr_line_decimal(output_line, totals.hessian_microseconds, 1u);
        mmgr_line_put(output_line, " us, drift ");
        mmgr_line_decimal(output_line, totals.drift_microseconds, 1u);
        mmgr_line_put(output_line, " us");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    platform_cell_released(cumulative, platform_place_g_program_owner);
    platform_cell_released(sample_counts, platform_place_g_program_owner);
    platform_cell_released(contrast.planes, platform_place_g_program_owner);
    platform_cell_released(points.voxels, platform_place_g_program_owner);
    platform_cell_released(points.levels, platform_place_g_program_owner);
    platform_cell_released(points.faces, platform_place_g_program_owner);
    platform_cell_released(points.differences, platform_place_g_program_owner);
    platform_cell_released(points.before, platform_place_g_program_owner);
    platform_cell_released(points.after, platform_place_g_program_owner);
    return (failed == 0u) ? 0L : SCAN_ERROR;
}

// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
//
// The tracker's peaks (cell_tracking/src/peaks): every positive voxel of an exact residual that no one of its 26
// neighbors exceeds, a tie going to the lower index, at any width the request names in limbs. The device's points are
// checked against a host scan that orders the residual through the exact integer library, at 1, 9, 10 and 12 limbs, on
// fields that mix zeros, small and half-width values of both signs and many ties. The capacity protocol is proved (a
// capacity too small writes nothing and returns the count), a flat positive field gives the one first voxel, a field
// with no positive voxel gives none, and a malformed request, a width of no limbs among them, errors. The test is one
// job on the device's tessera daemon, submitted before its first device work.
#include "../../../../../includes/base/exact_types/integers/exact_integer.h"
#include "../../../../../includes/platform/platform.h"
#include "peaks.h"
#include "sim.h"

#include "../../../../../includes/platform/platform_device.h"
#include "memoria_operor/memoria_operor.h"

#define PEAKS_TEST_EXTENTS 4u

#define PEAKS_TEST_WIDTHS 4u

#define PEAKS_TEST_LIMBS_MAX 12u

#define PEAKS_TEST_TYPES 6ULL

#define PEAKS_TEST_VOXELS_MAX (16u * 32u * 32u)

// the max the test puts on the device at once: the residual, the peaks' flags, ranks and scratch, and the points
#define PEAKS_TEST_DECLARED                                                                                            \
    ((unsigned long long)PEAKS_TEST_VOXELS_MAX * ((2ULL * PEAKS_TEST_LIMBS_MAX) + 4ULL) * EMBED_SIZEOF(unsigned int))

static_assert(ORIOR_EXACT_LIMBS >= PEAKS_TEST_LIMBS_MAX, "peaks_test: the exact integer must fit the widest residual");

static const unsigned int PEAKS_TEST_EXTENT[PEAKS_TEST_EXTENTS][3] = {
    {6u, 10u, 12u}, {1u, 1u, 1u}, {3u, 1u, 7u}, {16u, 32u, 32u}};

static const unsigned int PEAKS_TEST_WIDTH[PEAKS_TEST_WIDTHS] = {1u, 9u, 10u, PEAKS_TEST_LIMBS_MAX};

typedef struct
{
    unsigned int depth;
    unsigned int height;
    unsigned int width;
    unsigned int voxels;
    unsigned int limbs;
    unsigned int *residual;
    OriorExactInteger *values;
    unsigned int *expected;
    unsigned int expected_count;
} PeaksTestField;

static void peaks_test_value(unsigned long long key, unsigned long long voxel, unsigned int limbs,
                             unsigned int *residual)
{
    const unsigned long long draw = sim_draw(key, voxel);
    // a remainder below the types' count fits unsigned int
    const unsigned int type = (unsigned int)(draw % PEAKS_TEST_TYPES);
    // a remainder below 3, plus one, fits unsigned int
    const unsigned int small = 1u + (unsigned int)((draw >> 8u) % 3ULL);
    const unsigned int middle = limbs / 2u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = residual, .bytes = limbs * EMBED_SIZEOF(unsigned int), .val = 0);
    if (type == 1u)
    {
        residual[0] = small;
    }
    else if (type == 2u)
    {
        for (unsigned int limb = 1u; limb < limbs; limb += 1u)
        {
            residual[limb] = 0xFFFFFFFFu;
        }
        residual[0] = 0u - small;
    }
    else if (type == 3u)
    {
        residual[middle] = small;
    }
    else if (type == 4u)
    {
        residual[middle] = 1u;
        residual[0] = small;
    }
    else if (type == 5u)
    {
        residual[0] = small;
        // the high half of the draw, shifted down, is below 2^32
        residual[limbs - 1u] = 0x80000000u | (unsigned int)(draw >> 32u);
    }
}

static void peaks_test_exact(const unsigned int *residual, unsigned int limbs, OriorExactInteger *value)
{
    orior_exact_zero(value);
    const unsigned int negative = residual[limbs - 1u] >> 31u;
    unsigned int carry = negative;
    unsigned int any = 0u;
    for (unsigned int limb = 0u; limb < limbs; limb += 1u)
    {
        const unsigned int flipped = (negative != 0u) ? ~residual[limb] : residual[limb];
        const unsigned int sum = flipped + carry;
        carry = ((carry != 0u) && (sum == 0u)) ? 1u : 0u;
        value->limb[limb] = sum;
        any |= sum;
    }
    value->sign = (any == 0u) ? 0 : ((negative != 0u) ? -1 : 1);
}

static unsigned int peaks_test_expected(const PeaksTestField *field, unsigned int *voxels)
{
    const unsigned int plane = field->height * field->width;
    // each extent is below 2^31 in this test. Each widens to long long exactly
    const long long extent[3] = {(long long)field->depth, (long long)field->height, (long long)field->width};
    unsigned int count = 0u;
    for (unsigned int voxel = 0u; voxel < field->voxels; voxel += 1u)
    {
        // each coordinate is below its extent. Each widens to long long exactly
        const long long place[3] = {(long long)(voxel / plane), (long long)((voxel % plane) / field->width),
                                    (long long)(voxel % field->width)};
        int peak = (field->values[voxel].sign > 0);
        for (long long dz = -1LL; peak && (dz <= 1LL); dz += 1LL)
        {
            for (long long dy = -1LL; peak && (dy <= 1LL); dy += 1LL)
            {
                for (long long dx = -1LL; peak && (dx <= 1LL); dx += 1LL)
                {
                    const long long z = place[0] + dz;
                    const long long y = place[1] + dy;
                    const long long x = place[2] + dx;
                    const int inside = ((dz != 0LL) || (dy != 0LL) || (dx != 0LL)) && (z >= 0LL) && (z < extent[0]) &&
                                       (y >= 0LL) && (y < extent[1]) && (x >= 0LL) && (x < extent[2]);
                    // an inside neighbor's index is below the field's voxel count, which fits unsigned int
                    const unsigned int other = inside ? (unsigned int)((((z * extent[1]) + y) * extent[2]) + x) : 0u;
                    const int order = inside ? orior_exact_compare(&field->values[other], &field->values[voxel]) : -1;
                    peak = (order < 0) || ((order == 0) && (other > voxel));
                }
            }
        }
        if (peak)
        {
            voxels[count] = voxel;
            count += 1u;
        }
    }
    return count;
}

static int peaks_test_counted(long found, unsigned int expected)
{
    // a count that is not an error is not negative. It re-signs to unsigned long long exactly
    return (found >= 0L) && ((unsigned long long)found == expected);
}

static int peaks_test_reserve(PeaksTestField *field, unsigned int depth, unsigned int height, unsigned int width,
                              unsigned int limbs)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = field, .bytes = EMBED_SIZEOF(*field), .val = 0);
    field->depth = depth;
    field->height = height;
    field->width = width;
    field->voxels = depth * height * width;
    field->limbs = limbs;
    // The field's cells last past this call until peaks_test_release. No call below the caller holds that life: the
    // persistent tier
    field->residual =
        (unsigned int *)platform_cell_taken(((embed_word)field->voxels * limbs + 1u) * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    field->values =
        (OriorExactInteger *)platform_cell_taken(((embed_word)field->voxels + 1u) * EMBED_SIZEOF(OriorExactInteger),
                                                 platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    field->expected = (unsigned int *)platform_cell_taken(((embed_word)field->voxels + 1u) * EMBED_SIZEOF(unsigned int),
                                                          platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    return (field->residual != EMBED_NULL) && (field->values != EMBED_NULL) && (field->expected != EMBED_NULL);
}

static void peaks_test_release(PeaksTestField *field)
{
    platform_cell_released(field->residual, platform_place_g_program_owner);
    platform_cell_released(field->values, platform_place_g_program_owner);
    platform_cell_released(field->expected, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = field, .bytes = EMBED_SIZEOF(*field), .val = 0);
}

static void peaks_test_prove(SimResults *results, PeaksTestField *field, const char *name)
{
    const unsigned int limbs = field->limbs;
    for (unsigned int voxel = 0u; voxel < field->voxels; voxel += 1u)
    {
        peaks_test_exact(&field->residual[(embed_word)voxel * limbs], limbs, &field->values[voxel]);
    }
    field->expected_count = peaks_test_expected(field, field->expected);
    const embed_word bytes = (embed_word)field->voxels * limbs * EMBED_SIZEOF(unsigned int);
    unsigned int *device = EMBED_NULL;
    int ok = sim_status_check(results,
                              !platform_device_room_taken(bytes, platform_place_g_program_owner, 1, (void **)&device),
                              "the residual is allocated on the device") &&
             sim_status_check(results, !platform_device_crossed_into(device, field->residual, bytes),
                              "the residual reaches the device");
    unsigned int *const voxels =
        (unsigned int *)platform_cell_taken(((embed_word)field->expected_count + 1u) * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const levels = (unsigned int *)platform_cell_taken(
        ((embed_word)field->expected_count * limbs + 1u) * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner,
        PLATFORM_TIER_TEMPORARY);
    ok = ok && (voxels != EMBED_NULL) && (levels != EMBED_NULL);
    PeaksRequest request = {device, field->depth, field->height, field->width, limbs, 0u, EMBED_NULL, EMBED_NULL};
    const long counted = ok ? peaks_find(&request) : PEAKS_ERROR;
    sim_check(results, peaks_test_counted(counted, field->expected_count),
              "a capacity of none returns the count and writes nothing");
    request.capacity = (field->expected_count != 0u) ? (field->expected_count - 1u) : 0u;
    request.voxels = voxels;
    request.levels = levels;
    const long short_of_capacity = ok ? peaks_find(&request) : PEAKS_ERROR;
    sim_check(results, peaks_test_counted(short_of_capacity, field->expected_count),
              "a capacity one short returns the count");
    request.capacity = field->expected_count;
    const long found = ok ? peaks_find(&request) : PEAKS_ERROR;
    int agree = peaks_test_counted(found, field->expected_count);
    for (unsigned int point = 0u; agree && (point < field->expected_count); point += 1u)
    {
        const unsigned int voxel = field->expected[point];
        agree =
            (voxels[point] == voxel) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &levels[(embed_word)point * limbs],
                                                    .other = &field->residual[(embed_word)voxel * limbs],
                                                    .bytes = limbs * EMBED_SIZEOF(unsigned int)) == 0);
    }
    sim_check(results, agree, name);
    mmgr_line_put(&results->line, "  ");
    mmgr_line_put(&results->line, name);
    mmgr_line_put(&results->line, ": ");
    mmgr_line_decimal(&results->line, limbs, 1u);
    mmgr_line_put(&results->line, " limbs, ");
    mmgr_line_decimal(&results->line, field->depth, 1u);
    mmgr_line_ch(&results->line, 'x');
    mmgr_line_decimal(&results->line, field->height, 1u);
    mmgr_line_ch(&results->line, 'x');
    mmgr_line_decimal(&results->line, field->width, 1u);
    mmgr_line_put(&results->line, ", ");
    mmgr_line_decimal(&results->line, field->expected_count, 1u);
    mmgr_line_put(&results->line, " points on the host, ");
    // an error is -1 and is displayed as the widest word, never as a count
    mmgr_line_decimal(&results->line, (found >= 0L) ? (unsigned long long)found : ~0ULL, 1u);
    mmgr_line_put(&results->line, " on the device\n");
    sim_flush(results);
    platform_cell_released(voxels, platform_place_g_program_owner);
    platform_cell_released(levels, platform_place_g_program_owner);
    platform_device_given(device, platform_place_g_program_owner);
}

static void peaks_test_hessians(SimResults *results, unsigned int width_at)
{
    const unsigned int limbs = PEAKS_TEST_WIDTH[width_at];
    for (unsigned int extent = 0u; extent < PEAKS_TEST_EXTENTS; extent += 1u)
    {
        PeaksTestField field;
        const int ok = peaks_test_reserve(&field, PEAKS_TEST_EXTENT[extent][0], PEAKS_TEST_EXTENT[extent][1],
                                          PEAKS_TEST_EXTENT[extent][2], limbs);
        sim_check(results, ok, "the field is allocated on the host");
        const unsigned long long key = 0x7EA45ULL + ((unsigned long long)width_at * PEAKS_TEST_EXTENTS) + extent;
        for (unsigned int voxel = 0u; ok && (voxel < field.voxels); voxel += 1u)
        {
            peaks_test_value(key, voxel, limbs, &field.residual[(embed_word)voxel * limbs]);
        }
        if (ok)
        {
            peaks_test_prove(results, &field, "the device's points are the host's, voxel and level, on a mixed field");
        }
        peaks_test_release(&field);
    }
}

static void peaks_test_uniform(SimResults *results, unsigned int limbs, unsigned int low, unsigned int high,
                               unsigned int points, const char *name)
{
    PeaksTestField field;
    const int ok = peaks_test_reserve(&field, 5u, 7u, 9u, limbs);
    sim_check(results, ok, "the uniform field is allocated on the host");
    for (unsigned int voxel = 0u; ok && (voxel < field.voxels); voxel += 1u)
    {
        unsigned int *const residual = &field.residual[(embed_word)voxel * limbs];
        for (unsigned int limb = 0u; limb < limbs; limb += 1u)
        {
            residual[limb] = high;
        }
        residual[0] = low;
    }
    if (ok)
    {
        peaks_test_prove(results, &field, name);
        sim_check(results, (field.expected_count == points) && ((points == 0u) || (field.expected[0] == 0u)), name);
    }
    peaks_test_release(&field);
}

static void peaks_test_errors(SimResults *results)
{
    unsigned int *device = EMBED_NULL;
    const int ok = sim_status_check(results,
                                    !platform_device_room_taken(PEAKS_TEST_LIMBS_MAX * EMBED_SIZEOF(unsigned int),
                                                                platform_place_g_program_owner, 1, (void **)&device),
                                    "one voxel is allocated on the device");
    const PeaksRequest none = {EMBED_NULL, 1u, 1u, 1u, 1u, 0u, EMBED_NULL, EMBED_NULL};
    const PeaksRequest flat = {device, 0u, 1u, 1u, 1u, 0u, EMBED_NULL, EMBED_NULL};
    const PeaksRequest narrow = {device, 1u, 1u, 1u, 0u, 0u, EMBED_NULL, EMBED_NULL};
    const PeaksRequest unplaced = {device, 1u, 1u, 1u, 1u, 1u, EMBED_NULL, EMBED_NULL};
    sim_check(results, peaks_find(EMBED_NULL) == PEAKS_ERROR, "no request errors");
    sim_check(results, peaks_find(&none) == PEAKS_ERROR, "no residual errors");
    sim_check(results, ok && (peaks_find(&flat) == PEAKS_ERROR), "an empty extent errors");
    sim_check(results, ok && (peaks_find(&narrow) == PEAKS_ERROR), "a width of no limbs errors");
    sim_check(results, ok && (peaks_find(&unplaced) == PEAKS_ERROR), "a capacity with nowhere to write errors");
    platform_device_given(device, platform_place_g_program_owner);
}

int program_main(int count, char **arguments)
{
    char line_buffer[SIM_LINE_CAPACITY];
    SimResults results;
    sim_open(&results, line_buffer);
    const int admitted = sim_job_submit(&results, "peaks_test", count, arguments, PEAKS_TEST_DECLARED);
    for (unsigned int width_at = 0u; (admitted != 0) && (width_at < PEAKS_TEST_WIDTHS); width_at += 1u)
    {
        const unsigned int limbs = PEAKS_TEST_WIDTH[width_at];
        peaks_test_hessians(&results, width_at);
        peaks_test_uniform(&results, limbs, 1u, 0u, 1u, "a flat positive field gives one point, the first voxel");
        peaks_test_uniform(&results, limbs, 0xFFFFFFFFu, 0xFFFFFFFFu, 0u, "a field of -1 gives no point");
        peaks_test_uniform(&results, limbs, 0u, 0u, 0u, "a field of zeros gives no point");
    }
    if (admitted != 0)
    {
        peaks_test_errors(&results);
    }
    return sim_close(&results, "peaks test");
}

// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
//
// The scan's hessian, faces and drift (cell_tracking/src/peaks/hessian and cell_tracking/src/scan/drift).
//
// The test takes every voxel of a drawn exact residual as a point, in descending order. It compares the device's six
// second differences with the exact integer library's at 1, 9, 10 and 12 limbs. The fields mix zeros, small and
// half-width values of both signs, and the max and least values each width represents. Each point's faces are the
// host's, and a difference whose axes meet a face is zero. The device packs the frame's positive set. The set and its
// count are the host's, bit for bit.
//
// The drift's weights are sigma squared, and sigma is the voxel's size over the sizes' greatest common divisor. For
// voxel_pm 1625000, 406250, 406250 they are 16, 1, 1. The engine's drift on the device (shift_agreement_run) equals its
// host oracle (shift_agreement_host). They agree in lag, agreement, padding and every count, frame after frame as the
// scan calls it. Both find a drawn set's known shift.
//
// Malformed requests error. The test is one job on the device's tessera daemon, submitted before its first device work.
#include "base/exact_types/integers/exact_integer.h"
#include "platform/platform.h"
#include "../../../../../src/cu/engine/analysis/shift_agreement/shift_agreement.h"
#include "drift.h"
#include "hessian.h"
#include "sim.h"

#include "platform/platform_device.h"
#include "memoria_operor/memoria_operor.h"

#define HESSIAN_TEST_EXTENTS 5u

#define HESSIAN_TEST_WIDTHS 4u

#define HESSIAN_TEST_LIMBS_MAX 12u

#define HESSIAN_TEST_TYPES 8ULL

#define HESSIAN_TEST_VOXELS_MAX (16u * 32u * 32u)

#define HESSIAN_TEST_CHAINS 5u

#define HESSIAN_TEST_FRAMES 4u

#define HESSIAN_TEST_DENSITIES 8ULL

static_assert(ORIOR_EXACT_LIMBS > HESSIAN_TEST_LIMBS_MAX,
              "hessian_test: the exact integer must fit the widest difference, one limb past the widest residual");

static const unsigned int HESSIAN_TEST_EXTENT[HESSIAN_TEST_EXTENTS][3] = {
    {6u, 10u, 12u}, {1u, 1u, 1u}, {3u, 1u, 7u}, {2u, 5u, 3u}, {16u, 32u, 32u}};

static const unsigned int HESSIAN_TEST_WIDTH[HESSIAN_TEST_WIDTHS] = {1u, 9u, 10u, HESSIAN_TEST_LIMBS_MAX};

static const unsigned int HESSIAN_TEST_CHAIN[HESSIAN_TEST_CHAINS][3] = {
    {8u, 16u, 16u}, {5u, 7u, 8u}, {1u, 1u, 1u}, {3u, 1u, 7u}, {16u, 32u, 32u}};

static const unsigned long long HESSIAN_TEST_DENSITY[HESSIAN_TEST_FRAMES] = {3ULL, 1ULL, 5ULL, 0ULL};

typedef struct
{
    unsigned int depth;
    unsigned int height;
    unsigned int width;
    unsigned int voxels;
    unsigned int limbs;
    unsigned int *residual;
    OriorExactInteger *values;
} HessianTestField;

static void hessian_test_value(unsigned long long key, unsigned long long voxel, unsigned int limbs,
                               unsigned int *residual)
{
    const unsigned long long draw = sim_draw(key, voxel);
    // a remainder below the types' count fits unsigned int
    const unsigned int type = (unsigned int)(draw % HESSIAN_TEST_TYPES);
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
    else if (type == 6u)
    {
        for (unsigned int limb = 0u; limb < limbs; limb += 1u)
        {
            residual[limb] = 0xFFFFFFFFu;
        }
        residual[limbs - 1u] = 0x7FFFFFFFu;
    }
    else if (type == 7u)
    {
        residual[limbs - 1u] = 0x80000000u;
    }
}

static void hessian_test_exact(const unsigned int *words, unsigned int limbs, OriorExactInteger *value)
{
    orior_exact_zero(value);
    const unsigned int negative = words[limbs - 1u] >> 31u;
    unsigned int carry = negative;
    unsigned int any = 0u;
    for (unsigned int limb = 0u; limb < limbs; limb += 1u)
    {
        const unsigned int flipped = (negative != 0u) ? ~words[limb] : words[limb];
        const unsigned int sum = flipped + carry;
        carry = ((carry != 0u) && (sum == 0u)) ? 1u : 0u;
        value->limb[limb] = sum;
        any |= sum;
    }
    value->sign = (any == 0u) ? 0 : ((negative != 0u) ? -1 : 1);
}

static unsigned int hessian_test_faces(const HessianTestField *field, unsigned int voxel)
{
    const unsigned int plane = field->height * field->width;
    const unsigned int place[3] = {voxel / plane, (voxel % plane) / field->width, voxel % field->width};
    const unsigned int extent[3] = {field->depth, field->height, field->width};
    const unsigned int low[3] = {HESSIAN_FACE_Z_LOW, HESSIAN_FACE_Y_LOW, HESSIAN_FACE_X_LOW};
    const unsigned int high[3] = {HESSIAN_FACE_Z_HIGH, HESSIAN_FACE_Y_HIGH, HESSIAN_FACE_X_HIGH};
    unsigned int faces = 0u;
    for (unsigned int axis = 0u; axis < 3u; axis += 1u)
    {
        faces |= (place[axis] == 0u) ? low[axis] : 0u;
        faces |= ((place[axis] + 1u) == extent[axis]) ? high[axis] : 0u;
    }
    return faces;
}

// the host's difference at a voxel, through the exact integer library. Returns 1 where the library defines it, 0 where
// a face makes it undefined, and -1 where the library could not represent it
static int hessian_test_expected(const HessianTestField *field, unsigned int voxel, unsigned int entry,
                                 unsigned int faces, OriorExactInteger *sum)
{
    const unsigned int axis_faces[3] = {HESSIAN_FACE_Z_LOW | HESSIAN_FACE_Z_HIGH,
                                        HESSIAN_FACE_Y_LOW | HESSIAN_FACE_Y_HIGH,
                                        HESSIAN_FACE_X_LOW | HESSIAN_FACE_X_HIGH};
    const unsigned int pairs[HESSIAN_ENTRIES][2] = {{0u, 0u}, {1u, 1u}, {2u, 2u}, {0u, 1u}, {0u, 2u}, {1u, 2u}};
    const unsigned int first = pairs[entry][0];
    const unsigned int second = pairs[entry][1];
    orior_exact_zero(sum);
    if (((faces & axis_faces[first]) != 0u) || ((faces & axis_faces[second]) != 0u))
    {
        return 0;
    }
    const unsigned int stride[3] = {field->height * field->width, field->width, 1u};
    const OriorExactInteger *const values = field->values;
    int ok = 1;
    if (first == second)
    {
        const unsigned int step = stride[first];
        ok = (orior_exact_add(&values[voxel + step], &values[voxel - step], sum) == ORIOR_EXACT_OK) &&
             (orior_exact_subtract(sum, &values[voxel], sum) == ORIOR_EXACT_OK) &&
             (orior_exact_subtract(sum, &values[voxel], sum) == ORIOR_EXACT_OK);
    }
    else
    {
        const unsigned int one = stride[first];
        const unsigned int other = stride[second];
        ok = (orior_exact_subtract(&values[(voxel + one) + other], &values[(voxel + one) - other], sum) ==
              ORIOR_EXACT_OK) &&
             (orior_exact_subtract(sum, &values[(voxel - one) + other], sum) == ORIOR_EXACT_OK) &&
             (orior_exact_add(sum, &values[(voxel - one) - other], sum) == ORIOR_EXACT_OK);
    }
    return (ok != 0) ? 1 : -1;
}

static int hessian_test_reserve(HessianTestField *field, unsigned int depth, unsigned int height, unsigned int width,
                                unsigned int limbs)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = field, .bytes = EMBED_SIZEOF(*field), .val = 0);
    field->depth = depth;
    field->height = height;
    field->width = width;
    field->voxels = depth * height * width;
    field->limbs = limbs;
    // The field's cells last past this call until hessian_test_release. No call below the caller holds that life:
    // the persistent tier
    field->residual =
        (unsigned int *)platform_cell_taken(((embed_word)field->voxels * limbs + 1u) * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    field->values =
        (OriorExactInteger *)platform_cell_taken(((embed_word)field->voxels + 1u) * EMBED_SIZEOF(OriorExactInteger),
                                                 platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    return (field->residual != EMBED_NULL) && (field->values != EMBED_NULL);
}

static void hessian_test_release(HessianTestField *field)
{
    platform_cell_released(field->residual, platform_place_g_program_owner);
    platform_cell_released(field->values, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = field, .bytes = EMBED_SIZEOF(*field), .val = 0);
}

static void hessian_test_prove(SimResults *results, HessianTestField *field)
{
    const unsigned int limbs = field->limbs;
    const unsigned int wide = limbs + 1u;
    const unsigned int voxels = field->voxels;
    for (unsigned int voxel = 0u; voxel < voxels; voxel += 1u)
    {
        hessian_test_exact(&field->residual[(embed_word)voxel * limbs], limbs, &field->values[voxel]);
    }
    const embed_word bytes = (embed_word)voxels * limbs * EMBED_SIZEOF(unsigned int);
    const embed_word words = (embed_word)DRIFT_WORDS(voxels);
    unsigned int *device = EMBED_NULL;
    int ok = sim_status_check(results,
                              !platform_device_room_taken(bytes, platform_place_g_program_owner, 1, (void **)&device),
                              "the residual is allocated on the device") &&
             sim_status_check(results, !platform_device_crossed_into(device, field->residual, bytes),
                              "the residual reaches the device");
    unsigned int *const points =
        (unsigned int *)platform_cell_taken(((embed_word)voxels + 1u) * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const faces =
        (unsigned int *)platform_cell_taken(((embed_word)voxels + 1u) * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const differences = (unsigned int *)platform_cell_taken(
        (((embed_word)voxels * HESSIAN_ENTRIES * wide) + 1u) * EMBED_SIZEOF(unsigned int),
        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long *const packed = (unsigned long long *)platform_cell_taken(
        (words + 1u) * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long *const expected = (unsigned long long *)platform_cell_cleared(
        words + 1u, EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    ok = ok && (points != EMBED_NULL) && (faces != EMBED_NULL) && (differences != EMBED_NULL) &&
         (packed != EMBED_NULL) && (expected != EMBED_NULL);
    sim_check(results, ok, "the points and their records are allocated on the host");
    for (unsigned int point = 0u; ok && (point < voxels); point += 1u)
    {
        points[point] = voxels - 1u - point;
    }
    const HessianRequest request = {device, field->depth, field->height, field->width, limbs,
                                    voxels, points,       faces,         differences};
    const long found = ok ? hessian_find(&request) : HESSIAN_ERROR;
    // a count that is not an error is not negative. It re-signs to unsigned long long exactly
    const int counted = (found >= 0L) && ((unsigned long long)found == voxels);
    sim_check(results, counted, "the hessian answers for every point");
    int faces_agree = counted;
    int differences_agree = counted;
    unsigned long long defined = 0ULL;
    unsigned long long faced = 0ULL;
    for (unsigned int point = 0u; counted && (point < voxels); point += 1u)
    {
        const unsigned int voxel = points[point];
        const unsigned int expected_faces = hessian_test_faces(field, voxel);
        faces_agree = faces_agree && (faces[point] == expected_faces);
        faced += (expected_faces != 0u) ? 1ULL : 0ULL;
        for (unsigned int entry = 0u; entry < HESSIAN_ENTRIES; entry += 1u)
        {
            const unsigned int *const difference = &differences[(((embed_word)point * HESSIAN_ENTRIES) + entry) * wide];
            OriorExactInteger want;
            OriorExactInteger got;
            const int is_defined = hessian_test_expected(field, voxel, entry, expected_faces, &want);
            hessian_test_exact(difference, wide, &got);
            differences_agree = differences_agree && (is_defined >= 0) &&
                                ((is_defined > 0) ? (orior_exact_compare(&got, &want) == 0) : (got.sign == 0));
            defined += (is_defined > 0) ? 1ULL : 0ULL;
        }
    }
    sim_check(results, faces_agree, "each point's faces are the host's");
    sim_check(results, differences_agree,
              "each defined difference is the exact integer library's, and each undefined one is zero");
    unsigned long long positive_count = 0ULL;
    for (unsigned int voxel = 0u; voxel < voxels; voxel += 1u)
    {
        const int positive = (field->values[voxel].sign > 0);
        expected[voxel / 64u] |= (positive != 0) ? (1ULL << (voxel % 64u)) : 0ULL;
        positive_count += (positive != 0) ? 1ULL : 0ULL;
    }
    const DriftPositiveRequest pack = {device, field->depth, field->height, field->width, limbs, packed};
    const long positives = ok ? drift_positive(&pack) : DRIFT_ERROR;
    // a count that is not an error is not negative. It re-signs to unsigned long long exactly
    const int packed_alike = (positives >= 0L) && ((unsigned long long)positives == positive_count) &&
                             (EMBED_CALL(memor.cmp, MemoriaCfg, .src = packed, .other = expected,
                                         .bytes = words * EMBED_SIZEOF(unsigned long long)) == 0);
    sim_check(results, packed_alike, "the positive set packed on the device is the host's, with its count");
    mmgr_line_put(&results->line, "  ");
    mmgr_line_decimal(&results->line, limbs, 1u);
    mmgr_line_put(&results->line, " limbs, ");
    mmgr_line_decimal(&results->line, field->depth, 1u);
    mmgr_line_ch(&results->line, 'x');
    mmgr_line_decimal(&results->line, field->height, 1u);
    mmgr_line_ch(&results->line, 'x');
    mmgr_line_decimal(&results->line, field->width, 1u);
    mmgr_line_put(&results->line, ": ");
    mmgr_line_decimal(&results->line, defined, 1u);
    mmgr_line_put(&results->line, " of ");
    mmgr_line_decimal(&results->line, (unsigned long long)voxels * HESSIAN_ENTRIES, 1u);
    mmgr_line_put(&results->line, " differences defined, ");
    mmgr_line_decimal(&results->line, faced, 1u);
    mmgr_line_put(&results->line, " points on a face, ");
    mmgr_line_decimal(&results->line, positive_count, 1u);
    mmgr_line_put(&results->line, " positive voxels; ");
    mmgr_line_put(&results->line, (counted && faces_agree && differences_agree && packed_alike) ? "all the host's\n"
                                                                                                : "NOT the host's\n");
    sim_flush(results);
    platform_cell_released(points, platform_place_g_program_owner);
    platform_cell_released(faces, platform_place_g_program_owner);
    platform_cell_released(differences, platform_place_g_program_owner);
    platform_cell_released(packed, platform_place_g_program_owner);
    platform_cell_released(expected, platform_place_g_program_owner);
    platform_device_given(device, platform_place_g_program_owner);
}

static void hessian_test_fields(SimResults *results, unsigned int width_at)
{
    const unsigned int limbs = HESSIAN_TEST_WIDTH[width_at];
    for (unsigned int extent = 0u; extent < HESSIAN_TEST_EXTENTS; extent += 1u)
    {
        HessianTestField field;
        const int ok = hessian_test_reserve(&field, HESSIAN_TEST_EXTENT[extent][0], HESSIAN_TEST_EXTENT[extent][1],
                                            HESSIAN_TEST_EXTENT[extent][2], limbs);
        sim_check(results, ok, "the field is allocated on the host");
        const unsigned long long key = 0x5EA9EULL + ((unsigned long long)width_at * HESSIAN_TEST_EXTENTS) + extent;
        for (unsigned int voxel = 0u; ok && (voxel < field.voxels); voxel += 1u)
        {
            hessian_test_value(key, voxel, limbs, &field.residual[(embed_word)voxel * limbs]);
        }
        if (ok)
        {
            hessian_test_prove(results, &field);
        }
        hessian_test_release(&field);
    }
}

static void hessian_test_draw_set(unsigned long long key, unsigned int voxels, unsigned long long density,
                                  unsigned long long *set)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = set,
               .bytes = (embed_word)DRIFT_WORDS(voxels) * EMBED_SIZEOF(unsigned long long), .val = 0);
    for (unsigned int voxel = 0u; voxel < voxels; voxel += 1u)
    {
        set[voxel / 64u] |=
            ((sim_draw(key, voxel) % HESSIAN_TEST_DENSITIES) < density) ? (1ULL << (voxel % 64u)) : 0ULL;
    }
}

static embed_word hessian_test_padded_total(const unsigned int extents[3])
{
    embed_word total = 1u;
    for (unsigned int axis = 0u; axis < 3u; axis += 1u)
    {
        embed_word power = 1u;
        while (power < ((2u * (embed_word)extents[axis]) - 1u))
        {
            power <<= 1u;
        }
        total *= power;
    }
    return total;
}

// the device's drift and the host's on one pair, compared whole. The device's lag goes in `lag`
static int hessian_test_agree(const unsigned int extents[3], const unsigned int weights[3],
                              const unsigned long long *before, const unsigned long long *after, int lag[3])
{
    const embed_word total = hessian_test_padded_total(extents);
    unsigned int *const device_counts = (unsigned int *)platform_cell_taken(
        (total + 1u) * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const host_counts = (unsigned int *)platform_cell_taken(
        (total + 1u) * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    ShiftAgreementRequest device;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &device, .bytes = EMBED_SIZEOF(device), .val = 0);
    device.axes = 3u;
    for (unsigned int axis = 0u; axis < 3u; axis += 1u)
    {
        device.extents[axis] = extents[axis];
        device.weights[axis] = weights[axis];
    }
    device.before = before;
    device.after = after;
    device.counts = device_counts;
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    device.error = &error;
    ShiftAgreementRequest host = device;
    host.counts = host_counts;
    const int ran = (device_counts != EMBED_NULL) && (host_counts != EMBED_NULL) &&
                    (shift_agreement_run(&device) == 0L) && (shift_agreement_host(&host) == 0L);
    const int agree = ran &&
                      (EMBED_CALL(memor.cmp, MemoriaCfg, .src = device.lag, .other = host.lag,
                                  .bytes = EMBED_SIZEOF(device.lag)) == 0) &&
                      (device.agreement == host.agreement) &&
                      (EMBED_CALL(memor.cmp, MemoriaCfg, .src = device.padded, .other = host.padded,
                                  .bytes = EMBED_SIZEOF(device.padded)) == 0) &&
                      (EMBED_CALL(memor.cmp, MemoriaCfg, .src = device_counts, .other = host_counts,
                                  .bytes = total * EMBED_SIZEOF(unsigned int)) == 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = lag, .src = device.lag, .bytes = 3u * EMBED_SIZEOF(int));
    platform_cell_released(device_counts, platform_place_g_program_owner);
    platform_cell_released(host_counts, platform_place_g_program_owner);
    return agree;
}

static void hessian_test_chains(SimResults *results)
{
    const unsigned int weights[3] = {16u, 1u, 1u};
    const embed_word words = (embed_word)DRIFT_WORDS(HESSIAN_TEST_VOXELS_MAX);
    unsigned long long *const frames = (unsigned long long *)platform_cell_taken(
        ((HESSIAN_TEST_FRAMES * words) + 1u) * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner,
        PLATFORM_TIER_TEMPORARY);
    sim_check(results, frames != EMBED_NULL, "the drawn frames are allocated on the host");
    unsigned long long pairs = 0ULL;
    unsigned long long agreed = 0ULL;
    for (unsigned int chain = 0u; (frames != EMBED_NULL) && (chain < HESSIAN_TEST_CHAINS); chain += 1u)
    {
        const unsigned int *const extents = HESSIAN_TEST_CHAIN[chain];
        const unsigned int voxels = extents[0] * extents[1] * extents[2];
        for (unsigned int frame = 0u; frame < HESSIAN_TEST_FRAMES; frame += 1u)
        {
            hessian_test_draw_set(0xD41F7ULL + ((unsigned long long)chain * HESSIAN_TEST_FRAMES) + frame, voxels,
                                  HESSIAN_TEST_DENSITY[frame], &frames[(embed_word)frame * words]);
        }
        for (unsigned int frame = 1u; frame < HESSIAN_TEST_FRAMES; frame += 1u)
        {
            int lag[3];
            const int agree = hessian_test_agree(extents, weights, &frames[(embed_word)(frame - 1u) * words],
                                                 &frames[(embed_word)frame * words], lag);
            pairs += 1ULL;
            agreed += (agree != 0) ? 1ULL : 0ULL;
            sim_check(results, agree, "the device's drift is the host's, frame after frame as the scan calls it");
        }
    }
    const unsigned int other_weights[3] = {9u, 4u, 25u};
    const unsigned int *const extents = HESSIAN_TEST_CHAIN[0];
    int lag[3];
    const int weighed =
        (frames != EMBED_NULL) && hessian_test_agree(extents, other_weights, &frames[0], &frames[words], lag);
    sim_check(results, weighed, "the device's drift is the host's under weights 9, 4, 25");
    pairs += 1ULL;
    agreed += (weighed != 0) ? 1ULL : 0ULL;
    mmgr_line_put(&results->line,
                  "  the drift on the device is the host's in lag, agreement, padding and every count on ");
    mmgr_line_decimal(&results->line, agreed, 1u);
    mmgr_line_put(&results->line, " of ");
    mmgr_line_decimal(&results->line, pairs, 1u);
    mmgr_line_put(&results->line, " frame pairs\n");
    sim_flush(results);
    platform_cell_released(frames, platform_place_g_program_owner);
}

static void hessian_test_known_shift(SimResults *results)
{
    const unsigned int extents[3] = {8u, 16u, 16u};
    const int shift[3] = {1, -2, 3};
    const unsigned int weights[3] = {16u, 1u, 1u};
    const unsigned int voxels = extents[0] * extents[1] * extents[2];
    const embed_word words = (embed_word)DRIFT_WORDS(voxels);
    unsigned long long *const before = (unsigned long long *)platform_cell_taken(
        (words + 1u) * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long *const after = (unsigned long long *)platform_cell_cleared(
        words + 1u, EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int ok = (before != EMBED_NULL) && (after != EMBED_NULL);
    sim_check(results, ok, "the shifted sets are allocated on the host");
    if (ok)
    {
        hessian_test_draw_set(0x5A1F7ULL, voxels, 2ULL, before);
    }
    const unsigned int plane = extents[1] * extents[2];
    for (unsigned int voxel = 0u; ok && (voxel < voxels); voxel += 1u)
    {
        // each coordinate is below its extent, below 2^31. Each widens to long long exactly
        const long long place[3] = {(long long)(voxel / plane), (long long)((voxel % plane) / extents[2]),
                                    (long long)(voxel % extents[2])};
        const long long moved[3] = {place[0] + shift[0], place[1] + shift[1], place[2] + shift[2]};
        const int inside = (moved[0] >= 0LL) && (moved[0] < (long long)extents[0]) && (moved[1] >= 0LL) &&
                           (moved[1] < (long long)extents[1]) && (moved[2] >= 0LL) &&
                           (moved[2] < (long long)extents[2]);
        const int set = (before[voxel / 64u] >> (voxel % 64u)) & 1ULL;
        // an inside place's index is below the voxels. It narrows to unsigned int exactly
        const unsigned int to =
            inside ? (unsigned int)((((moved[0] * extents[1]) + moved[1]) * extents[2]) + moved[2]) : 0u;
        after[to / 64u] |= (inside && set) ? (1ULL << (to % 64u)) : 0ULL;
    }
    int lag[3] = {0, 0, 0};
    const int agree = ok && hessian_test_agree(extents, weights, before, after, lag);
    sim_check(results, agree, "the device's drift is the host's on a shifted set");
    const int found = agree && (lag[0] == shift[0]) && (lag[1] == shift[1]) && (lag[2] == shift[2]);
    sim_check(results, found, "the drift carries a set onto its copy shifted by 1, -2, 3 with the lag 1, -2, 3");
    mmgr_line_put(&results->line, "  a set shifted by 1, -2, 3 is found at the lag ");
    mmgr_line_decimal_signed(&results->line, lag[0]);
    mmgr_line_put(&results->line, ", ");
    mmgr_line_decimal_signed(&results->line, lag[1]);
    mmgr_line_put(&results->line, ", ");
    mmgr_line_decimal_signed(&results->line, lag[2]);
    mmgr_line_ch(&results->line, '\n');
    sim_flush(results);
    platform_cell_released(before, platform_place_g_program_owner);
    platform_cell_released(after, platform_place_g_program_owner);
}

// The engine's drift retains its last transform. It uses the transform again when the next pair's first set is the last
// pair's second. Here the extents change while the padding and the word count stay the same
static void hessian_test_retained(SimResults *results)
{
    const unsigned int first[3] = {5u, 7u, 8u};
    const unsigned int second[3] = {6u, 6u, 8u};
    const unsigned int weights[3] = {16u, 1u, 1u};
    const unsigned int voxels = second[0] * second[1] * second[2];
    const embed_word words = (embed_word)DRIFT_WORDS(voxels);
    unsigned long long *const sets =
        (unsigned long long *)platform_cell_taken(((3u * words) + 1u) * EMBED_SIZEOF(unsigned long long),
                                                  platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const int ok = (sets != EMBED_NULL) && (DRIFT_WORDS(first[0] * first[1] * first[2]) == words);
    sim_check(results, ok, "the retained sets are allocated on the host, with one word count for both extents");
    if (ok)
    {
        hessian_test_draw_set(0x6E97ULL, first[0] * first[1] * first[2], 3ULL, &sets[0]);
        hessian_test_draw_set(0x6E98ULL, first[0] * first[1] * first[2], 3ULL, &sets[words]);
        hessian_test_draw_set(0x6E99ULL, voxels, 3ULL, &sets[2u * words]);
    }
    int lag[3];
    const int earlier = ok && hessian_test_agree(first, weights, &sets[0], &sets[words], lag);
    const int later = ok && hessian_test_agree(second, weights, &sets[words], &sets[2u * words], lag);
    sim_check(results, earlier, "the device's drift is the host's on 5x7x8");
    sim_check(results, later,
              "the device's drift is the host's on 6x6x8 right after 5x7x8, the first set the last pair's second");
    mmgr_line_put(&results->line, "  extents 5x7x8 then 6x6x8, one padding and one word count: the device is ");
    mmgr_line_put(&results->line, (earlier != 0) ? "the host's" : "NOT the host's");
    mmgr_line_put(&results->line, ", then ");
    mmgr_line_put(&results->line, (later != 0) ? "the host's\n" : "NOT the host's\n");
    sim_flush(results);
    platform_cell_released(sets, platform_place_g_program_owner);
}

static void hessian_test_weights(SimResults *results)
{
    const unsigned long long measured[3] = {1625000ULL, 406250ULL, 406250ULL};
    const unsigned long long coprime[3] = {6ULL, 4ULL, 10ULL};
    const unsigned long long widest[3] = {65535ULL, 1ULL, 1ULL};
    const unsigned long long over_limit[3] = {65536ULL, 1ULL, 1ULL};
    const unsigned long long empty[3] = {1ULL, 0ULL, 1ULL};
    unsigned int weights[3] = {0u, 0u, 0u};
    const int ok = drift_weights(measured, weights);
    sim_check(results, ok && (weights[0] == 16u) && (weights[1] == 1u) && (weights[2] == 1u),
              "voxel_pm 1625000, 406250, 406250 gives the weights 16, 1, 1");
    mmgr_line_put(&results->line, "  the drift's weights for voxel_pm 1625000, 406250, 406250: ");
    mmgr_line_decimal(&results->line, weights[0], 1u);
    mmgr_line_put(&results->line, ", ");
    mmgr_line_decimal(&results->line, weights[1], 1u);
    mmgr_line_put(&results->line, ", ");
    mmgr_line_decimal(&results->line, weights[2], 1u);
    mmgr_line_ch(&results->line, '\n');
    sim_flush(results);
    sim_check(results,
              drift_weights(coprime, weights) && (weights[0] == 9u) && (weights[1] == 4u) && (weights[2] == 25u),
              "voxel_pm 6, 4, 10 gives the weights 9, 4, 25");
    sim_check(results,
              drift_weights(widest, weights) && (weights[0] == 4294836225u) && (weights[1] == 1u) && (weights[2] == 1u),
              "a sigma of 65535 squares to 4294836225 and is retained");
    sim_check(results, drift_weights(over_limit, weights) == 0, "a sigma of 65536 squares past 32 bits and errors");
    sim_check(results, drift_weights(empty, weights) == 0, "a size of zero errors");
}

static void hessian_test_errors(SimResults *results)
{
    unsigned int *device = EMBED_NULL;
    const int ok = sim_status_check(results,
                                    !platform_device_room_taken(HESSIAN_TEST_LIMBS_MAX * EMBED_SIZEOF(unsigned int),
                                                                platform_place_g_program_owner, 1, (void **)&device),
                                    "one voxel is allocated on the device");
    unsigned int inside = 0u;
    unsigned int outside = 1u;
    unsigned int faces = 0u;
    unsigned int differences[HESSIAN_ENTRIES * 2u];
    unsigned long long positive[1] = {0ULL};
    const HessianRequest none = {EMBED_NULL, 1u, 1u, 1u, 1u, 1u, &inside, &faces, differences};
    const HessianRequest flat = {device, 0u, 1u, 1u, 1u, 1u, &inside, &faces, differences};
    const HessianRequest narrow = {device, 1u, 1u, 1u, 0u, 1u, &inside, &faces, differences};
    const HessianRequest unplaced = {device, 1u, 1u, 1u, 1u, 1u, &inside, EMBED_NULL, differences};
    const HessianRequest beyond = {device, 1u, 1u, 1u, 1u, 1u, &outside, &faces, differences};
    const HessianRequest crowded = {device, 1u, 1u, 1u, 1u, 2u, &inside, &faces, differences};
    const HessianRequest empty = {device, 1u, 1u, 1u, 1u, 0u, EMBED_NULL, EMBED_NULL, EMBED_NULL};
    sim_check(results, hessian_find(EMBED_NULL) == HESSIAN_ERROR, "the hessian: no request errors");
    sim_check(results, hessian_find(&none) == HESSIAN_ERROR, "the hessian: no residual errors");
    sim_check(results, ok && (hessian_find(&flat) == HESSIAN_ERROR), "the hessian: an empty extent errors");
    sim_check(results, ok && (hessian_find(&narrow) == HESSIAN_ERROR), "the hessian: a width of no limbs errors");
    sim_check(results, ok && (hessian_find(&unplaced) == HESSIAN_ERROR), "the hessian: nowhere to write errors");
    sim_check(results, ok && (hessian_find(&beyond) == HESSIAN_ERROR), "the hessian: a point outside the frame errors");
    sim_check(results, ok && (hessian_find(&crowded) == HESSIAN_ERROR),
              "the hessian: more points than the frame has voxels errors");
    sim_check(results, ok && (hessian_find(&empty) == 0L), "the hessian: no points gives none and writes nothing");
    const DriftPositiveRequest unset = {EMBED_NULL, 1u, 1u, 1u, 1u, positive};
    const DriftPositiveRequest nowhere = {device, 1u, 1u, 1u, 1u, EMBED_NULL};
    const DriftPositiveRequest thin = {device, 1u, 1u, 1u, 0u, positive};
    sim_check(results, drift_positive(EMBED_NULL) == DRIFT_ERROR, "the positive set: no request errors");
    sim_check(results, drift_positive(&unset) == DRIFT_ERROR, "the positive set: no residual errors");
    sim_check(results, ok && (drift_positive(&nowhere) == DRIFT_ERROR), "the positive set: nowhere to write errors");
    sim_check(results, ok && (drift_positive(&thin) == DRIFT_ERROR), "the positive set: a width of no limbs errors");
    platform_device_given(device, platform_place_g_program_owner);
}

// The most bytes that the test has on the device at once, from the calls that take them. They are the residual and the
// cells of the hessian, of the positive sets and of the drift
static unsigned long long hessian_test_declared(void)
{
    const unsigned int widest[ENGINE_AXES] = {16u, 32u, 32u};
    static_assert((16u * 32u * 32u) == HESSIAN_TEST_VOXELS_MAX, "hessian_test: the widest extent has the most voxels");
    return platform_cell_bytes((unsigned long long)HESSIAN_TEST_VOXELS_MAX * HESSIAN_TEST_LIMBS_MAX *
                               EMBED_SIZEOF(unsigned int)) +
           hessian_bytes(HESSIAN_TEST_VOXELS_MAX, HESSIAN_TEST_LIMBS_MAX) + drift_bytes(HESSIAN_TEST_VOXELS_MAX) +
           shift_agreement_reserve_bytes(ENGINE_AXES, widest);
}

int program_main(int count, char **arguments)
{
    char line_buffer[SIM_LINE_CAPACITY];
    SimResults results;
    sim_open(&results, line_buffer);
    const int admitted = sim_job_submit(&results, "hessian_test", count, arguments, hessian_test_declared());
    // a cell that grows between two calls leaves a hole, and thus the hessian takes its cells once at their most
    const int taken = (admitted != 0) && (hessian_points_taken(HESSIAN_TEST_VOXELS_MAX, HESSIAN_TEST_LIMBS_MAX) != 0);
    sim_check(&results, taken, "the pool of the device holds the hessian at its most points and its widest limbs");
    for (unsigned int width_at = 0u; (admitted != 0) && (width_at < HESSIAN_TEST_WIDTHS); width_at += 1u)
    {
        hessian_test_fields(&results, width_at);
    }
    if (admitted != 0)
    {
        hessian_test_weights(&results);
        hessian_test_chains(&results);
        hessian_test_known_shift(&results);
        hessian_test_retained(&results);
        hessian_test_errors(&results);
    }
    return sim_close(&results, "hessian test");
}

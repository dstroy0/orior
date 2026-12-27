// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
//
// The unit sweep's planes (engine/analysis/unit_sweep): the residual of readings of any width, passed in as limb planes
// with their width declared. A reading built from 16-bit parts at chosen shifts has, the residual being linear, the
// residual of its parts shifted and added. Each part's residual is the 16-bit volume path's, proved against the key.
// So every lane of the planes path is checked against those sums, at 16, 34, 64 and 116 bits of input, on extents that
// include a single voxel and a frame one voxel high, and on the tracker's own orders. Sixteen-bit planes give the
// volume path's lanes exactly, a constant added to every reading changes no lane, a bit past the declared width errors
// and leaves the sweep usable, and a malformed request errors. The test is one job on the device's tessera daemon,
// submitted before its first device work.
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../src/cu/engine/analysis/unit_sweep/unit_sweep.h"
#include "sim.h"

#include "../../../../../../../includes/platform/platform_device.h"
#include "memoria_operor/memoria_operor.h"

#define PLANES_TEST_EXTENTS 4u

#define PLANES_TEST_ORDER_SETS 3u

#define PLANES_TEST_WIDTHS 4u

#define PLANES_TEST_PARTS_MAX 3u

#define PLANES_TEST_PART_BITS 16u

#define PLANES_TEST_INPUT_LIMBS_MAX 4u

#define PLANES_TEST_LIMBS_MAX 13u

#define PLANES_TEST_VOXELS_MAX (8u * 24u * 20u)

#define PLANES_TEST_TYPES 4ULL

typedef struct
{
    unsigned int input_bits;
    unsigned int parts;
    unsigned int shift[PLANES_TEST_PARTS_MAX];
} PlanesTestWidth;

static const unsigned int PLANES_TEST_EXTENT[PLANES_TEST_EXTENTS][ENGINE_AXES] = {
    {5u, 9u, 11u}, {1u, 1u, 1u}, {3u, 1u, 7u}, {8u, 24u, 20u}};

static const unsigned int PLANES_TEST_SMOOTH[PLANES_TEST_ORDER_SETS][ENGINE_AXES] = {
    {2u, 4u, 4u}, {0u, 2u, 0u}, {2u, 34u, 34u}};

static const unsigned int PLANES_TEST_BACKGROUND[PLANES_TEST_ORDER_SETS][ENGINE_AXES] = {
    {6u, 8u, 8u}, {2u, 0u, 4u}, {6u, 96u, 96u}};

static const PlanesTestWidth PLANES_TEST_WIDTH[PLANES_TEST_WIDTHS] = {
    {16u, 1u, {0u, 0u, 0u}}, {34u, 3u, {0u, 16u, 32u}}, {64u, 3u, {0u, 24u, 48u}}, {116u, 3u, {0u, 50u, 100u}}};

typedef struct
{
    unsigned short *volume;
    unsigned int *planes;
    unsigned int *out;
} PlanesTestDevice;

typedef struct
{
    unsigned int extent[ENGINE_AXES];
    unsigned int voxels;
    unsigned int smooth[ENGINE_AXES];
    unsigned int background[ENGINE_AXES];
    unsigned int input_bits;
    unsigned int input_limbs;
    unsigned int limbs;
} PlanesTestCase;

typedef struct
{
    unsigned short *parts;
    unsigned int *planes;
    unsigned int *altered_planes;
    unsigned int *part_residual;
    unsigned int *expected;
    unsigned int *residual;
    unsigned int *cleared_residual;
    unsigned int *raised_residual;
    unsigned int *repeat_residual;
} PlanesTestHost;

typedef struct
{
    unsigned long long lanes;
    unsigned long long nonzero;
    unsigned long long against_parts;
    unsigned long long against_constant;
    unsigned long long after_error;
    unsigned long long error;
    unsigned long long over_width_requested;
} PlanesTestResults;

static void planes_test_request(const PlanesTestCase *test_case, const PlanesTestDevice *device,
                                UnitSweepRequest *request, EngineError *error)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = request, .bytes = EMBED_SIZEOF(*request), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = error, .bytes = EMBED_SIZEOF(*error), .val = 0);
    request->depth = test_case->extent[0];
    request->height = test_case->extent[1];
    request->width = test_case->extent[2];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request->smooth_orders, .src = test_case->smooth,
               .bytes = EMBED_SIZEOF(request->smooth_orders));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request->background_orders, .src = test_case->background,
               .bytes = EMBED_SIZEOF(request->background_orders));
    request->limbs = test_case->limbs;
    request->device_out = device->out;
    request->error = error;
}

static long planes_test_sweep(const PlanesTestCase *test_case, const PlanesTestDevice *device,
                              const unsigned short *volume, const unsigned int *planes, unsigned int *residual,
                              EngineError *error)
{
    const embed_word voxels = test_case->voxels;
    UnitSweepRequest request;
    planes_test_request(test_case, device, &request, error);
    request.device_volume = (volume != EMBED_NULL) ? device->volume : EMBED_NULL;
    request.device_planes = (planes != EMBED_NULL) ? device->planes : EMBED_NULL;
    request.input_bits = (planes != EMBED_NULL) ? test_case->input_bits : 0u;
    const int placed =
        ((volume == EMBED_NULL) ||
         (platform_device_crossed_into(device->volume, volume, voxels * EMBED_SIZEOF(unsigned short)))) &&
        ((planes == EMBED_NULL) ||
         (platform_device_crossed_into(device->planes, planes,
                                       voxels * test_case->input_limbs * EMBED_SIZEOF(unsigned int))));
    const long swept = placed ? unit_sweep_residual(&request) : UNIT_SWEEP_ERROR;
    const int read =
        (swept == 0L) && (platform_device_waited()) &&
        (platform_device_crossed_out(residual, device->out, voxels * test_case->limbs * EMBED_SIZEOF(unsigned int)));
    return read ? 0L : UNIT_SWEEP_ERROR;
}

static void planes_test_shift_add(const unsigned int *residual, unsigned int shift, unsigned int limbs,
                                  unsigned int *sum)
{
    const unsigned int limb_shift = shift / 32u;
    const unsigned int place = shift % 32u;
    unsigned long long carry = 0ULL;
    for (unsigned int limb = 0u; limb < limbs; limb += 1u)
    {
        unsigned int shifted = 0u;
        if (limb >= limb_shift)
        {
            shifted = residual[limb - limb_shift] << place;
        }
        if ((place != 0u) && (limb > limb_shift))
        {
            shifted |= residual[limb - limb_shift - 1u] >> (32u - place);
        }
        const unsigned long long total = (unsigned long long)sum[limb] + shifted + carry;
        sum[limb] = (unsigned int)(total & 0xFFFFFFFFULL);
        carry = total >> 32u;
    }
}

static void planes_test_parts(const PlanesTestCase *test_case, const PlanesTestWidth *width, unsigned long long key,
                              PlanesTestHost *host)
{
    const unsigned int voxels = test_case->voxels;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = host->planes,
               .bytes = (embed_word)voxels * test_case->input_limbs * EMBED_SIZEOF(unsigned int), .val = 0);
    for (unsigned int part = 0u; part < width->parts; part += 1u)
    {
        const unsigned int shift = width->shift[part];
        const unsigned int remaining_bits = test_case->input_bits - shift;
        const unsigned int bits = (remaining_bits < PLANES_TEST_PART_BITS) ? remaining_bits : PLANES_TEST_PART_BITS;
        const unsigned int mask = (1u << bits) - 1u;
        const unsigned int limb = shift / 32u;
        const unsigned int place = shift % 32u;
        for (unsigned int voxel = 0u; voxel < voxels; voxel += 1u)
        {
            const unsigned long long draw = sim_draw(key, ((unsigned long long)voxel * PLANES_TEST_PARTS_MAX) + part);
            // a remainder below the types' count fits unsigned int
            const unsigned int type = (unsigned int)(draw % PLANES_TEST_TYPES);
            // the draw's bits past the type, masked to the part's bits, fit unsigned int
            const unsigned int value = (type == 0u) ? 0u : ((type == 1u) ? mask : ((unsigned int)(draw >> 8u) & mask));
            // a part is masked to 16 bits or fewer: it narrows to unsigned short exactly
            host->parts[((embed_word)part * voxels) + voxel] = (unsigned short)value;
            host->planes[((embed_word)limb * voxels) + voxel] |= value << place;
            if ((place + PLANES_TEST_PART_BITS) > 32u)
            {
                host->planes[((embed_word)(limb + 1u) * voxels) + voxel] |= value >> (32u - place);
            }
        }
    }
}

static unsigned long long planes_test_differ(const unsigned int *one, const unsigned int *other, unsigned int voxels,
                                             unsigned int limbs)
{
    unsigned long long differ = 0ULL;
    for (unsigned int voxel = 0u; voxel < voxels; voxel += 1u)
    {
        differ +=
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &one[(embed_word)voxel * limbs],
                        .other = &other[(embed_word)voxel * limbs], .bytes = limbs * EMBED_SIZEOF(unsigned int)) != 0)
                ? 1ULL
                : 0ULL;
    }
    return differ;
}

static void planes_test_case(SimResults *results, const PlanesTestCase *test_case, const PlanesTestWidth *width,
                             unsigned long long key, const PlanesTestDevice *device, PlanesTestHost *host,
                             PlanesTestResults *counts)
{
    const unsigned int voxels = test_case->voxels;
    const unsigned int limbs = test_case->limbs;
    const embed_word lane_words = (embed_word)voxels * limbs;
    const embed_word plane_words = (embed_word)voxels * test_case->input_limbs;
    planes_test_parts(test_case, width, key, host);
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = host->expected, .bytes = lane_words * EMBED_SIZEOF(unsigned int),
               .val = 0);
    int ok = 1;
    for (unsigned int part = 0u; ok && (part < width->parts); part += 1u)
    {
        ok = (planes_test_sweep(test_case, device, &host->parts[(embed_word)part * voxels], EMBED_NULL,
                                host->part_residual, &error) == 0L);
        for (unsigned int voxel = 0u; ok && (voxel < voxels); voxel += 1u)
        {
            planes_test_shift_add(&host->part_residual[(embed_word)voxel * limbs], width->shift[part], limbs,
                                  &host->expected[(embed_word)voxel * limbs]);
        }
    }
    sim_check(results, ok, "each part's residual is swept by the 16-bit volume path");
    ok = ok && (planes_test_sweep(test_case, device, EMBED_NULL, host->planes, host->residual, &error) == 0L);
    sim_check(results, ok, "the planes are swept at their declared width");
    const unsigned long long against_parts =
        ok ? planes_test_differ(host->residual, host->expected, voxels, limbs) : voxels;
    sim_check(results, against_parts == 0ULL, "every lane is the sum of its parts' residuals, shifted");
    for (unsigned int voxel = 0u; ok && (voxel < voxels); voxel += 1u)
    {
        unsigned int any = 0u;
        for (unsigned int limb = 0u; limb < limbs; limb += 1u)
        {
            any |= host->residual[((embed_word)voxel * limbs) + limb];
        }
        counts->nonzero += (any != 0u) ? 1ULL : 0ULL;
    }
    counts->lanes += voxels;
    counts->against_parts += against_parts;
    const unsigned int top = test_case->input_bits - 1u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = host->altered_planes, .src = host->planes,
               .bytes = plane_words * EMBED_SIZEOF(unsigned int));
    for (unsigned int voxel = 0u; voxel < voxels; voxel += 1u)
    {
        host->altered_planes[((embed_word)(top / 32u) * voxels) + voxel] &= ~(1u << (top % 32u));
    }
    const int cleared =
        (planes_test_sweep(test_case, device, EMBED_NULL, host->altered_planes, host->cleared_residual, &error) == 0L);
    for (unsigned int voxel = 0u; voxel < voxels; voxel += 1u)
    {
        host->altered_planes[((embed_word)(top / 32u) * voxels) + voxel] |= 1u << (top % 32u);
    }
    const int raised = cleared && (planes_test_sweep(test_case, device, EMBED_NULL, host->altered_planes,
                                                     host->raised_residual, &error) == 0L);
    const unsigned long long against_constant =
        raised ? planes_test_differ(host->cleared_residual, host->raised_residual, voxels, limbs) : voxels;
    sim_check(results, raised && (against_constant == 0ULL), "the top bit added to every reading changes no lane");
    counts->against_constant += against_constant;
    if ((test_case->input_bits % 32u) == 0u)
    {
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = host->altered_planes, .src = host->planes,
               .bytes = plane_words * EMBED_SIZEOF(unsigned int));
    host->altered_planes[((embed_word)(test_case->input_bits / 32u) * voxels) + (voxels / 2u)] |=
        1u << (test_case->input_bits % 32u);
    const long over_limit =
        planes_test_sweep(test_case, device, EMBED_NULL, host->altered_planes, host->repeat_residual, &error);
    const int errored = (over_limit == UNIT_SWEEP_ERROR) && (error.type == ENGINE_ERROR_REQUEST) &&
                        (error.module == ENGINE_MODULE_UNIT_SWEEP);
    sim_check(results, errored, "a bit past the declared width errors as a request error from the unit sweep");
    counts->over_width_requested += 1ULL;
    counts->error += errored ? 1ULL : 0ULL;
    const int swept =
        (planes_test_sweep(test_case, device, EMBED_NULL, host->planes, host->repeat_residual, &error) == 0L);
    const unsigned long long after_error =
        swept ? planes_test_differ(host->repeat_residual, host->residual, voxels, limbs) : voxels;
    sim_check(results, swept && (after_error == 0ULL), "after the error the same planes give the same lanes");
    counts->after_error += after_error;
}

static int planes_test_reserve(PlanesTestDevice *device, PlanesTestHost *host)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = device, .bytes = EMBED_SIZEOF(*device), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = host, .bytes = EMBED_SIZEOF(*host), .val = 0);
    const embed_word lane_words = (embed_word)PLANES_TEST_VOXELS_MAX * PLANES_TEST_LIMBS_MAX;
    const embed_word plane_words = (embed_word)PLANES_TEST_VOXELS_MAX * PLANES_TEST_INPUT_LIMBS_MAX;
    // The host cells last past this call until planes_test_release. No call below the caller holds that life: the
    // persistent tier
    host->parts = (unsigned short *)platform_cell_taken((embed_word)PLANES_TEST_VOXELS_MAX * PLANES_TEST_PARTS_MAX *
                                                            EMBED_SIZEOF(unsigned short),
                                                        platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    host->planes = (unsigned int *)platform_cell_taken(plane_words * EMBED_SIZEOF(unsigned int),
                                                       platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    host->altered_planes = (unsigned int *)platform_cell_taken(
        plane_words * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    host->part_residual = (unsigned int *)platform_cell_taken(lane_words * EMBED_SIZEOF(unsigned int),
                                                              platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    host->expected = (unsigned int *)platform_cell_taken(lane_words * EMBED_SIZEOF(unsigned int),
                                                         platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    host->residual = (unsigned int *)platform_cell_taken(lane_words * EMBED_SIZEOF(unsigned int),
                                                         platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    host->cleared_residual = (unsigned int *)platform_cell_taken(
        lane_words * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    host->raised_residual = (unsigned int *)platform_cell_taken(
        lane_words * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    host->repeat_residual = (unsigned int *)platform_cell_taken(
        lane_words * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    return (host->parts != EMBED_NULL) && (host->planes != EMBED_NULL) && (host->altered_planes != EMBED_NULL) &&
           (host->part_residual != EMBED_NULL) && (host->expected != EMBED_NULL) && (host->residual != EMBED_NULL) &&
           (host->cleared_residual != EMBED_NULL) && (host->raised_residual != EMBED_NULL) &&
           (host->repeat_residual != EMBED_NULL) &&
           (platform_device_room_taken((embed_word)PLANES_TEST_VOXELS_MAX * EMBED_SIZEOF(unsigned short),
                                       platform_place_g_program_owner, 1, (void **)&device->volume)) &&
           (platform_device_room_taken(plane_words * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, 1,
                                       (void **)&device->planes)) &&
           (platform_device_room_taken(lane_words * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, 1,
                                       (void **)&device->out));
}

static void planes_test_release(PlanesTestDevice *device, PlanesTestHost *host)
{
    platform_device_given(device->volume, platform_place_g_program_owner);
    platform_device_given(device->planes, platform_place_g_program_owner);
    platform_device_given(device->out, platform_place_g_program_owner);
    platform_cell_released(host->parts, platform_place_g_program_owner);
    platform_cell_released(host->planes, platform_place_g_program_owner);
    platform_cell_released(host->altered_planes, platform_place_g_program_owner);
    platform_cell_released(host->part_residual, platform_place_g_program_owner);
    platform_cell_released(host->expected, platform_place_g_program_owner);
    platform_cell_released(host->residual, platform_place_g_program_owner);
    platform_cell_released(host->cleared_residual, platform_place_g_program_owner);
    platform_cell_released(host->raised_residual, platform_place_g_program_owner);
    platform_cell_released(host->repeat_residual, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = device, .bytes = EMBED_SIZEOF(*device), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = host, .bytes = EMBED_SIZEOF(*host), .val = 0);
}

static unsigned int planes_test_limbs(const PlanesTestCase *test_case)
{
    unsigned int bits = test_case->input_bits + 1u;
    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
    {
        bits += test_case->smooth[axis] + test_case->background[axis];
    }
    return (bits + 31u) / 32u;
}

static void planes_test_report(SimResults *results, const PlanesTestCase *test_case, const PlanesTestResults *counts)
{
    mmgr_line_put(&results->line, "  ");
    mmgr_line_decimal(&results->line, test_case->input_bits, 1u);
    mmgr_line_put(&results->line, " bits in, smooth ");
    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
    {
        mmgr_line_ch(&results->line, (axis == 0u) ? '{' : ',');
        mmgr_line_decimal(&results->line, test_case->smooth[axis], 1u);
    }
    mmgr_line_put(&results->line, "} background ");
    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
    {
        mmgr_line_ch(&results->line, (axis == 0u) ? '{' : ',');
        mmgr_line_decimal(&results->line, test_case->background[axis], 1u);
    }
    mmgr_line_put(&results->line, "}, ");
    mmgr_line_decimal(&results->line, test_case->limbs, 1u);
    mmgr_line_put(&results->line, " limbs out: ");
    mmgr_line_decimal(&results->line, counts->lanes, 1u);
    mmgr_line_put(&results->line, " lanes over the extents, ");
    mmgr_line_decimal(&results->line, counts->nonzero, 1u);
    mmgr_line_put(&results->line, " of them not zero, ");
    mmgr_line_decimal(&results->line, counts->against_parts, 1u);
    mmgr_line_put(&results->line, " differ from their parts, ");
    mmgr_line_decimal(&results->line, counts->against_constant, 1u);
    mmgr_line_put(&results->line, " move under a constant; a bit past the width errored ");
    mmgr_line_decimal(&results->line, counts->error, 1u);
    mmgr_line_put(&results->line, " of ");
    mmgr_line_decimal(&results->line, counts->over_width_requested, 1u);
    mmgr_line_put(&results->line, ", ");
    mmgr_line_decimal(&results->line, counts->after_error, 1u);
    mmgr_line_put(&results->line, " lanes differ after it\n");
    sim_flush(results);
}

static void planes_test_widths(SimResults *results, const PlanesTestDevice *device, PlanesTestHost *host)
{
    for (unsigned int orders = 0u; orders < PLANES_TEST_ORDER_SETS; orders += 1u)
    {
        for (unsigned int width = 0u; width < PLANES_TEST_WIDTHS; width += 1u)
        {
            PlanesTestResults counts;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &counts, .bytes = EMBED_SIZEOF(counts), .val = 0);
            PlanesTestCase test_case;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &test_case, .bytes = EMBED_SIZEOF(test_case), .val = 0);
            for (unsigned int extent = 0u; extent < PLANES_TEST_EXTENTS; extent += 1u)
            {
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = test_case.extent, .src = PLANES_TEST_EXTENT[extent],
                           .bytes = EMBED_SIZEOF(test_case.extent));
                test_case.voxels = test_case.extent[0] * test_case.extent[1] * test_case.extent[2];
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = test_case.smooth, .src = PLANES_TEST_SMOOTH[orders],
                           .bytes = EMBED_SIZEOF(test_case.smooth));
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = test_case.background, .src = PLANES_TEST_BACKGROUND[orders],
                           .bytes = EMBED_SIZEOF(test_case.background));
                test_case.input_bits = PLANES_TEST_WIDTH[width].input_bits;
                test_case.input_limbs = (test_case.input_bits + 31u) / 32u;
                test_case.limbs = planes_test_limbs(&test_case);
                const int fits = (test_case.voxels <= PLANES_TEST_VOXELS_MAX) &&
                                 (test_case.input_limbs <= PLANES_TEST_INPUT_LIMBS_MAX) &&
                                 (test_case.limbs <= PLANES_TEST_LIMBS_MAX);
                sim_check(results, fits, "the case fits the test's buffers");
                const unsigned long long key =
                    0x9A7E5ULL + ((((unsigned long long)orders * PLANES_TEST_WIDTHS) + width) * PLANES_TEST_EXTENTS) +
                    extent;
                if (fits)
                {
                    planes_test_case(results, &test_case, &PLANES_TEST_WIDTH[width], key, device, host, &counts);
                }
            }
            sim_check(results, counts.nonzero != 0ULL, "the residuals compared are not all zero");
            planes_test_report(results, &test_case, &counts);
        }
    }
}

// The most that the test puts on the device at once. The 16-bit volume, the input planes and the residual stay for the
// whole test. Beside them, each sweep takes its narrow and wide planes, from a volume or from input planes, for every
// case that planes_test_widths runs
static unsigned long long planes_test_declared(void)
{
    const unsigned long long held =
        platform_cell_bytes((unsigned long long)PLANES_TEST_VOXELS_MAX * EMBED_SIZEOF(unsigned short)) +
        platform_cell_bytes((unsigned long long)PLANES_TEST_VOXELS_MAX * PLANES_TEST_INPUT_LIMBS_MAX *
                            EMBED_SIZEOF(unsigned int)) +
        platform_cell_bytes((unsigned long long)PLANES_TEST_VOXELS_MAX * PLANES_TEST_LIMBS_MAX *
                            EMBED_SIZEOF(unsigned int));
    PlanesTestDevice device;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &device, .bytes = EMBED_SIZEOF(device), .val = 0);
    // the count reads only whether the request names planes. A stand-in that is not EMBED_NULL names them
    unsigned int stand_in = 0u;
    unsigned long long most = 0ULL;
    for (unsigned int orders = 0u; orders < PLANES_TEST_ORDER_SETS; orders += 1u)
    {
        for (unsigned int width = 0u; width < PLANES_TEST_WIDTHS; width += 1u)
        {
            for (unsigned int extent = 0u; extent < PLANES_TEST_EXTENTS; extent += 1u)
            {
                PlanesTestCase test_case;
                EMBED_CALL(memor.set, MemoriaCfg, .dst = &test_case, .bytes = EMBED_SIZEOF(test_case), .val = 0);
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = test_case.extent, .src = PLANES_TEST_EXTENT[extent],
                           .bytes = EMBED_SIZEOF(test_case.extent));
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = test_case.smooth, .src = PLANES_TEST_SMOOTH[orders],
                           .bytes = EMBED_SIZEOF(test_case.smooth));
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = test_case.background, .src = PLANES_TEST_BACKGROUND[orders],
                           .bytes = EMBED_SIZEOF(test_case.background));
                test_case.input_bits = PLANES_TEST_WIDTH[width].input_bits;
                test_case.limbs = planes_test_limbs(&test_case);
                EngineError error;
                UnitSweepRequest request;
                planes_test_request(&test_case, &device, &request, &error);
                const unsigned long long volume = unit_sweep_bytes(&request);
                request.device_planes = &stand_in;
                request.input_bits = test_case.input_bits;
                const unsigned long long planes = unit_sweep_bytes(&request);
                most = (volume > most) ? volume : most;
                most = (planes > most) ? planes : most;
            }
        }
    }
    return held + most;
}

static int planes_test_error(const UnitSweepRequest *request, const EngineError *error)
{
    return (unit_sweep_residual(request) == UNIT_SWEEP_ERROR) && (error->type == ENGINE_ERROR_REQUEST) &&
           (error->module == ENGINE_MODULE_UNIT_SWEEP);
}

static void planes_test_errors(SimResults *results, const PlanesTestDevice *device)
{
    PlanesTestCase test_case;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &test_case, .bytes = EMBED_SIZEOF(test_case), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = test_case.extent, .src = PLANES_TEST_EXTENT[0],
               .bytes = EMBED_SIZEOF(test_case.extent));
    test_case.voxels = test_case.extent[0] * test_case.extent[1] * test_case.extent[2];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = test_case.smooth, .src = PLANES_TEST_SMOOTH[0],
               .bytes = EMBED_SIZEOF(test_case.smooth));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = test_case.background, .src = PLANES_TEST_BACKGROUND[0],
               .bytes = EMBED_SIZEOF(test_case.background));
    test_case.input_bits = 34u;
    test_case.input_limbs = 2u;
    test_case.limbs = planes_test_limbs(&test_case);
    const int cleared = (platform_device_filled(device->volume, (unsigned char)(0),
                                                (embed_word)test_case.voxels * EMBED_SIZEOF(unsigned short))) &&
                        (platform_device_filled(device->planes, (unsigned char)(0),
                                                (embed_word)test_case.voxels * 2u * EMBED_SIZEOF(unsigned int)));
    sim_check(results, cleared, "the errors' inputs are cleared on the device");
    EngineError error;
    UnitSweepRequest request;
    planes_test_request(&test_case, device, &request, &error);
    request.device_volume = device->volume;
    request.device_planes = device->planes;
    request.input_bits = test_case.input_bits;
    sim_check(results, planes_test_error(&request, &error), "a volume and planes both given error");
    planes_test_request(&test_case, device, &request, &error);
    sim_check(results, planes_test_error(&request, &error), "no input errors");
    planes_test_request(&test_case, device, &request, &error);
    request.device_planes = device->planes;
    sim_check(results, planes_test_error(&request, &error), "planes of no declared width error");
    planes_test_request(&test_case, device, &request, &error);
    request.device_planes = device->planes;
    request.input_bits = 32u * test_case.limbs;
    sim_check(results, planes_test_error(&request, &error), "planes as wide as the residual's limbs error");
    planes_test_request(&test_case, device, &request, &error);
    request.device_planes = device->planes;
    request.input_bits = test_case.input_bits;
    request.limbs = test_case.limbs - 1u;
    sim_check(results, planes_test_error(&request, &error), "a residual one limb short of its width errors");
    planes_test_request(&test_case, device, &request, &error);
    request.device_planes = device->planes;
    request.input_bits = test_case.input_bits;
    request.background_orders[1] = 3u;
    sim_check(results, planes_test_error(&request, &error), "an odd background order errors");
    planes_test_request(&test_case, device, &request, &error);
    request.device_planes = device->planes;
    request.input_bits = test_case.input_bits;
    request.device_out = EMBED_NULL;
    sim_check(results, planes_test_error(&request, &error), "no place for the residual errors");
    planes_test_request(&test_case, device, &request, &error);
    request.device_planes = device->planes;
    request.input_bits = test_case.input_bits;
    request.depth = 0u;
    sim_check(results, planes_test_error(&request, &error), "an empty extent errors");
}

int program_main(int count, char **arguments)
{
    char line_buffer[SIM_LINE_CAPACITY];
    SimResults results;
    sim_open(&results, line_buffer);
    const int admitted = sim_job_submit(&results, "unit_sweep_planes_test", count, arguments, planes_test_declared());
    PlanesTestDevice device;
    PlanesTestHost host;
    const int passed = (admitted != 0) && planes_test_reserve(&device, &host);
    if (admitted != 0)
    {
        sim_check(&results, passed, "the test's buffers are allocated on the host and the device");
    }
    if (passed)
    {
        planes_test_widths(&results, &device, &host);
        planes_test_errors(&results, &device);
    }
    if (admitted != 0)
    {
        planes_test_release(&device, &host);
        unit_sweep_release();
    }
    return sim_close(&results, "unit sweep planes test");
}

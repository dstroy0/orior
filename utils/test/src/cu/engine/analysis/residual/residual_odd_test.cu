// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
//
// The residual's odd orders (ruling (a)): an odd smooth order is accepted and an odd background order errored. The
// key's window for an order o on an axis starts floor((o + 1) / 2) before the voxel, over the input reflected at its
// edges. With the smooth order s odd, the narrow term's window starts (s + 1) / 2 before and the wide term's (s + b +
// 1) / 2; with b even the two stay centerd on one point, half a voxel before the voxel of the lane's index, and the
// residual sits there with them. An odd b would center them half a voxel apart. Every lane of the key's residual and of
// the unit sweeps' is checked against the residual counted here from that definition, on odd, even and mixed orders
// over extents that include a single voxel and an axis one voxel long, and an odd background order errors at each of
// the three sites as a request error from its own module. The comb of n on an axis is a running sum of n voxels taken
// on both terms before the smooth: its row is the binomial's times n ones, its window starts floor(T / 2) before the
// voxel for a row of T taps, and an even n moves both terms half a voxel as an odd smooth order does. The sets with
// combs contain odd and even n, n of 0 and 1, and n past the extent. A spaced pair at 2^j is the row times 1 + 2
// z^(2^j) + z^(2^(j + 1)); it widens the window by 2^(j + 1) taps, moves no center, and adds 2 bits to its term and, on
// the background, to the gain. The sets with spaced pairs contain pairs on the smooth and on the background, more than
// one at a spacing, and spacings past the extent. The test is one job on the device's tessera daemon, submitted before
// its first device work.
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../src/cu/engine/analysis/cycle/cycle.h"
#include "../../../../../../../src/cu/engine/analysis/key_schedule/key_schedule.h"
#include "../../../../../../../src/cu/engine/analysis/keymath/keymath.h"
#include "../../../../../../../src/cu/engine/analysis/residual/residual.h"
#include "../../../../../../../src/cu/engine/analysis/unit_sweep/unit_sweep.h"
#include "sim.h"

#include "../../../../../../../includes/platform/platform_device.h"
#include "memoria_operor/memoria_operor.h"

#define ODD_TEST_EXTENTS 5u

#define ODD_TEST_ORDER_SETS 15u

// the spacings the sets' spaced pairs take, 2^j for j below this
#define ODD_TEST_SPACINGS 5u

#define ODD_TEST_TAPS_MAX 64u

#define ODD_TEST_VOXELS_MAX (5u * 9u * 11u)

#define ODD_TEST_TYPES 4ULL

static const unsigned int ODD_TEST_EXTENT[ODD_TEST_EXTENTS][ENGINE_AXES] = {
    {1u, 1u, 1u}, {3u, 1u, 7u}, {5u, 9u, 11u}, {4u, 6u, 5u}, {2u, 8u, 3u}};

static const unsigned int ODD_TEST_SMOOTH[ODD_TEST_ORDER_SETS][ENGINE_AXES] = {
    {1u, 1u, 1u}, {3u, 0u, 5u}, {5u, 3u, 1u}, {0u, 1u, 0u}, {1u, 2u, 3u}, {2u, 4u, 4u}, {0u, 0u, 0u}, {1u, 0u, 1u},
    {0u, 1u, 0u}, {2u, 2u, 2u}, {0u, 0u, 0u}, {1u, 0u, 2u}, {0u, 0u, 0u}, {1u, 1u, 1u}, {0u, 2u, 1u}};

static const unsigned int ODD_TEST_BACKGROUND[ODD_TEST_ORDER_SETS][ENGINE_AXES] = {
    {2u, 2u, 2u}, {4u, 2u, 0u}, {6u, 6u, 2u}, {0u, 2u, 0u}, {2u, 0u, 4u}, {6u, 6u, 6u}, {2u, 2u, 2u}, {2u, 2u, 2u},
    {0u, 2u, 4u}, {4u, 4u, 4u}, {2u, 0u, 2u}, {2u, 2u, 0u}, {0u, 0u, 0u}, {2u, 2u, 2u}, {0u, 0u, 2u}};

static const unsigned int ODD_TEST_COMB[ODD_TEST_ORDER_SETS][ENGINE_AXES] = {
    {0u, 0u, 0u}, {0u, 0u, 0u}, {0u, 0u, 0u}, {0u, 0u, 0u}, {0u, 0u, 0u}, {0u, 0u, 0u}, {2u, 2u, 2u}, {4u, 4u, 2u},
    {3u, 4u, 5u}, {6u, 7u, 8u}, {1u, 0u, 9u}, {0u, 0u, 0u}, {0u, 0u, 3u}, {2u, 4u, 5u}, {0u, 0u, 0u}};

// the spaced pairs on each axis at spacings 1, 2, 4, 8 and 16; the sets before the last four take none
static const unsigned int ODD_TEST_SMOOTH_SPACED[ODD_TEST_ORDER_SETS][ENGINE_AXES][ODD_TEST_SPACINGS] = {
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {{0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u}, {0u, 1u, 0u, 0u, 0u}},
    {{0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u}, {0u, 0u, 1u, 0u, 0u}},
    {{0u, 0u, 0u, 0u, 0u}, {0u, 1u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u}},
    {{0u, 0u, 1u, 0u, 0u}, {1u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u}}};

static const unsigned int ODD_TEST_BACKGROUND_SPACED[ODD_TEST_ORDER_SETS][ENGINE_AXES][ODD_TEST_SPACINGS] = {
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {{0u, 1u, 0u, 0u, 0u}, {0u, 0u, 1u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u}},
    {{0u, 1u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u}, {0u, 2u, 0u, 0u, 0u}},
    {{0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u}, {0u, 0u, 1u, 0u, 0u}},
    {{0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 1u, 0u}, {0u, 0u, 0u, 0u, 1u}}};

typedef struct
{
    const unsigned int *smooth;
    const unsigned int *background;
    const unsigned int *comb;
    const unsigned int (*smooth_spaced)[ODD_TEST_SPACINGS];
    const unsigned int (*background_spaced)[ODD_TEST_SPACINGS];
} OddTestOrders;

static OddTestOrders odd_test_orders(unsigned int set)
{
    const OddTestOrders orders = {ODD_TEST_SMOOTH[set], ODD_TEST_BACKGROUND[set], ODD_TEST_COMB[set],
                                  ODD_TEST_SMOOTH_SPACED[set], ODD_TEST_BACKGROUND_SPACED[set]};
    return orders;
}

static const unsigned int ODD_TEST_NONE_SPACED[ENGINE_AXES][ODD_TEST_SPACINGS] = {};

typedef struct
{
    unsigned short *volume;
    unsigned int *key_out;
    unsigned int *sweep_out;
} OddTestDevice;

// The count pass. While it is on, the crossings, the key runs and the unit sweeps take no cell of the device. They
// add what the device would take to the most bytes. The pass reads no answer. The runs and the sweeps give none
static int s_odd_counting = 0;
static unsigned long long s_odd_counted = 0ULL;

// the bytes that the test holds on the device beside a run: the volume and the two arrays of lanes
static unsigned long long odd_test_held(void)
{
    const unsigned long long lane_words = (unsigned long long)ODD_TEST_VOXELS_MAX * ENGINE_RESIDUAL_LIMBS;
    return platform_cell_bytes((unsigned long long)ODD_TEST_VOXELS_MAX * EMBED_SIZEOF(unsigned short)) +
           (2ULL * platform_cell_bytes(lane_words * EMBED_SIZEOF(unsigned int)));
}

static void odd_test_count(unsigned long long bytes)
{
    s_odd_counted = (bytes > s_odd_counted) ? bytes : s_odd_counted;
}

// the host's volume of `voxels` crossed into the device's. 1 in the count pass, which crosses nothing
static int odd_test_placed(const OddTestDevice *device, const unsigned short *volume, unsigned int voxels)
{
    return (s_odd_counting != 0) ||
           platform_device_crossed_into(device->volume, volume, (embed_word)voxels * EMBED_SIZEOF(unsigned short));
}

typedef struct
{
    unsigned short volume[ODD_TEST_VOXELS_MAX];
    long long expected[ODD_TEST_VOXELS_MAX];
    unsigned long long along[ODD_TEST_VOXELS_MAX];
    unsigned long long across[ODD_TEST_VOXELS_MAX];
    unsigned int lanes[ODD_TEST_VOXELS_MAX * ENGINE_RESIDUAL_LIMBS];
} OddTestHost;

typedef struct
{
    unsigned long long lanes;
    unsigned long long nonzero;
    unsigned long long key_differ;
    unsigned long long sweep_differ;
} OddTestResults;

// the input position a tap reads, reflected at the edges as the key's fold table reflects it
static unsigned int odd_test_reflect(long long position, long long length)
{
    const long long period = 2LL * length;
    long long folded = position % period;
    folded += (folded < 0LL) ? period : 0LL;
    folded = (folded >= length) ? (period - 1LL - folded) : folded;
    // folded lies in [0, length), and length is an extent of at max 11
    return (unsigned int)folded;
}

static unsigned long long odd_test_binomial(unsigned int order, unsigned int tap)
{
    unsigned long long value = 1ULL;
    for (unsigned int step = 0u; step < tap; step += 1u)
    {
        value = (value * (unsigned long long)(order - step)) / (unsigned long long)(step + 1u);
    }
    return value;
}

// one axis's row: the binomial of the order times n ones for a comb of n, times each spaced pair, T taps, T at max
// ODD_TEST_TAPS_MAX
static unsigned int odd_test_row(unsigned int order, unsigned int comb, const unsigned int spaced[ODD_TEST_SPACINGS],
                                 unsigned long long row[ODD_TEST_TAPS_MAX])
{
    const unsigned int ones = (comb < 2u) ? 1u : comb;
    unsigned int taps = order + ones;
    for (unsigned int tap = 0u; tap < taps; tap += 1u)
    {
        row[tap] = 0ULL;
        for (unsigned int one = 0u; one < ones; one += 1u)
        {
            row[tap] += ((one <= tap) && ((tap - one) <= order)) ? odd_test_binomial(order, tap - one) : 0ULL;
        }
    }
    for (unsigned int spacing = 0u; spacing < ODD_TEST_SPACINGS; spacing += 1u)
    {
        const unsigned int apart = 1u << spacing;
        for (unsigned int pair = 0u; pair < spaced[spacing]; pair += 1u)
        {
            unsigned long long paired[ODD_TEST_TAPS_MAX];
            const unsigned int wider = taps + (2u * apart);
            for (unsigned int tap = 0u; tap < wider; tap += 1u)
            {
                paired[tap] =
                    ((tap < taps) ? row[tap] : 0ULL) +
                    (((tap >= apart) && ((tap - apart) < taps)) ? (2ULL * row[tap - apart]) : 0ULL) +
                    (((tap >= (2u * apart)) && ((tap - (2u * apart)) < taps)) ? row[tap - (2u * apart)] : 0ULL);
            }
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = row, .src = paired,
                       .bytes = (embed_word)wider * EMBED_SIZEOF(unsigned long long));
            taps = wider;
        }
    }
    return taps;
}

// one axis of one term: each voxel's weighted sum over the row's window along the axis, the window of T taps
// starting floor(T / 2) before the voxel
static void odd_test_axis(const unsigned int *extent, unsigned int axis, unsigned int order, unsigned int comb,
                          const unsigned int spaced[ODD_TEST_SPACINGS], const unsigned long long *from,
                          unsigned long long *to)
{
    const unsigned int voxels = extent[0] * extent[1] * extent[2];
    const unsigned int stride = (axis == 0u) ? (extent[1] * extent[2]) : ((axis == 1u) ? extent[2] : 1u);
    unsigned long long row[ODD_TEST_TAPS_MAX];
    const unsigned int taps = odd_test_row(order, comb, spaced, row);
    const long long start = (long long)(taps / 2u);
    for (unsigned int voxel = 0u; voxel < voxels; voxel += 1u)
    {
        const unsigned int coordinate = (voxel / stride) % extent[axis];
        const unsigned int line = voxel - (coordinate * stride);
        unsigned long long sum = 0ULL;
        for (unsigned int tap = 0u; tap < taps; tap += 1u)
        {
            const unsigned int read =
                odd_test_reflect((long long)coordinate - start + (long long)tap, (long long)extent[axis]);
            sum += row[tap] * from[line + (read * stride)];
        }
        to[voxel] = sum;
    }
}

// one term, B_orders times the combs and the spaced pairs applied to the volume axis by axis, into `along`
static void odd_test_term(const unsigned int *extent, const unsigned int *orders, const unsigned int *comb,
                          const unsigned int (*spaced)[ODD_TEST_SPACINGS], OddTestHost *host)
{
    const unsigned int voxels = extent[0] * extent[1] * extent[2];
    for (unsigned int voxel = 0u; voxel < voxels; voxel += 1u)
    {
        host->along[voxel] = (unsigned long long)host->volume[voxel];
    }
    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
    {
        odd_test_axis(extent, axis, orders[axis], comb[axis], spaced[axis], host->along, host->across);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = host->along, .src = host->across,
                   .bytes = (embed_word)voxels * EMBED_SIZEOF(unsigned long long));
    }
}

// the residual from its definition: the narrow term times 2^gain less the wide term
static void odd_test_expect(const unsigned int *extent, const OddTestOrders *orders, OddTestHost *host)
{
    const unsigned int voxels = extent[0] * extent[1] * extent[2];
    unsigned int wide[ENGINE_AXES];
    unsigned int wide_spaced[ENGINE_AXES][ODD_TEST_SPACINGS];
    unsigned int gain = 0u;
    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
    {
        wide[axis] = orders->smooth[axis] + orders->background[axis];
        gain += orders->background[axis];
        for (unsigned int spacing = 0u; spacing < ODD_TEST_SPACINGS; spacing += 1u)
        {
            wide_spaced[axis][spacing] =
                orders->smooth_spaced[axis][spacing] + orders->background_spaced[axis][spacing];
            gain += 2u * orders->background_spaced[axis][spacing];
        }
    }
    odd_test_term(extent, orders->smooth, orders->comb, orders->smooth_spaced, host);
    for (unsigned int voxel = 0u; voxel < voxels; voxel += 1u)
    {
        // the narrow term is below 2^(16 + 15 + 10), a comb of n adding bit_length(n - 1) and a spaced pair 2, and the
        // gain at max 18: the shifted term is below 2^59
        host->expected[voxel] = (long long)(host->along[voxel] << gain);
    }
    odd_test_term(extent, wide, orders->comb, wide_spaced, host);
    for (unsigned int voxel = 0u; voxel < voxels; voxel += 1u)
    {
        // the wide term is below 2^(16 + 33 + 10), inside a signed word
        host->expected[voxel] -= (long long)host->along[voxel];
    }
}

// the lanes read back against the expected residual in ENGINE_RESIDUAL_LIMBS limbs of two's complement
static unsigned long long odd_test_differ(const OddTestHost *host, unsigned int voxels)
{
    unsigned long long differ = 0ULL;
    for (unsigned int voxel = 0u; voxel < voxels; voxel += 1u)
    {
        // the expected value's 64-bit two's complement
        const unsigned long long bits = (unsigned long long)host->expected[voxel];
        const unsigned int *const limbs = &host->lanes[(embed_word)voxel * ENGINE_RESIDUAL_LIMBS];
        const unsigned int extension = (host->expected[voxel] < 0LL) ? 0xFFFFFFFFu : 0u;
        // the low and high halves of the 64-bit pattern
        int same = (limbs[0] == (unsigned int)(bits & 0xFFFFFFFFULL)) && (limbs[1] == (unsigned int)(bits >> 32u));
        for (unsigned int limb = 2u; limb < ENGINE_RESIDUAL_LIMBS; limb += 1u)
        {
            same = same && (limbs[limb] == extension);
        }
        differ += (same != 0) ? 0ULL : 1ULL;
    }
    return differ;
}

static int odd_test_read(const unsigned int *device_lanes, unsigned int voxels, OddTestHost *host)
{
    return (platform_device_waited()) &&
           (platform_device_crossed_out(host->lanes, device_lanes,
                                        (embed_word)voxels * ENGINE_RESIDUAL_LIMBS * EMBED_SIZEOF(unsigned int)));
}

// a set's spaced pairs into a request's, which fits ENGINE_SPACINGS spacings to the set's ODD_TEST_SPACINGS
static void odd_test_spaced(const unsigned int (*from)[ODD_TEST_SPACINGS],
                            unsigned int to[ENGINE_AXES][ENGINE_SPACINGS])
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = to, .bytes = ENGINE_AXES * ENGINE_SPACINGS * EMBED_SIZEOF(unsigned int),
               .val = 0);
    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = to[axis], .src = from[axis],
                   .bytes = ODD_TEST_SPACINGS * EMBED_SIZEOF(unsigned int));
    }
}

// the key's residual: the program residual_program writes, encoded, arranged and run on the one atom
static int odd_test_key(const unsigned int *extent, const OddTestOrders *orders, const OddTestDevice *device,
                        OddTestHost *host)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    EngineResidualRequest residual;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &residual, .bytes = EMBED_SIZEOF(residual), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = residual.smooth_orders, .src = orders->smooth,
               .bytes = EMBED_SIZEOF(residual.smooth_orders));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = residual.background_orders, .src = orders->background,
               .bytes = EMBED_SIZEOF(residual.background_orders));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = residual.comb, .src = orders->comb, .bytes = EMBED_SIZEOF(residual.comb));
    odd_test_spaced(orders->smooth_spaced, residual.smooth_spaced);
    odd_test_spaced(orders->background_spaced, residual.background_spaced);
    residual.error = &error;
    EngineStep program[RESIDUAL_STEPS];
    EngineKey math;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &math, .bytes = EMBED_SIZEOF(math), .val = 0);
    const KeymathEncodeRequest encode_request = {program, RESIDUAL_STEPS, &math, &error};
    int ok = (residual_program(&residual, program) == (long)RESIDUAL_STEPS) &&
             (keymath_encode(&encode_request) != KEYMATH_ERROR);
    EngineKeyLayout layout;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &layout, .bytes = EMBED_SIZEOF(layout), .val = 0);
    ok = ok && (key_schedule_layout(&math, &layout, &error) != KEY_SCHEDULE_ERROR);
    keymath_key_release(&math);
    Atom atom;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &atom, .bytes = EMBED_SIZEOF(atom), .val = 0);
    atom.lanes = device->volume;
    atom.depth = extent[0];
    atom.height = extent[1];
    atom.width = extent[2];
    if (s_odd_counting != 0)
    {
        // the key that stays while its run takes its own cells
        if (ok != 0)
        {
            odd_test_count(odd_test_held() + cycle_key_bytes(&layout) + cycle_run_bytes(&layout, &atom, 1ULL));
        }
        key_schedule_release(&layout);
        return 0;
    }
    CycleKey *key = EMBED_NULL;
    ok = ok && (cycle_key_load(&layout, &key, &error) != CYCLE_ERROR);
    key_schedule_release(&layout);
    const CycleRunRequest run = {key, &atom, 1ULL, ENGINE_RESIDUAL_LIMBS, device->key_out, &error};
    ok = ok && (cycle_run(&run) == 1L) && odd_test_read(device->key_out, extent[0] * extent[1] * extent[2], host);
    cycle_key_release(key);
    return ok;
}

static int odd_test_sweep(const unsigned int *extent, const OddTestOrders *orders, const OddTestDevice *device,
                          OddTestHost *host)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    UnitSweepRequest request;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &request, .bytes = EMBED_SIZEOF(request), .val = 0);
    request.device_volume = device->volume;
    request.depth = extent[0];
    request.height = extent[1];
    request.width = extent[2];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request.smooth_orders, .src = orders->smooth,
               .bytes = EMBED_SIZEOF(request.smooth_orders));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request.background_orders, .src = orders->background,
               .bytes = EMBED_SIZEOF(request.background_orders));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request.comb, .src = orders->comb, .bytes = EMBED_SIZEOF(request.comb));
    odd_test_spaced(orders->smooth_spaced, request.smooth_spaced);
    odd_test_spaced(orders->background_spaced, request.background_spaced);
    request.limbs = ENGINE_RESIDUAL_LIMBS;
    request.device_out = device->sweep_out;
    request.error = &error;
    if (s_odd_counting != 0)
    {
        odd_test_count(odd_test_held() + unit_sweep_bytes(&request));
        return 0;
    }
    return (unit_sweep_residual(&request) == 0L) &&
           odd_test_read(device->sweep_out, extent[0] * extent[1] * extent[2], host);
}

static void odd_test_case(SimResults *results, const unsigned int *extent, unsigned int orders, unsigned long long key,
                          const OddTestDevice *device, OddTestHost *host, OddTestResults *counts)
{
    const unsigned int voxels = extent[0] * extent[1] * extent[2];
    const OddTestOrders set = odd_test_orders(orders);
    for (unsigned int voxel = 0u; voxel < voxels; voxel += 1u)
    {
        const unsigned long long draw = sim_draw(key, voxel);
        // a remainder below the types' count fits unsigned int
        const unsigned int type = (unsigned int)(draw % ODD_TEST_TYPES);
        // the draw's bits past the type, masked to 16, fit unsigned int
        const unsigned int value =
            (type == 0u) ? 0u : ((type == 1u) ? 0xFFFFu : (unsigned int)((draw >> 8u) & 0xFFFFULL));
        // a value of at max 16 bits narrows to unsigned short exactly
        host->volume[voxel] = (unsigned short)value;
    }
    odd_test_expect(extent, &set, host);
    for (unsigned int voxel = 0u; voxel < voxels; voxel += 1u)
    {
        counts->nonzero += (host->expected[voxel] != 0LL) ? 1ULL : 0ULL;
    }
    counts->lanes += voxels;
    const int placed = odd_test_placed(device, host->volume, voxels);
    const int keyed = placed && odd_test_key(extent, &set, device, host);
    sim_check(results, keyed, "the key is encoded from the residual's program and run");
    const unsigned long long key_differ = keyed ? odd_test_differ(host, voxels) : voxels;
    sim_check(results, key_differ == 0ULL, "every lane of the key's residual is the residual's definition");
    const int swept = placed && odd_test_sweep(extent, &set, device, host);
    sim_check(results, swept, "the unit sweeps run on the same orders");
    const unsigned long long sweep_differ = swept ? odd_test_differ(host, voxels) : voxels;
    sim_check(results, sweep_differ == 0ULL, "every lane of the unit sweeps' residual is the residual's definition");
    counts->key_differ += key_differ;
    counts->sweep_differ += sweep_differ;
}

static void odd_test_report(SimResults *results, unsigned int orders, const OddTestResults *counts)
{
    mmgr_line_put(&results->line, "  smooth ");
    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
    {
        mmgr_line_ch(&results->line, (axis == 0u) ? '{' : ',');
        mmgr_line_decimal(&results->line, ODD_TEST_SMOOTH[orders][axis], 1u);
    }
    mmgr_line_put(&results->line, "} background ");
    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
    {
        mmgr_line_ch(&results->line, (axis == 0u) ? '{' : ',');
        mmgr_line_decimal(&results->line, ODD_TEST_BACKGROUND[orders][axis], 1u);
    }
    mmgr_line_put(&results->line, "} comb ");
    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
    {
        mmgr_line_ch(&results->line, (axis == 0u) ? '{' : ',');
        mmgr_line_decimal(&results->line, ODD_TEST_COMB[orders][axis], 1u);
    }
    mmgr_line_ch(&results->line, '}');
    // a spaced pair is written as axis:spacing, s for the smooth's and b for the background's
    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
    {
        for (unsigned int spacing = 0u; spacing < ODD_TEST_SPACINGS; spacing += 1u)
        {
            for (unsigned int pair = 0u; pair < ODD_TEST_SMOOTH_SPACED[orders][axis][spacing]; pair += 1u)
            {
                mmgr_line_put(&results->line, " s");
                mmgr_line_decimal(&results->line, axis, 1u);
                mmgr_line_ch(&results->line, ':');
                mmgr_line_decimal(&results->line, 1ULL << spacing, 1u);
            }
            for (unsigned int pair = 0u; pair < ODD_TEST_BACKGROUND_SPACED[orders][axis][spacing]; pair += 1u)
            {
                mmgr_line_put(&results->line, " b");
                mmgr_line_decimal(&results->line, axis, 1u);
                mmgr_line_ch(&results->line, ':');
                mmgr_line_decimal(&results->line, 1ULL << spacing, 1u);
            }
        }
    }
    mmgr_line_put(&results->line, ": ");
    mmgr_line_decimal(&results->line, counts->lanes, 1u);
    mmgr_line_put(&results->line, " lanes over the extents, ");
    mmgr_line_decimal(&results->line, counts->nonzero, 1u);
    mmgr_line_put(&results->line, " of them not zero; the key differs on ");
    mmgr_line_decimal(&results->line, counts->key_differ, 1u);
    mmgr_line_put(&results->line, ", the unit sweeps on ");
    mmgr_line_decimal(&results->line, counts->sweep_differ, 1u);
    mmgr_line_ch(&results->line, '\n');
    sim_flush(results);
}

// the lanes read back that are zero in every limb, over the voxels whose window of `taps` along the line lies inside it
static unsigned long long odd_test_inside_nonzero(const OddTestHost *host, unsigned int length, unsigned int taps)
{
    unsigned long long nonzero = 0ULL;
    const unsigned int start = taps / 2u;
    for (unsigned int voxel = start; (voxel + taps) <= (length + start); voxel += 1u)
    {
        unsigned int bits = 0u;
        for (unsigned int limb = 0u; limb < ENGINE_RESIDUAL_LIMBS; limb += 1u)
        {
            bits |= host->lanes[((embed_word)voxel * ENGINE_RESIDUAL_LIMBS) + limb];
        }
        nonzero += (bits != 0u) ? 1ULL : 0ULL;
    }
    return nonzero;
}

// a period of n planted along x: the comb of n sends it to a constant, and every lane whose window lies inside the line
// is zero on the key and on the unit sweeps; without the comb those lanes are not all zero
static void odd_test_period(SimResults *results, const OddTestDevice *device, OddTestHost *host)
{
    static const unsigned int PERIOD_TEST_VALUES[5] = {0u, 9000u, 300u, 65535u, 4242u};
    const unsigned int extent[ENGINE_AXES] = {1u, 1u, 41u};
    const unsigned int smooth[ENGINE_AXES] = {0u, 0u, 0u};
    const unsigned int background[ENGINE_AXES] = {0u, 0u, 4u};
    for (unsigned int period = 4u; period <= 5u; period += 1u)
    {
        for (unsigned int voxel = 0u; voxel < extent[2]; voxel += 1u)
        {
            // a value of at max 16 bits narrows to unsigned short exactly
            host->volume[voxel] = (unsigned short)PERIOD_TEST_VALUES[voxel % period];
        }
        const int placed = odd_test_placed(device, host->volume, extent[2]);
        const unsigned int combed[ENGINE_AXES] = {0u, 0u, period};
        const unsigned int bare[ENGINE_AXES] = {0u, 0u, 0u};
        const unsigned int taps = period + background[2];
        const OddTestOrders with_comb = {smooth, background, combed, ODD_TEST_NONE_SPACED, ODD_TEST_NONE_SPACED};
        const OddTestOrders without = {smooth, background, bare, ODD_TEST_NONE_SPACED, ODD_TEST_NONE_SPACED};
        const int key_combed = placed && odd_test_key(extent, &with_comb, device, host);
        const unsigned long long key_left = key_combed ? odd_test_inside_nonzero(host, extent[2], taps) : 1ULL;
        const int sweep_combed = placed && odd_test_sweep(extent, &with_comb, device, host);
        const unsigned long long sweep_left = sweep_combed ? odd_test_inside_nonzero(host, extent[2], taps) : 1ULL;
        const int key_bare = placed && odd_test_key(extent, &without, device, host);
        const unsigned long long bare_left =
            key_bare ? odd_test_inside_nonzero(host, extent[2], background[2] + 1u) : 0ULL;
        sim_check(results, (key_left == 0ULL) && (sweep_left == 0ULL),
                  "a comb of n sends a period of n to zero on every lane inside the line, key and unit sweeps alike");
        sim_check(results, bare_left != 0ULL, "without the comb the same lanes are not all zero");
        mmgr_line_put(&results->line, "  a period of ");
        mmgr_line_decimal(&results->line, period, 1u);
        mmgr_line_put(&results->line, " along 41 voxels: with its comb, ");
        mmgr_line_decimal(&results->line, key_left, 1u);
        mmgr_line_put(&results->line, " lanes inside are not zero on the key and ");
        mmgr_line_decimal(&results->line, sweep_left, 1u);
        mmgr_line_put(&results->line, " on the unit sweeps; without it, ");
        mmgr_line_decimal(&results->line, bare_left, 1u);
        mmgr_line_ch(&results->line, '\n');
        sim_flush(results);
    }
}

// an odd background order at each of the three sites: residual_program, the key's encoding and the unit sweeps
static void odd_test_errors(SimResults *results, const OddTestDevice *device)
{
    const unsigned int smooth[ENGINE_AXES] = {1u, 2u, 3u};
    const unsigned int background[ENGINE_AXES] = {2u, 3u, 2u};
    const unsigned int comb[ENGINE_AXES] = {0u, 4u, 0u};
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    EngineResidualRequest residual;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &residual, .bytes = EMBED_SIZEOF(residual), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = residual.smooth_orders, .src = smooth,
               .bytes = EMBED_SIZEOF(residual.smooth_orders));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = residual.background_orders, .src = background,
               .bytes = EMBED_SIZEOF(residual.background_orders));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = residual.comb, .src = comb, .bytes = EMBED_SIZEOF(residual.comb));
    residual.error = &error;
    EngineStep program[RESIDUAL_STEPS];
    sim_check(results,
              (residual_program(&residual, program) == RESIDUAL_ERROR) && (error.type == ENGINE_ERROR_REQUEST) &&
                  (error.module == ENGINE_MODULE_RESIDUAL),
              "an odd background order errors on the residual's program, a request error from residual");
    EMBED_CALL(memor.set, MemoriaCfg, .dst = program, .bytes = EMBED_SIZEOF(program), .val = 0);
    program[0].operation = ENGINE_COMB;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = program[0].orders, .src = comb, .bytes = EMBED_SIZEOF(program[0].orders));
    program[1].operation = ENGINE_SMOOTH;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = program[1].orders, .src = smooth,
               .bytes = EMBED_SIZEOF(program[1].orders));
    program[2].operation = ENGINE_SAVE;
    program[3].operation = ENGINE_SMOOTH;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = program[3].orders, .src = background,
               .bytes = EMBED_SIZEOF(program[3].orders));
    program[4].operation = ENGINE_SCALE_SUBTRACT;
    program[4].shift = background[0] + background[1] + background[2];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    EngineKey math;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &math, .bytes = EMBED_SIZEOF(math), .val = 0);
    // the five steps written here: the comb, the smooth, the retention, the background's smooth and the subtraction
    const KeymathEncodeRequest encode_request = {program, 5u, &math, &error};
    sim_check(results,
              (keymath_encode(&encode_request) == KEYMATH_ERROR) && (error.type == ENGINE_ERROR_REQUEST) &&
                  (error.module == ENGINE_MODULE_KEYMATH),
              "a subtraction of terms half a voxel apart errors on the encoding, a request error from keymath");
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    UnitSweepRequest request;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &request, .bytes = EMBED_SIZEOF(request), .val = 0);
    request.device_volume = device->volume;
    request.depth = ODD_TEST_EXTENT[3][0];
    request.height = ODD_TEST_EXTENT[3][1];
    request.width = ODD_TEST_EXTENT[3][2];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request.smooth_orders, .src = smooth,
               .bytes = EMBED_SIZEOF(request.smooth_orders));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request.background_orders, .src = background,
               .bytes = EMBED_SIZEOF(request.background_orders));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request.comb, .src = comb, .bytes = EMBED_SIZEOF(request.comb));
    request.limbs = ENGINE_RESIDUAL_LIMBS;
    request.device_out = device->sweep_out;
    request.error = &error;
    sim_check(results,
              (unit_sweep_residual(&request) == UNIT_SWEEP_ERROR) && (error.type == ENGINE_ERROR_REQUEST) &&
                  (error.module == ENGINE_MODULE_UNIT_SWEEP),
              "an odd background order errors on the unit sweeps, a request error from unit_sweep");
}

// every order set over every extent, and then the period
static void odd_test_cases(SimResults *results, const OddTestDevice *device, OddTestHost *host)
{
    for (unsigned int orders = 0u; orders < ODD_TEST_ORDER_SETS; orders += 1u)
    {
        OddTestResults counts;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &counts, .bytes = EMBED_SIZEOF(counts), .val = 0);
        for (unsigned int extent = 0u; extent < ODD_TEST_EXTENTS; extent += 1u)
        {
            const unsigned long long key = 0x0DD5ULL + ((unsigned long long)orders * ODD_TEST_EXTENTS) + extent;
            odd_test_case(results, ODD_TEST_EXTENT[extent], orders, key, device, host, &counts);
        }
        sim_check(results, counts.nonzero != 0ULL, "the residuals compared are not all zero");
        odd_test_report(results, orders, &counts);
    }
    odd_test_period(results, device, host);
}

int program_main(int count, char **arguments)
{
    char line_buffer[SIM_LINE_CAPACITY];
    SimResults results;
    sim_open(&results, line_buffer);
    OddTestHost *const host = (OddTestHost *)platform_cell_taken(
        EMBED_SIZEOF(OddTestHost), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    OddTestDevice device;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &device, .bytes = EMBED_SIZEOF(device), .val = 0);
    // The count pass runs the orders and the period on the host first, and the job declares the most that the device
    // holds at once. Its line has no buffer and writes nothing. Its checks stay apart from the run's
    SimResults counting = results;
    counting.line = mmgr_line_over(EMBED_NULL, 0u);
    s_odd_counting = 1;
    if (host != EMBED_NULL)
    {
        odd_test_cases(&counting, &device, host);
    }
    s_odd_counting = 0;
    const int admitted = sim_job_submit(&results, "residual_odd_test", count, arguments, s_odd_counted);
    const embed_word lane_words = (embed_word)ODD_TEST_VOXELS_MAX * ENGINE_RESIDUAL_LIMBS;
    const int passed = (admitted != 0) && (host != EMBED_NULL) &&
                       (platform_device_room_taken((embed_word)ODD_TEST_VOXELS_MAX * EMBED_SIZEOF(unsigned short),
                                                   platform_place_g_program_owner, 1, (void **)&device.volume)) &&
                       (platform_device_room_taken(lane_words * EMBED_SIZEOF(unsigned int),
                                                   platform_place_g_program_owner, 1, (void **)&device.key_out)) &&
                       (platform_device_room_taken(lane_words * EMBED_SIZEOF(unsigned int),
                                                   platform_place_g_program_owner, 1, (void **)&device.sweep_out));
    if (admitted != 0)
    {
        sim_check(&results, passed, "the test's buffers are allocated on the host and the device");
    }
    if (passed)
    {
        odd_test_cases(&results, &device, host);
        odd_test_errors(&results, &device);
    }
    if (admitted != 0)
    {
        platform_device_given(device.volume, platform_place_g_program_owner);
        platform_device_given(device.key_out, platform_place_g_program_owner);
        platform_device_given(device.sweep_out, platform_place_g_program_owner);
        unit_sweep_release();
    }
    platform_cell_released(host, platform_place_g_program_owner);
    return sim_close(&results, "residual odd test");
}

// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
//
// The period on the record machine against the period's kernels and against the host.
// - period_record_read, given a top, writes the agreement and the measurement period_read writes, word for word, on
//   lattices of three axes with a period planted along one, of odd and even extents, of an axis of extent 1, and of a
//   line long enough that the sort's radix route orders it;
// - each null draw of period_record_read and period_record_draw is the host's: each line keyed by period's line hash
//   of the content and the draw, the keys sorted with equal keys in step order, the line gathered, its agreement
//   counted and its strongest peak read, height for height;
// - a lattice of more than 2^31 voxels is refused before a lane is read.
// On a lattice of 30 x 640 x 640 it prints the microseconds of the reading and of one draw on each route. The test is
// one job on the device's tessera daemon.
#include "../../../../../../../includes/compute/period/period_internal.h"
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../includes/platform/platform_device.h"
#include "../../../../../../../src/cu/engine/analysis/period/period_record.h"
#include "sim.h"

#include "memoria_operor/memoria_operor.h"

#define RECORD_TEST_SHAPES 6u

#define RECORD_TEST_DRAWS 3ULL

#define RECORD_TEST_KEY 0x5045524FULL

// the timed lattice
#define RECORD_TEST_TIMED_Z 30ULL

#define RECORD_TEST_TIMED_YX 640ULL

typedef struct
{
    unsigned long long extent[3];
    unsigned int planted_axis;
    unsigned long long planted_period;
} RecordShape;

static const RecordShape s_record_shapes[RECORD_TEST_SHAPES] = {
    {{24ULL, 64ULL, 80ULL}, 2u, 5ULL}, {{7ULL, 33ULL, 129ULL}, 1u, 3ULL}, {{1ULL, 50ULL, 50ULL}, 2u, 0ULL},
    {{12ULL, 9ULL, 31ULL}, 0u, 2ULL},  {{9ULL, 40ULL, 41ULL}, 0u, 0ULL},  {{1ULL, 2ULL, 20000ULL}, 2u, 7ULL}};

static const RecordShape s_record_timed = {{RECORD_TEST_TIMED_Z, RECORD_TEST_TIMED_YX, RECORD_TEST_TIMED_YX}, 2u, 4ULL};

// the request of a shape for a count, which names its extent alone
static void record_shape_request(const RecordShape *shape, PeriodRequest *request)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = request, .bytes = EMBED_SIZEOF(*request), .val = 0);
    request->rank = 3u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request->extent, .src = shape->extent,
               .bytes = EMBED_SIZEOF(shape->extent));
}

// The most voxels and agreement entries of the shapes and the timed lattice, which the test reserves once after its
// submit
static void record_most(unsigned long long *voxels_most, unsigned long long *entries_most)
{
    *voxels_most = 0ULL;
    *entries_most = 0ULL;
    for (unsigned int at = 0u; at <= RECORD_TEST_SHAPES; at += 1u)
    {
        const RecordShape *const shape = (at < RECORD_TEST_SHAPES) ? &s_record_shapes[at] : &s_record_timed;
        const unsigned long long voxels = shape->extent[0] * shape->extent[1] * shape->extent[2];
        const unsigned long long entries = period_agreement_entries(3u, shape->extent);
        *voxels_most = (voxels > *voxels_most) ? voxels : *voxels_most;
        *entries_most = (entries > *entries_most) ? entries : *entries_most;
    }
}

// The most bytes that the test holds on the device at once. The pool of period_read comes first, at the most voxels
// and entries. Beside it, period_record_reserve loads the four programs and takes its cells at the most voxels. Then
// each shape, and the timed lattice, holds its lanes beside them with each run of period_record_read. The return is 0
// where a lattice does not count
static unsigned long long record_declared(void)
{
    unsigned long long voxels_most = 0ULL;
    unsigned long long entries_most = 0ULL;
    record_most(&voxels_most, &entries_most);
    const unsigned long long kernel = period_reserve_bytes(voxels_most, entries_most);
    PeriodRequest request;
    record_shape_request(&s_record_shapes[0], &request);
    const unsigned long long loads = period_record_bytes(&request, 0ULL);
    int counted = (kernel != 0ULL) && (loads != 0ULL);
    unsigned long long most = kernel + loads;
    for (unsigned int at = 0u; (counted != 0) && (at <= RECORD_TEST_SHAPES); at += 1u)
    {
        const RecordShape *const shape = (at < RECORD_TEST_SHAPES) ? &s_record_shapes[at] : &s_record_timed;
        const unsigned long long voxels = shape->extent[0] * shape->extent[1] * shape->extent[2];
        record_shape_request(shape, &request);
        const unsigned long long record = period_record_bytes(&request, voxels_most);
        const unsigned long long held = platform_cell_bytes(voxels * EMBED_SIZEOF(unsigned short)) + kernel + record;
        counted = record != 0ULL;
        most = (held > most) ? held : most;
    }
    return (counted != 0) ? most : 0ULL;
}

static unsigned int ref_round(unsigned int half, unsigned int key)
{
    unsigned int mixed = (half ^ key) * 0x9E3779B1u;
    mixed ^= mixed >> 15u;
    mixed *= 0x85EBCA77u;
    mixed ^= mixed >> 13u;
    return mixed;
}

static unsigned int ref_line_random(const PeriodShuffle *shuffle, unsigned long long line, unsigned int step)
{
    // the line's two 32-bit halves, each mixed in alone
    unsigned int hash = ref_round((unsigned int)line ^ shuffle->keys[0], shuffle->keys[1]);
    hash = ref_round(hash ^ (unsigned int)(line >> 32u), shuffle->keys[2]);
    return ref_round(hash ^ step, shuffle->keys[3]);
}

// the agreement along an axis of `data` positioned with `stride`, as the kernel counts it: each usable place and the
// place a lag on
static void ref_agreement(const unsigned short *data, unsigned long long voxels, unsigned long long stride,
                          unsigned long long extent, unsigned long long *same)
{
    const unsigned long long lags = extent / 2ULL;
    const unsigned long long usable = extent - lags;
    const unsigned long long outers = voxels / (extent * stride);
    for (unsigned long long lag = 1ULL; lag <= lags; lag += 1ULL)
    {
        unsigned long long count = 0ULL;
        for (unsigned long long outer = 0ULL; outer < outers; outer += 1ULL)
        {
            for (unsigned long long along = 0ULL; along < usable; along += 1ULL)
            {
                for (unsigned long long inner = 0ULL; inner < stride; inner += 1ULL)
                {
                    const unsigned long long voxel = (((outer * extent) + along) * stride) + inner;
                    count += (data[voxel] == data[voxel + (lag * stride)]) ? 1ULL : 0ULL;
                }
            }
        }
        same[lag - 1ULL] = count;
    }
}

typedef struct
{
    unsigned int key;
    unsigned int step;
} RefKeyed;

static int ref_keyed_order(const void *one, const void *other)
{
    const RefKeyed *const left = (const RefKeyed *)one;
    const RefKeyed *const right = (const RefKeyed *)other;
    if (left->key != right->key)
    {
        return (left->key > right->key) ? 1 : -1;
    }
    return (left->step > right->step) ? 1 : ((left->step < right->step) ? -1 : 0);
}

// the host's null draw on one axis: every line keyed, sorted by key and then by step, gathered line-major, and the
// strongest peak of its agreement
static int ref_null(const unsigned short *lanes, const PeriodLattice *lattice, const EngineSignum *content,
                    unsigned long long counter, unsigned int axis, PeriodMargin *height)
{
    const unsigned long long voxels = lattice->voxels;
    const unsigned long long extent = lattice->extent[axis];
    const unsigned long long stride = lattice->stride[axis];
    const unsigned long long lines = voxels / extent;
    unsigned short *const shuffled = (unsigned short *)platform_cell_taken(
        (embed_word)voxels * EMBED_SIZEOF(unsigned short), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    RefKeyed *const keyed = (RefKeyed *)platform_cell_taken((embed_word)extent * EMBED_SIZEOF(RefKeyed),
                                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long *const same =
        (unsigned long long *)platform_cell_cleared((embed_word)(extent / 2ULL) + 1u, EMBED_SIZEOF(unsigned long long),
                                                    platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((shuffled == EMBED_NULL) || (keyed == EMBED_NULL) || (same == EMBED_NULL))
    {
        platform_cell_released(shuffled, platform_place_g_program_owner);
        platform_cell_released(keyed, platform_place_g_program_owner);
        platform_cell_released(same, platform_place_g_program_owner);
        return 0;
    }
    PeriodShuffle shuffle;
    period_shuffle_fill(&shuffle, content, counter);
    for (unsigned long long line = 0ULL; line < lines; line += 1ULL)
    {
        const unsigned long long outer = line / stride;
        const unsigned long long inner = line % stride;
        for (unsigned long long step = 0ULL; step < extent; step += 1ULL)
        {
            // a step is below the extent, a 32-bit count
            keyed[step].key = ref_line_random(&shuffle, line, (unsigned int)step);
            keyed[step].step = (unsigned int)step;
        }
        {
            // the sort of MMgr, a merge through a temporary cell of every element
            void *const sort_scratch =
                platform_cell_taken((unsigned long long)((embed_word)extent) * (EMBED_SIZEOF(RefKeyed)),
                                    platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
            if (sort_scratch == EMBED_NULL)
            {
                platform_terminal_write(1, "the pool refused the cell of a sort\n", 36ULL);
                platform_process_ended(1);
            }
            (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = keyed, .bytes = EMBED_SIZEOF(RefKeyed),
                             .scratch = sort_scratch, .count = (embed_word)extent, .order = ref_keyed_order);
            platform_cell_released(sort_scratch, platform_place_g_program_owner);
        }
        for (unsigned long long at = 0ULL; at < extent; at += 1ULL)
        {
            shuffled[(line * extent) + at] = lanes[(((outer * extent) + keyed[at].step) * stride) + inner];
        }
    }
    ref_agreement(shuffled, voxels, 1ULL, extent, same);
    PeriodAxis drawn;
    period_axis_open(lattice, axis, &drawn);
    period_strongest(same, &drawn);
    height->numerator = (drawn.candidate != 0ULL) ? drawn.margin.numerator : 0ULL;
    height->denominator = drawn.pairs_per_lag;
    platform_cell_released(shuffled, platform_place_g_program_owner);
    platform_cell_released(keyed, platform_place_g_program_owner);
    platform_cell_released(same, platform_place_g_program_owner);
    return 1;
}

// a lattice with a period planted along one axis, each voxel the place along that axis modulo the period, or with
// none planted, each voxel one of three values drawn from its place
static void record_fill(const RecordShape *shape, unsigned short *lanes)
{
    const unsigned long long voxels = shape->extent[0] * shape->extent[1] * shape->extent[2];
    for (unsigned long long voxel = 0ULL; voxel < voxels; voxel += 1ULL)
    {
        const unsigned long long place[3] = {voxel / (shape->extent[1] * shape->extent[2]),
                                             (voxel / shape->extent[2]) % shape->extent[1], voxel % shape->extent[2]};
        const unsigned long long noise =
            (shape->planted_period == 0ULL) ? (sim_draw(RECORD_TEST_KEY, voxel) % 3ULL) : 0ULL;
        const unsigned long long phase =
            (shape->planted_period != 0ULL) ? (place[shape->planted_axis] % shape->planted_period) : 0ULL;
        // a phase and a noise below 256 make a 16-bit lane
        lanes[voxel] = (unsigned short)((phase << 8u) | noise);
    }
}

static void record_request(PeriodRequest *request, const unsigned short *device_lanes, const RecordShape *shape,
                           const EngineSignum *content, EngineError *error)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = request, .bytes = EMBED_SIZEOF(*request), .val = 0);
    request->lanes = device_lanes;
    request->rank = 3u;
    for (unsigned int axis = 0u; axis < 3u; axis += 1u)
    {
        request->extent[axis] = shape->extent[axis];
    }
    request->content = *content;
    request->error = error;
}

static unsigned long long record_now(void)
{
    // a microsecond is 1000 of the monotonic clock's nanoseconds
    return platform_clock_ns() / 1000ULL;
}

// one shape on both routes: the given-top reading word for word, then the draws against the host
static void record_shape(SimResults *results, const RecordShape *shape)
{
    const unsigned long long voxels = shape->extent[0] * shape->extent[1] * shape->extent[2];
    unsigned short *const lanes = (unsigned short *)platform_cell_taken(
        (embed_word)voxels * EMBED_SIZEOF(unsigned short), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned short *device_lanes = EMBED_NULL;
    int ok = (lanes != EMBED_NULL) &&
             sim_status_check(results,
                              !platform_device_room_taken(voxels * EMBED_SIZEOF(unsigned short),
                                                          platform_place_g_program_owner, 1, (void **)&device_lanes),
                              "the shape's lanes are allocated on the device");
    if (ok != 0)
    {
        record_fill(shape, lanes);
        ok = sim_status_check(results,
                              !platform_device_crossed_into(device_lanes, lanes, voxels * EMBED_SIZEOF(unsigned short)),
                              "the shape's lanes are copied to the device");
    }
    const EngineSignum content = sim_content(lanes, voxels, RECORD_TEST_KEY);
    const unsigned long long entries = period_agreement_entries(3u, shape->extent);
    unsigned long long *const kernel_agreement = (unsigned long long *)platform_cell_cleared(
        (embed_word)entries + 1u, 8u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long *const record_agreement = (unsigned long long *)platform_cell_cleared(
        (embed_word)entries + 1u, 8u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    PeriodMargin record_band[RECORD_TEST_DRAWS * 3ULL];
    ok = ok && (kernel_agreement != EMBED_NULL) && (record_agreement != EMBED_NULL);
    char what[256];
    const PeriodMargin top[3] = {{0ULL, 1ULL}, {0ULL, 1ULL}, {0ULL, 1ULL}};
    if (ok != 0)
    {
        EngineError kernel_error;
        EngineError record_error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &kernel_error, .bytes = EMBED_SIZEOF(kernel_error), .val = 0);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &record_error, .bytes = EMBED_SIZEOF(record_error), .val = 0);
        PeriodMeasurement kernel_measurement;
        PeriodMeasurement record_measurement;
        PeriodRequest request;
        record_request(&request, device_lanes, shape, &content, &kernel_error);
        request.null_top = top;
        request.agreement = kernel_agreement;
        request.agreement_capacity = entries;
        request.measurement = &kernel_measurement;
        const int kernel_read = period_read(&request) == 0L;
        record_request(&request, device_lanes, shape, &content, &record_error);
        request.null_top = top;
        request.agreement = record_agreement;
        request.agreement_capacity = entries;
        request.measurement = &record_measurement;
        const int record_read = period_record_read(&request) == 0L;
        {
            VerbaLinea buffer_line = mmgr_line_over(what, EMBED_SIZEOF(what));
            mmgr_line_decimal(&buffer_line, shape->extent[0], 1u);
            mmgr_line_put(&buffer_line, " x ");
            mmgr_line_decimal(&buffer_line, shape->extent[1], 1u);
            mmgr_line_put(&buffer_line, " x ");
            mmgr_line_decimal(&buffer_line, shape->extent[2], 1u);
            mmgr_line_put(&buffer_line, ": both routes read the lattice with a top given");
            (void)mmgr_line_finish(&buffer_line);
        }
        sim_check(results, kernel_read && record_read, what);
        {
            VerbaLinea buffer_line = mmgr_line_over(what, EMBED_SIZEOF(what));
            mmgr_line_decimal(&buffer_line, shape->extent[0], 1u);
            mmgr_line_put(&buffer_line, " x ");
            mmgr_line_decimal(&buffer_line, shape->extent[1], 1u);
            mmgr_line_put(&buffer_line, " x ");
            mmgr_line_decimal(&buffer_line, shape->extent[2], 1u);
            mmgr_line_put(&buffer_line, ": the record machine's agreement is the kernels' word for word");
            (void)mmgr_line_finish(&buffer_line);
        }
        sim_check(results,
                  kernel_read && record_read &&
                      (EMBED_CALL(memor.cmp, MemoriaCfg, .src = kernel_agreement, .other = record_agreement,
                                  .bytes = (embed_word)entries * EMBED_SIZEOF(unsigned long long)) == 0),
                  what);
        {
            VerbaLinea buffer_line = mmgr_line_over(what, EMBED_SIZEOF(what));
            mmgr_line_decimal(&buffer_line, shape->extent[0], 1u);
            mmgr_line_put(&buffer_line, " x ");
            mmgr_line_decimal(&buffer_line, shape->extent[1], 1u);
            mmgr_line_put(&buffer_line, " x ");
            mmgr_line_decimal(&buffer_line, shape->extent[2], 1u);
            mmgr_line_put(&buffer_line, ": the record machine's measurement is the kernels'");
            (void)mmgr_line_finish(&buffer_line);
        }
        sim_check(results,
                  kernel_read && record_read &&
                      (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &kernel_measurement, .other = &record_measurement,
                                  .bytes = EMBED_SIZEOF(PeriodMeasurement)) == 0),
                  what);
        if ((kernel_read != 0) && (record_read != 0) && (shape->planted_period != 0ULL))
        {
            {
                VerbaLinea buffer_line = mmgr_line_over(what, EMBED_SIZEOF(what));
                mmgr_line_decimal(&buffer_line, shape->extent[0], 1u);
                mmgr_line_put(&buffer_line, " x ");
                mmgr_line_decimal(&buffer_line, shape->extent[1], 1u);
                mmgr_line_put(&buffer_line, " x ");
                mmgr_line_decimal(&buffer_line, shape->extent[2], 1u);
                mmgr_line_put(&buffer_line, ": the planted period ");
                mmgr_line_decimal(&buffer_line, shape->planted_period, 1u);
                mmgr_line_put(&buffer_line, " is read along axis ");
                mmgr_line_decimal(&buffer_line, shape->planted_axis, 1u);
                (void)mmgr_line_finish(&buffer_line);
            }
            sim_check(results, record_measurement.axis[shape->planted_axis].period == shape->planted_period, what);
        }
    }
    // the draws: the reading's band and period_record_draw's heights against the host's
    if (ok != 0)
    {
        EngineError error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        PeriodMeasurement measurement;
        PeriodRequest request;
        record_request(&request, device_lanes, shape, &content, &error);
        request.draws = RECORD_TEST_DRAWS;
        request.band = record_band;
        request.band_capacity = RECORD_TEST_DRAWS * 3ULL;
        request.measurement = &measurement;
        const int read = period_record_read(&request) == 0L;
        {
            VerbaLinea buffer_line = mmgr_line_over(what, EMBED_SIZEOF(what));
            mmgr_line_decimal(&buffer_line, shape->extent[0], 1u);
            mmgr_line_put(&buffer_line, " x ");
            mmgr_line_decimal(&buffer_line, shape->extent[1], 1u);
            mmgr_line_put(&buffer_line, " x ");
            mmgr_line_decimal(&buffer_line, shape->extent[2], 1u);
            mmgr_line_put(&buffer_line, ": the record machine reads with ");
            mmgr_line_decimal(&buffer_line, RECORD_TEST_DRAWS, 1u);
            mmgr_line_put(&buffer_line, " draws of its own");
            (void)mmgr_line_finish(&buffer_line);
        }
        sim_check(results, read, what);
        PeriodLattice lattice;
        unsigned long long counted = 0ULL;
        const int filled = period_lattice_fill(&request, &lattice, &counted);
        int drawn_same = read && filled;
        // each axis's heights that are not zero, in the order the draws make them
        PeriodMargin drawn_band[RECORD_TEST_DRAWS * 3ULL];
        unsigned long long drawn_counts[3] = {0ULL, 0ULL, 0ULL};
        for (unsigned long long draw = 0ULL; (drawn_same != 0) && (draw < RECORD_TEST_DRAWS); draw += 1ULL)
        {
            PeriodMargin heights[3];
            record_request(&request, device_lanes, shape, &content, &error);
            drawn_same = period_record_draw(&request, draw, heights) == 0L;
            for (unsigned int axis = 0u; (drawn_same != 0) && (axis < 3u); axis += 1u)
            {
                PeriodMargin host;
                drawn_same = ref_null(lanes, &lattice, &content, (draw * 3ULL) + axis, axis, &host) &&
                             (host.numerator == heights[axis].numerator) &&
                             (host.denominator == heights[axis].denominator);
                if ((drawn_same != 0) && (heights[axis].numerator != 0ULL))
                {
                    drawn_band[(axis * RECORD_TEST_DRAWS) + drawn_counts[axis]] = heights[axis];
                    drawn_counts[axis] += 1ULL;
                }
            }
        }
        // the reading's band contains, axis by axis, the draws' heights that are not zero, sorted by period_select
        int band_same = drawn_same;
        for (unsigned int axis = 0u; (band_same != 0) && (axis < 3u); axis += 1u)
        {
            PeriodMargin *const drawn_axis = &drawn_band[axis * RECORD_TEST_DRAWS];
            {
                // the sort of MMgr, a merge through a temporary cell of every element
                void *const sort_scratch = platform_cell_taken((unsigned long long)((embed_word)drawn_counts[axis]) *
                                                                   (EMBED_SIZEOF(PeriodMargin)),
                                                               platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
                if (sort_scratch == EMBED_NULL)
                {
                    platform_terminal_write(1, "the pool refused the cell of a sort\n", 36ULL);
                    platform_process_ended(1);
                }
                (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = drawn_axis, .bytes = EMBED_SIZEOF(PeriodMargin),
                                 .scratch = sort_scratch, .count = (embed_word)drawn_counts[axis],
                                 .order = period_margin_compare);
                platform_cell_released(sort_scratch, platform_place_g_program_owner);
            }
            band_same =
                (measurement.axis[axis].band_count == drawn_counts[axis]) &&
                (EMBED_CALL(memor.cmp, MemoriaCfg, .src = drawn_axis, .other = &record_band[axis * RECORD_TEST_DRAWS],
                            .bytes = (embed_word)drawn_counts[axis] * EMBED_SIZEOF(PeriodMargin)) == 0);
        }
        {
            VerbaLinea buffer_line = mmgr_line_over(what, EMBED_SIZEOF(what));
            mmgr_line_decimal(&buffer_line, shape->extent[0], 1u);
            mmgr_line_put(&buffer_line, " x ");
            mmgr_line_decimal(&buffer_line, shape->extent[1], 1u);
            mmgr_line_put(&buffer_line, " x ");
            mmgr_line_decimal(&buffer_line, shape->extent[2], 1u);
            mmgr_line_put(&buffer_line, ": every draw's heights are the host's line by line null");
            (void)mmgr_line_finish(&buffer_line);
        }
        sim_check(results, drawn_same, what);
        {
            VerbaLinea buffer_line = mmgr_line_over(what, EMBED_SIZEOF(what));
            mmgr_line_decimal(&buffer_line, shape->extent[0], 1u);
            mmgr_line_put(&buffer_line, " x ");
            mmgr_line_decimal(&buffer_line, shape->extent[1], 1u);
            mmgr_line_put(&buffer_line, " x ");
            mmgr_line_decimal(&buffer_line, shape->extent[2], 1u);
            mmgr_line_put(&buffer_line, ": the reading's band contains the draws' heights");
            (void)mmgr_line_finish(&buffer_line);
        }
        sim_check(results, band_same, what);
    }
    platform_device_given(device_lanes, platform_place_g_program_owner);
    platform_cell_released(lanes, platform_place_g_program_owner);
    platform_cell_released(kernel_agreement, platform_place_g_program_owner);
    platform_cell_released(record_agreement, platform_place_g_program_owner);
}

// the reading and one draw on each route over a lattice of 30 x 640 x 640, in microseconds
static void record_timed(SimResults *results)
{
    const RecordShape shape = s_record_timed;
    const unsigned long long voxels = shape.extent[0] * shape.extent[1] * shape.extent[2];
    unsigned short *const lanes = (unsigned short *)platform_cell_taken(
        (embed_word)voxels * EMBED_SIZEOF(unsigned short), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned short *device_lanes = EMBED_NULL;
    int ok = (lanes != EMBED_NULL) &&
             sim_status_check(results,
                              !platform_device_room_taken(voxels * EMBED_SIZEOF(unsigned short),
                                                          platform_place_g_program_owner, 1, (void **)&device_lanes),
                              "the timed lattice is allocated on the device");
    if (ok != 0)
    {
        record_fill(&shape, lanes);
        ok = sim_status_check(results,
                              !platform_device_crossed_into(device_lanes, lanes, voxels * EMBED_SIZEOF(unsigned short)),
                              "the timed lattice is copied to the device");
    }
    const EngineSignum content = sim_content(lanes, voxels, RECORD_TEST_KEY);
    const PeriodMargin top[3] = {{0ULL, 1ULL}, {0ULL, 1ULL}, {0ULL, 1ULL}};
    unsigned long long spent[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    int done[4] = {0, 0, 0, 0};
    for (unsigned int route = 0u; (ok != 0) && (route < 4u); route += 1u)
    {
        EngineError error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        PeriodMeasurement measurement;
        PeriodMargin heights[3];
        PeriodRequest request;
        record_request(&request, device_lanes, &shape, &content, &error);
        request.measurement = &measurement;
        if (route < 2u)
        {
            request.null_top = top;
        }
        const unsigned long long began = record_now();
        done[route] = (route == 0u)   ? (period_read(&request) == 0L)
                      : (route == 1u) ? (period_record_read(&request) == 0L)
                      : (route == 2u) ? (period_draw(&request, 0ULL, heights) == 0L)
                                      : (period_record_draw(&request, 0ULL, heights) == 0L);
        spent[route] = record_now() - began;
    }
    sim_check(results, done[0] && done[1] && done[2] && done[3], "30 x 640 x 640: every route runs");
    VerbaLinea *const line = &results->line;
    const char *const names[4] = {"period_read", "period_record_read", "period_draw", "period_record_draw"};
    for (unsigned int route = 0u; route < 4u; route += 1u)
    {
        mmgr_line_put(line, "  30 x 640 x 640: ");
        mmgr_line_put(line, names[route]);
        mmgr_line_put(line, " ");
        mmgr_line_decimal(line, spent[route], 1u);
        mmgr_line_put(line, " us\n");
    }
    platform_device_given(device_lanes, platform_place_g_program_owner);
    platform_cell_released(lanes, platform_place_g_program_owner);
}

int program_main(int count, char **arguments)
{
    char line_buffer[SIM_LINE_CAPACITY];
    SimResults results;
    sim_open(&results, line_buffer);
    const unsigned long long declared = record_declared();
    sim_check(&results, declared != 0ULL, "the test counts the bytes of each lattice on the device");
    int ok = (declared != 0ULL) && sim_job_submit(&results, "period_record_test", count, arguments, declared);
    if (ok != 0)
    {
        unsigned long long voxels_most = 0ULL;
        unsigned long long entries_most = 0ULL;
        record_most(&voxels_most, &entries_most);
        EngineError error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        ok = period_reserve(voxels_most, entries_most, &error) && period_record_reserve(voxels_most, &error);
        sim_check(&results, ok, "the test reserves the cells of both periods once, at its most voxels");
    }
    for (unsigned int shape = 0u; (ok != 0) && (shape < RECORD_TEST_SHAPES); shape += 1u)
    {
        record_shape(&results, &s_record_shapes[shape]);
        sim_flush(&results);
    }
    // a lattice past 2^31 voxels is refused before its lanes are read
    if (ok != 0)
    {
        EngineError error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        PeriodMeasurement measurement;
        PeriodRequest request;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &request, .bytes = EMBED_SIZEOF(request), .val = 0);
        request.lanes = (const unsigned short *)&error;
        request.rank = 2u;
        request.extent[0] = 2ULL;
        request.extent[1] = (1ULL << 30u) + 1ULL;
        request.measurement = &measurement;
        request.error = &error;
        sim_check(&results, period_record_read(&request) == PERIOD_ERROR,
                  "a lattice of more than 2^31 voxels is refused");
    }
    if (ok != 0)
    {
        record_timed(&results);
    }
    period_record_release();
    return sim_close(&results, "period record test");
}

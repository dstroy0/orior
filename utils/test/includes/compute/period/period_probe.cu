// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
//
// Calls period_read and period_draw (includes/compute/period/) on the requests a file contains and prints
// each measurement in full, every count and every ratio as its exact numerator and denominator. It is the engine's side
// of archive/utils/test/src/python/engine/analysis/period/period_test.py, which writes the file and reads these lines
// against measure/period.py.
//
//   period_probe <requests file>
//
// The file contains records one after another, every field little endian:
//   u32 magic 0x31445250, u32 mode (0 period_read, 1 period_draw), u32 rank, u32 has_null_top,
//   u64 extent[8], u64 draws (period_draw's draw number in mode 1), u8 content[32],
//   u64 null_top[8][2] (numerator, denominator), u64 lane count, u16 lanes[lane count].
// A lane count of 0 still passes the engine one device lane, since a request in error reads none.
//
// The probe is a job on the device's tessera daemon (sims/cu/sim_job.cu). It reads the file once to size its
// declaration, submits the job, and then runs the records.
//
// Each record prints "case <n> mode <read|draw> status <s>", the measurement's lines when the status is 0, and "end".

#include "../../../../../includes/compute/period/period.h"
#include "../../../../../includes/platform/platform.h"
#include "sim.h"

#include "../../../../../includes/platform/platform_device.h"
#include "memoria_operor/memoria_operor.h"

#define PROBE_MAGIC 0x31445250u
#define PROBE_BAND_MAX (1ULL << 24u)

typedef struct
{
    unsigned int magic;
    unsigned int mode;
    unsigned int rank;
    unsigned int has_null_top;
    unsigned long long extent[ENGINE_ARRAY_RANK];
    unsigned long long draws;
    unsigned char content[ENGINE_SIGNUM_BYTES];
    PeriodMargin null_top[ENGINE_ARRAY_RANK];
    unsigned long long lane_count;
} ProbeRecord;

static int probe_take(PlatformFile *file, void *into, embed_word bytes)
{
    return platform_file_read_items(into, 1u, bytes, file) == bytes;
}

// the record's fixed fields in the file's order; 0 at the end of the file
static int probe_record(PlatformFile *file, ProbeRecord *record)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = record, .bytes = EMBED_SIZEOF(*record), .val = 0);
    if (!probe_take(file, &record->magic, EMBED_SIZEOF(record->magic)))
    {
        return 0;
    }
    int ok = (record->magic == PROBE_MAGIC) && probe_take(file, &record->mode, EMBED_SIZEOF(record->mode)) &&
             probe_take(file, &record->rank, EMBED_SIZEOF(record->rank)) &&
             probe_take(file, &record->has_null_top, EMBED_SIZEOF(record->has_null_top));
    for (unsigned int axis = 0u; ok && (axis < ENGINE_ARRAY_RANK); axis += 1u)
    {
        ok = probe_take(file, &record->extent[axis], EMBED_SIZEOF(record->extent[axis]));
    }
    ok = ok && probe_take(file, &record->draws, EMBED_SIZEOF(record->draws)) &&
         probe_take(file, record->content, EMBED_SIZEOF(record->content));
    for (unsigned int axis = 0u; ok && (axis < ENGINE_ARRAY_RANK); axis += 1u)
    {
        ok = probe_take(file, &record->null_top[axis].numerator, EMBED_SIZEOF(unsigned long long)) &&
             probe_take(file, &record->null_top[axis].denominator, EMBED_SIZEOF(unsigned long long));
    }
    ok = ok && probe_take(file, &record->lane_count, EMBED_SIZEOF(record->lane_count));
    return ok ? 1 : -1;
}

static int probe_skip(PlatformFile *file, unsigned long long bytes)
{
    unsigned char discard[4096];
    while (bytes != 0ULL)
    {
        const embed_word step = (bytes < EMBED_SIZEOF(discard)) ? (embed_word)bytes : EMBED_SIZEOF(discard);
        if (!probe_take(file, discard, step))
        {
            return 0;
        }
        bytes -= step;
    }
    return 1;
}

// The bytes the job declares: the cell of the device lanes that the largest record copies, beside
// period_reserve_bytes for the max voxels and the max agreement entries of the records it can contain (a job over
// several extents declares the pool for the max of each). The max voxels and entries go into `voxels_most` and
// `entries_most`, at which the probe reserves the pool once. 0 when a record is malformed.
static unsigned long long probe_declared(PlatformFile *file, unsigned long long *voxels_most,
                                         unsigned long long *entries_most)
{
    unsigned long long lane_bytes_max = EMBED_SIZEOF(unsigned short);
    unsigned long long voxels_max = 0ULL;
    unsigned long long entries_max = 0ULL;
    for (;;)
    {
        ProbeRecord record;
        const int read = probe_record(file, &record);
        if (read == 0)
        {
            break;
        }
        const unsigned long long lane_bytes = record.lane_count * EMBED_SIZEOF(unsigned short);
        if ((read < 0) || !probe_skip(file, lane_bytes))
        {
            return 0ULL;
        }
        lane_bytes_max = (lane_bytes > lane_bytes_max) ? lane_bytes : lane_bytes_max;
        const unsigned int bounded_rank = (record.rank < ENGINE_ARRAY_RANK) ? record.rank : ENGINE_ARRAY_RANK;
        unsigned long long voxels = (bounded_rank != 0u) ? 1ULL : 0ULL;
        for (unsigned int axis = 0u; axis < bounded_rank; axis += 1u)
        {
            const unsigned long long extent = record.extent[axis];
            // saturates at 2^64 - 1, which period_reserve_bytes takes as more voxels than the calls cover
            voxels = ((extent != 0ULL) && (voxels > (~0ULL / extent))) ? ~0ULL : (voxels * extent);
        }
        const unsigned long long entries = period_agreement_entries(bounded_rank, record.extent);
        if (period_reserve_bytes(voxels, entries) != 0ULL)
        {
            voxels_max = (voxels > voxels_max) ? voxels : voxels_max;
            entries_max = (entries > entries_max) ? entries : entries_max;
        }
    }
    // the lanes are a cell of their own
    *voxels_most = voxels_max;
    *entries_most = entries_max;
    return platform_cell_bytes(lane_bytes_max) + period_reserve_bytes(voxels_max, entries_max);
}

static void probe_margin(const char *name, const PeriodMargin *margin)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, " ");
    mmgr_line_put(output_line, name);
    mmgr_line_put(output_line, " ");
    mmgr_line_decimal(output_line, margin->numerator, 1u);
    mmgr_line_put(output_line, "/");
    mmgr_line_decimal(output_line, margin->denominator, 1u);
    platform_line_out_ended();
}

static void probe_measurement(const PeriodMeasurement *measurement, const unsigned long long *agreement,
                              unsigned long long entries, const PeriodMargin *band, unsigned long long band_entries)
{
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "measurement rank ");
        mmgr_line_decimal(output_line, measurement->rank, 1u);
        mmgr_line_put(output_line, " voxels ");
        mmgr_line_decimal(output_line, measurement->voxels, 1u);
        mmgr_line_put(output_line, " collisions ");
        mmgr_line_decimal(output_line, measurement->collisions, 1u);
        mmgr_line_put(output_line, " draws ");
        mmgr_line_decimal(output_line, measurement->draws, 1u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    for (unsigned int axis = 0u; axis < measurement->rank; axis += 1u)
    {
        const PeriodAxis *const measured = &measurement->axis[axis];
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "axis ");
            mmgr_line_decimal(output_line, axis, 1u);
            mmgr_line_put(output_line, " extent ");
            mmgr_line_decimal(output_line, measured->extent, 1u);
            mmgr_line_put(output_line, " period ");
            mmgr_line_decimal(output_line, measured->period, 1u);
            mmgr_line_put(output_line, " candidate ");
            mmgr_line_decimal(output_line, measured->candidate, 1u);
            mmgr_line_put(output_line, " lags ");
            mmgr_line_decimal(output_line, measured->lags, 1u);
            mmgr_line_put(output_line, " pairs ");
            mmgr_line_decimal(output_line, measured->pairs_per_lag, 1u);
            mmgr_line_put(output_line, " at ");
            mmgr_line_decimal(output_line, measured->agreement_at_candidate, 1u);
            mmgr_line_put(output_line, " beside ");
            mmgr_line_decimal(output_line, measured->agreement_beside_candidate, 1u);
            mmgr_line_put(output_line, " doubled ");
            mmgr_line_decimal(output_line, measured->agreement_at_double, 1u);
            mmgr_line_put(output_line, " beside_double ");
            mmgr_line_decimal(output_line, measured->agreement_beside_double, 1u);
            platform_line_out_ended();
        }
        probe_margin("margin", &measured->margin);
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, " band_count ");
            mmgr_line_decimal(output_line, measured->band_count, 1u);
            platform_line_out_ended();
        }
        probe_margin("bottom", &measured->band_bottom);
        probe_margin("top", &measured->band_top);
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "agreement ");
        mmgr_line_decimal(output_line, entries, 1u);
        platform_line_out_ended();
    }
    for (unsigned long long entry = 0ULL; entry < entries; entry += 1ULL)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal(output_line, agreement[entry], 1u);
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\nband ");
        mmgr_line_decimal(output_line, band_entries, 1u);
        platform_line_out_ended();
    }
    for (unsigned long long entry = 0ULL; entry < band_entries; entry += 1ULL)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal(output_line, band[entry].numerator, 1u);
        mmgr_line_put(output_line, "/");
        mmgr_line_decimal(output_line, band[entry].denominator, 1u);
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

static int probe_run(const ProbeRecord *record, const unsigned short *lanes, unsigned long long number)
{
    const unsigned long long device_lane_count = (record->lane_count != 0ULL) ? record->lane_count : 1ULL;
    unsigned short *device_lanes = EMBED_NULL;
    if (!platform_device_room_taken((embed_word)device_lane_count * EMBED_SIZEOF(unsigned short),
                                    platform_place_g_program_owner, 1, (void **)&device_lanes))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "case ");
            mmgr_line_decimal(output_line, number, 1u);
            mmgr_line_put(output_line, " device lanes not allocated");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0;
    }
    int ok = platform_device_filled(device_lanes, (unsigned char)(0),
                                    (embed_word)device_lane_count * EMBED_SIZEOF(unsigned short));
    if (ok && (record->lane_count != 0ULL))
    {
        ok = platform_device_crossed_into(device_lanes, lanes,
                                          (embed_word)record->lane_count * EMBED_SIZEOF(unsigned short));
    }
    const unsigned int bounded_rank = (record->rank < ENGINE_ARRAY_RANK) ? record->rank : ENGINE_ARRAY_RANK;
    const unsigned long long entries = period_agreement_entries(bounded_rank, record->extent);
    const unsigned long long band_entries = record->draws * bounded_rank;
    unsigned long long *const agreement =
        (unsigned long long *)platform_cell_cleared((embed_word)(entries + 1ULL), EMBED_SIZEOF(unsigned long long),
                                                    platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    // a band past the max this probe supports is passed as none, which only a request in error requests
    PeriodMargin *const band =
        (band_entries <= PROBE_BAND_MAX)
            ? (PeriodMargin *)platform_cell_cleared((embed_word)(band_entries + 1ULL), EMBED_SIZEOF(PeriodMargin),
                                                    platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
            : EMBED_NULL;
    PeriodMargin heights[ENGINE_ARRAY_RANK];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = heights, .bytes = EMBED_SIZEOF(heights), .val = 0);
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    PeriodMeasurement measurement;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &measurement, .bytes = EMBED_SIZEOF(measurement), .val = 0);
    PeriodRequest request;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &request, .bytes = EMBED_SIZEOF(request), .val = 0);
    request.lanes = device_lanes;
    request.rank = record->rank;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request.extent, .src = record->extent,
               .bytes = EMBED_SIZEOF(request.extent));
    request.draws = (record->mode == 0u) ? record->draws : 0ULL;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request.content.bytes, .src = record->content,
               .bytes = EMBED_SIZEOF(request.content.bytes));
    request.null_top = (record->has_null_top != 0u) ? record->null_top : EMBED_NULL;
    request.agreement = agreement;
    request.agreement_capacity = entries;
    request.band = band;
    request.band_capacity = (band != EMBED_NULL) ? band_entries : 0ULL;
    request.measurement = &measurement;
    request.error = &error;
    long status = -2L;
    if (ok && (agreement != EMBED_NULL))
    {
        status = (record->mode == 0u) ? period_read(&request) : period_draw(&request, record->draws, heights);
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "case ");
        mmgr_line_decimal(output_line, number, 1u);
        mmgr_line_put(output_line, " mode ");
        mmgr_line_put(output_line, (record->mode == 0u) ? "read" : "draw");
        mmgr_line_put(output_line, " status ");
        mmgr_line_decimal_signed(output_line, status);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    if ((status == 0L) && (record->mode == 0u))
    {
        probe_measurement(&measurement, agreement, entries, band, (band != EMBED_NULL) ? band_entries : 0ULL);
    }
    else if (status == 0L)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "heights ");
            mmgr_line_decimal(output_line, bounded_rank, 1u);
            platform_line_out_ended();
        }
        for (unsigned int axis = 0u; axis < bounded_rank; axis += 1u)
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal(output_line, heights[axis].numerator, 1u);
            mmgr_line_put(output_line, "/");
            mmgr_line_decimal(output_line, heights[axis].denominator, 1u);
            platform_line_out_ended();
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    else
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "error type ");
        mmgr_line_decimal_signed(output_line, (int)error.type);
        mmgr_line_put(output_line, " module ");
        mmgr_line_decimal_signed(output_line, (int)error.module);
        mmgr_line_put(output_line, " site ");
        mmgr_line_decimal(output_line, error.site, 1u);
        mmgr_line_put(output_line, " status ");
        mmgr_line_decimal_signed(output_line, (int)error.status);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "end");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    platform_cell_released(agreement, platform_place_g_program_owner);
    platform_cell_released(band, platform_place_g_program_owner);
    platform_device_given(device_lanes, platform_place_g_program_owner);
    return 1;
}

int program_main(int count, char **arguments)
{
    if (count != 2)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "usage: period_probe <requests file>");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 2;
    }
    PlatformFile *const file = platform_file_open(arguments[1], "rb");
    if (file == EMBED_NULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "period_probe: ");
            mmgr_line_put(output_line, arguments[1]);
            mmgr_line_put(output_line, " not opened");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 2;
    }
    unsigned long long voxels_most = 0ULL;
    unsigned long long entries_most = 0ULL;
    const unsigned long long declared = probe_declared(file, &voxels_most, &entries_most);
    (void)platform_file_seek(file, 0LL, PLATFORM_FILE_FROM_START);
    if (declared == 0ULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "period_probe: a record in ");
            mmgr_line_put(output_line, arguments[1]);
            mmgr_line_put(output_line, " is malformed");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_file_close(file);
        return 2;
    }
    char line_buffer[SIM_LINE_CAPACITY];
    SimResults results;
    sim_open(&results, line_buffer);
    if (sim_job_submit(&results, "period_probe", count, arguments, declared) == 0)
    {
        platform_file_close(file);
        return sim_close(&results, "period probe");
    }
    // a probe with no record that the pool covers reserves nothing
    EngineError reserve_error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &reserve_error, .bytes = EMBED_SIZEOF(reserve_error), .val = 0);
    int ok = (voxels_most == 0ULL) || period_reserve(voxels_most, entries_most, &reserve_error);
    sim_check(&results, ok, "the probe reserves the period pool once, at its most voxels and entries");
    unsigned long long number = 0ULL;
    for (;;)
    {
        ProbeRecord record;
        const int read = probe_record(file, &record);
        if (read == 0)
        {
            break;
        }
        unsigned short *const lanes =
            (unsigned short *)platform_cell_taken((embed_word)(record.lane_count + 1ULL) * EMBED_SIZEOF(unsigned short),
                                                  platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        if ((read < 0) || (lanes == EMBED_NULL) ||
            !probe_take(file, lanes, (embed_word)record.lane_count * EMBED_SIZEOF(unsigned short)))
        {
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "period_probe: record ");
                mmgr_line_decimal(output_line, number, 1u);
                mmgr_line_put(output_line, " is malformed");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            platform_cell_released(lanes, platform_place_g_program_owner);
            ok = 0;
            break;
        }
        ok = probe_run(&record, lanes, number) && ok;
        platform_cell_released(lanes, platform_place_g_program_owner);
        number += 1ULL;
        platform_line_flushed();
    }
    platform_file_close(file);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "records ");
        mmgr_line_decimal(output_line, number, 1u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    const int closed = sim_close(&results, "period probe");
    return (ok && (closed == 0)) ? 0 : 1;
}

// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// noise_periodic_bench.c: the offer of the reader of periodic interference on each source of the call. The bench reads
// each source as arto reads it. Kcr prices the crystal of its samples. Then period reads the period of the rows and
// of the columns.
//
// For each axis with a period, the term is the profile of one period. Kcr prices the profile as a crystal of its own,
// head and all. The bench shifts the term as the sieve of arto -N shifts each term. Kcr then prices the rest as a
// crystal. The offer is the profile, the two bytes of p, the two bytes of the shift and the rest. Each offer stands
// alone, with no term kept before it.
//
// Last, the restore puts the term back, and the bench compares each sample with the source. No other coder takes
// part, and the bench writes no file. It links the parts of arto in place of its command line:
//
//     utils/bench/noise_periodic/noise_periodic_bench.sh <source>...
#include "../../../includes/compute/entry/entry_crystal.h"
#include "../../../includes/compute/instrument/noise_catalog/noise_periodic.h"
#include "../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the pool of the run, as the pool of arto where no -M names one. It takes its pages only as the program touches them
static const unsigned long long s_pool_bytes = 1ULL << 33;

#define NOISE_PERIODIC_BENCH_PLACE platform_place_g_program_owner
#define NOISE_PERIODIC_BENCH_LINE_BYTES 2048u
// the bytes of p and of the shift, each one word of the lane
#define NOISE_PERIODIC_BENCH_WORD_BYTES 2ULL

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return s_pool_bytes;
}

static void noise_periodic_bench_said(VerbaLinea *line)
{
    if (mmgr_line_ok(line))
    {
        const size_t length = mmgr_line_finish(line);
        platform_terminal_write(0, line->out, length);
    }
}

// the bytes of the crystal of `lanes` over `extent`, head and all, as krep writes it
static int noise_periodic_bench_priced(const unsigned short *lanes, const unsigned long long extent[4],
                                       unsigned long long *bytes, EngineError *error)
{
    CompressionCells cells;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &cells, .bytes = sizeof(cells), .val = 0);
    EngineStream stream;
    unsigned int floors = 0u;
    const int ok = entry_iapx_encode(lanes, extent, 1u, &cells, &stream, &floors, error);
    if (ok != 0)
    {
        *bytes = krep_crystal_bytes(&stream, NULL);
    }
    compression_cells_release(&cells);
    return ok;
}

// One axis's offer, the term priced and stripped, the rest priced, then the term restored. `differ` takes the count of
// the samples that differ from `source` after the restore
static int noise_periodic_bench_offer(NoiseField *field, const unsigned short *source, unsigned int axis,
                                      unsigned long long period, unsigned long long start, EngineError *error,
                                      unsigned long long *differ)
{
    const unsigned long long length = (axis == NOISE_AXIS_ROW) ? field->rows : field->columns;
    const unsigned long long depth = length * field->frames;
    unsigned short *const profile = (unsigned short *)platform_cell_taken(
        period * sizeof(unsigned short), NOISE_PERIODIC_BENCH_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned short *const values = (profile != NULL)
                                       ? (unsigned short *)platform_cell_taken(depth * sizeof(unsigned short),
                                                                               NOISE_PERIODIC_BENCH_PLACE,
                                                                               PLATFORM_TIER_TEMPORARY)
                                       : NULL;
    const NoiseTerm term = {.shape = NOISE_SHAPE_DEPTH, .axis = axis, .values = values};
    long long lowest = 0LL;
    unsigned long long term_bytes = 0ULL;
    unsigned long long rest_bytes = 0ULL;
    int ok = (values != NULL) && noise_profile_read(field, axis, period, profile, NOISE_PERIODIC_BENCH_PLACE);
    const unsigned long long profile_extent[4] = {1ULL, 1ULL, 1ULL, period};
    ok = ok && noise_periodic_bench_priced(profile, profile_extent, &term_bytes, error);
    if (ok != 0)
    {
        noise_profile_depth(field, axis, period, profile, values);
        ok = noise_term_lowest(field, &term, &lowest);
    }
    for (unsigned long long at = 0ULL; (ok != 0) && (at < depth); at += 1ULL)
    {
        // the shift is an exact integer, and the lane takes it modulo 65,536 as the strip does
        values[at] = (unsigned short)(values[at] + (unsigned short)lowest);
    }
    const unsigned long long field_extent[4] = {field->frames, 1ULL, field->rows, field->columns};
    const int stripped = ok && noise_term_stripped(field, &term);
    ok = stripped && noise_periodic_bench_priced(field->samples, field_extent, &rest_bytes, error);
    if (stripped != 0)
    {
        (void)noise_term_restored(field, &term);
    }
    const unsigned long long count = (unsigned long long)field->frames * field->rows * field->columns;
    *differ = 0ULL;
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        *differ += (field->samples[at] != source[at]) ? 1ULL : 0ULL;
    }
    const unsigned long long offer = term_bytes + NOISE_PERIODIC_BENCH_WORD_BYTES + NOISE_PERIODIC_BENCH_WORD_BYTES +
                                     rest_bytes;
    char text[NOISE_PERIODIC_BENCH_LINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, sizeof(text));
    mmgr_line_put(&line, (axis == NOISE_AXIS_ROW) ? "  rows: p " : "  columns: p ");
    mmgr_line_decimal(&line, period, 1u);
    mmgr_line_put(&line, ", the term ");
    mmgr_line_decimal(&line, term_bytes, 1u);
    mmgr_line_put(&line, " bytes, the rest ");
    mmgr_line_decimal(&line, rest_bytes, 1u);
    mmgr_line_put(&line, ", the offer ");
    mmgr_line_decimal(&line, offer, 1u);
    mmgr_line_put(&line, " against kcr ");
    mmgr_line_decimal(&line, start, 1u);
    mmgr_line_put(&line, (offer < start) ? ": under by " : ": over by ");
    mmgr_line_decimal(&line, (offer < start) ? (start - offer) : (offer - start), 1u);
    mmgr_line_put(&line, ok ? "\n" : ", failed\n");
    noise_periodic_bench_said(&line);
    platform_cell_released(values, NOISE_PERIODIC_BENCH_PLACE);
    platform_cell_released(profile, NOISE_PERIODIC_BENCH_PLACE);
    return ok;
}

// One source: its crystal, its periods and an offer for each axis with a period
static int noise_periodic_bench_source(const char *path)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    EngineSideBytes side;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &side, .bytes = sizeof(side), .val = 0);
    EngineParent parent;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &parent, .bytes = sizeof(parent), .val = 0);
    unsigned long long lane_offset = 0ULL;
    const EngineSourceRequest request = {
        .path = path, .side = &side, .lane_offset = &lane_offset, .parent = &parent, .error = &error};
    unsigned long long extent[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    unsigned short *lanes = NULL;
    if (engine_source_read(&request, extent, &lanes) != 0L)
    {
        krep_side_release(&side);
        return 0;
    }
    const unsigned long long count = entry_lanes(extent);
    NoiseField field = {.samples = lanes,
                        .frames = (unsigned int)(extent[0] * extent[1]),
                        .rows = (unsigned int)extent[2],
                        .columns = (unsigned int)extent[3]};
    const unsigned long long field_extent[4] = {field.frames, 1ULL, field.rows, field.columns};
    unsigned short *const source = (unsigned short *)platform_cell_taken(
        count * sizeof(unsigned short), NOISE_PERIODIC_BENCH_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned long long start = 0ULL;
    unsigned long long periods[2] = {0ULL, 0ULL};
    int ok = (entry_parent_planes(parent.element) == 1u) && (source != NULL) &&
             noise_periodic_bench_priced(lanes, field_extent, &start, &error);
    if (ok != 0)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = source, .src = lanes, .bytes = (size_t)count * sizeof(unsigned short));
    }
    const unsigned long long begun = platform_epoch_microseconds();
    ok = ok && noise_periods_read(&field, periods, &error);
    const unsigned long long read_microseconds = platform_epoch_microseconds() - begun;
    char text[NOISE_PERIODIC_BENCH_LINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, sizeof(text));
    mmgr_line_put(&line, path);
    mmgr_line_put(&line, ": ");
    mmgr_line_decimal(&line, field.frames, 1u);
    mmgr_line_put(&line, " frames of ");
    mmgr_line_decimal(&line, field.rows, 1u);
    mmgr_line_put(&line, " rows and ");
    mmgr_line_decimal(&line, field.columns, 1u);
    mmgr_line_put(&line, " columns, kcr ");
    mmgr_line_decimal(&line, start, 1u);
    mmgr_line_put(&line, " bytes, the period of the rows ");
    mmgr_line_decimal(&line, periods[0], 1u);
    mmgr_line_put(&line, " and of the columns ");
    mmgr_line_decimal(&line, periods[1], 1u);
    mmgr_line_put(&line, ", read in ");
    mmgr_line_decimal(&line, read_microseconds / 1000ULL, 1u);
    mmgr_line_put(&line, ok ? " ms\n" : " ms, failed\n");
    noise_periodic_bench_said(&line);
    unsigned long long differ = 0ULL;
    const unsigned int axes[2] = {NOISE_AXIS_ROW, NOISE_AXIS_COLUMN};
    for (unsigned int at = 0u; (ok != 0) && (at < 2u); at += 1u)
    {
        unsigned long long one = 0ULL;
        ok = (periods[at] == 0ULL) || noise_periodic_bench_offer(&field, source, axes[at], periods[at], start, &error,
                                                                 &one);
        differ += one;
    }
    if (ok != 0)
    {
        line = mmgr_line_over(text, sizeof(text));
        mmgr_line_put(&line, "  the restore gives ");
        mmgr_line_decimal(&line, (differ == 0ULL) ? count : (count - differ), 1u);
        mmgr_line_put(&line, " of ");
        mmgr_line_decimal(&line, count, 1u);
        mmgr_line_put(&line, " samples back\n");
        noise_periodic_bench_said(&line);
    }
    platform_cell_released(source, NOISE_PERIODIC_BENCH_PLACE);
    platform_cell_released(lanes, NOISE_PERIODIC_BENCH_PLACE);
    krep_side_release(&side);
    return ok && (differ == 0ULL);
}

int program_main(int argc, char **argv)
{
    // -M names the budget, as it does for arto. The sieve prices a whole field at once, and so the budget holds the
    // largest field of the call. With no -M the pool of the device takes its default
    const int named = (argc >= 3) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[1],
                                                 .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "-M",
                                                 .ci = EMBED_FALSE) != 0);
    const char *end = NULL;
    const unsigned long long memory =
        (named != 0) ? EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = argv[2], .end = &end, .base = 10) : 0ULL;
    // a budget under one lane's working bytes holds no crystal at all
    if ((named != 0) && ((end == NULL) || (*end != '\0') || (end == argv[2]) || (memory < ENTRY_TILE_LANE_BYTES)))
    {
        platform_terminal_write(0, "noise periodic bench: -M takes a count of bytes\n", 48u);
        return 1;
    }
    (void)entry_memory_budget(memory);
    int failed = 0;
    for (int at = (named != 0) ? 3 : 1; at < argc; at += 1)
    {
        failed += (noise_periodic_bench_source(argv[at]) != 0) ? 0 : 1;
    }
    char text[NOISE_PERIODIC_BENCH_LINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, sizeof(text));
    mmgr_line_put(&line, "noise periodic bench: ");
    mmgr_line_decimal(&line, (unsigned long long)(argc - 1), 1u);
    mmgr_line_put(&line, " sources, ");
    mmgr_line_decimal(&line, (unsigned long long)failed, 1u);
    mmgr_line_put(&line, " failed\n");
    noise_periodic_bench_said(&line);
    // The worker that starts the device pins pages of the pool, and the close frees them. This call waits for the
    // worker, and so the close comes after it
    (void)entry_on_device();
    return (failed == 0) ? 0 : 1;
}

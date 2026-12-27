// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kcr_growth_bench.c: where the bytes of a crystal go, for each source of the call. The bench reads each source as arto
// reads it. It then codes the samples in three forms.
//
// The first form is the crystal of arto: the tower lifts the samples, and kcr codes the coefficients. The bench prints
// the bytes of the crystal, of its head and of its stream. In the second form, kcr codes the samples with no floor
// lifted. In the third form, the byte coder of kcr codes the bytes of the samples, with the matches of deflate.
//
// The bench also prints the least and the greatest coefficient of the lift. It counts the coefficients below 0 and the
// coefficients above the greatest sample. A source of 16-bit samples holds two bytes a sample. A code past that count
// grows the source. The bench writes no file. It links the parts of arto in place of its command line:
//
//     utils/bench/kcr_growth/kcr_growth_bench.sh <source>...
#include "../../../includes/codecs/kcr/compression.h"
#include "../../../includes/compute/entry/entry_crystal.h"
#include "../../../includes/file_defs/kcr/kcr_codec.h"
#include "../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"

// the pool of the run, as the pool of arto where no -M names one. It takes its pages only as the program touches them
static const unsigned long long s_pool_bytes = 1ULL << 33;

#define KCR_GROWTH_PLACE platform_place_g_program_owner
#define KCR_GROWTH_LINE_BYTES 2048u
#define KCR_GROWTH_SAMPLE_MOST 65535

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return s_pool_bytes;
}

static void kcr_growth_said(VerbaLinea *line)
{
    if (mmgr_line_ok(line))
    {
        const embed_word length = mmgr_line_finish(line);
        platform_terminal_write(0, line->out, length);
    }
}

// a signed count into the line, with its sign
static void kcr_growth_signed(VerbaLinea *line, long long value)
{
    mmgr_line_put(line, (value < 0LL) ? "-" : "");
    // Explicit cast takes the magnitude of a value that is never the least long long, since it is a lifted sample
    mmgr_line_decimal(line, (value < 0LL) ? (unsigned long long)(-value) : (unsigned long long)value, 1u);
}

// the bytes of the stream of the samples as ints, coded flat. 1, or 0 with the error set
static int kcr_growth_flat(const unsigned short *lanes, const unsigned long long extent[4], unsigned long long *bytes,
                           EngineError *error)
{
    const unsigned long long count = entry_lanes(extent);
    int *const values =
        (int *)platform_cell_taken((embed_word)count * EMBED_SIZEOF(int), KCR_GROWTH_PLACE, PLATFORM_TIER_TEMPORARY);
    for (unsigned long long at = 0ULL; (values != EMBED_NULL) && (at < count); at += 1ULL)
    {
        values[at] = (int)lanes[at];
    }
    CompressionCells cells;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &cells, .bytes = EMBED_SIZEOF(cells), .val = 0);
    EngineStream stream;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &stream, .bytes = EMBED_SIZEOF(stream), .val = 0);
    CompressionContextEncodeRequest code;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &code, .bytes = EMBED_SIZEOF(code), .val = 0);
    code.coefficients = values;
    code.planes = 1u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = code.extent, .src = extent, .bytes = EMBED_SIZEOF(code.extent));
    code.chunks = &stream.chunks;
    code.bits = &stream.bits;
    code.offsets = &stream.offsets;
    code.stream = &stream.stream;
    code.error = error;
    code.cells = &cells;
    code.flat = 1u;
    const int ok = (values != EMBED_NULL) && (compression_context_encode(&code) == 0L);
    *bytes = stream.bits / 8ULL;
    compression_cells_release(&cells);
    platform_cell_released(values, KCR_GROWTH_PLACE);
    return ok;
}

// The bytes of the byte form, as a crystal of that form holds it. The byte coder of kcr codes the bytes of the samples
// in blocks, and it finds matches as deflate does. The answer is ~0 where the pool refuses a cell
static unsigned long long kcr_growth_matched(const unsigned short *lanes, unsigned long long count, EngineError *error)
{
    const unsigned long long bound = compression_bytes_bound(count * 2ULL);
    unsigned char *const code =
        (unsigned char *)platform_cell_taken((embed_word)bound, KCR_GROWTH_PLACE, PLATFORM_TIER_TEMPORARY);
    // Explicit cast reads the lanes as the bytes that a raw file of them holds
    const unsigned long long length =
        (code != EMBED_NULL) ? compression_bytes_encode((const unsigned char *)lanes, count * 2ULL, code, bound, error)
                             : ~0ULL;
    platform_cell_released(code, KCR_GROWTH_PLACE);
    return length;
}

// The least and the greatest coefficient of the lift, and the count below 0 and above the greatest sample. 1, or 0
// with the error set
static int kcr_growth_lifted(const unsigned short *lanes, const unsigned long long extent[4], long long range[2],
                             unsigned long long past[2], EngineError *error)
{
    const unsigned long long count = entry_lanes(extent);
    int *const coefficients =
        (int *)platform_cell_taken((embed_word)count * EMBED_SIZEOF(int), KCR_GROWTH_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned int floors = 0u;
    const int ok = (coefficients != EMBED_NULL) && entry_iapx_lifted(lanes, extent, 1u, coefficients, &floors, error);
    range[0] = 0LL;
    range[1] = 0LL;
    past[0] = 0ULL;
    past[1] = 0ULL;
    for (unsigned long long at = 0ULL; ok && (at < count); at += 1ULL)
    {
        const long long value = coefficients[at];
        range[0] = (value < range[0]) ? value : range[0];
        range[1] = (value > range[1]) ? value : range[1];
        past[0] += (value < 0LL) ? 1ULL : 0ULL;
        past[1] += (value > KCR_GROWTH_SAMPLE_MOST) ? 1ULL : 0ULL;
    }
    platform_cell_released(coefficients, KCR_GROWTH_PLACE);
    return ok;
}

static int kcr_growth_source(const char *path)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    EngineSideBytes side;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &side, .bytes = EMBED_SIZEOF(side), .val = 0);
    EngineParent parent;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &parent, .bytes = EMBED_SIZEOF(parent), .val = 0);
    unsigned long long lane_offset = 0ULL;
    const EngineSourceRequest request = {
        .path = path, .side = &side, .lane_offset = &lane_offset, .parent = &parent, .error = &error};
    unsigned long long extent[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    unsigned short *lanes = EMBED_NULL;
    if (engine_source_read(&request, extent, &lanes) != 0L)
    {
        krep_side_release(&side);
        return 0;
    }
    const unsigned long long count = entry_lanes(extent);
    CompressionCells cells;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &cells, .bytes = EMBED_SIZEOF(cells), .val = 0);
    EngineStream stream;
    unsigned int floors = 0u;
    // the milliseconds of the crystal's code, the flat code and the byte coder
    unsigned long long spent[3];
    unsigned long long begun = platform_clock_ns();
    int ok = (entry_parent_planes(parent.element) == 1u) &&
             entry_iapx_encode(lanes, extent, 1u, &cells, &stream, &floors, &error);
    spent[0] = (platform_clock_ns() - begun) / 1000000ULL;
    const unsigned long long crystal = ok ? krep_crystal_bytes(&stream, EMBED_NULL) : 0ULL;
    const unsigned long long coded = ok ? (stream.bits / 8ULL) : 0ULL;
    compression_cells_release(&cells);
    unsigned long long flat = 0ULL;
    begun = platform_clock_ns();
    ok = ok && kcr_growth_flat(lanes, extent, &flat, &error);
    spent[1] = (platform_clock_ns() - begun) / 1000000ULL;
    long long range[2];
    unsigned long long past[2];
    ok = ok && kcr_growth_lifted(lanes, extent, range, past, &error);
    begun = platform_clock_ns();
    const unsigned long long matched = ok ? kcr_growth_matched(lanes, count, &error) : ~0ULL;
    spent[2] = (platform_clock_ns() - begun) / 1000000ULL;
    ok = ok && (matched != ~0ULL);
    char text[KCR_GROWTH_LINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, path);
    mmgr_line_put(&line, ": ");
    mmgr_line_decimal(&line, count * 2ULL, 1u);
    mmgr_line_put(&line, " bytes of samples, the crystal ");
    mmgr_line_decimal(&line, crystal, 1u);
    mmgr_line_put(&line, ", its head ");
    mmgr_line_decimal(&line, crystal - coded, 1u);
    mmgr_line_put(&line, ", its stream ");
    mmgr_line_decimal(&line, coded, 1u);
    mmgr_line_put(&line, ", the flat stream ");
    mmgr_line_decimal(&line, flat, 1u);
    mmgr_line_put(&line, ", the byte coder ");
    mmgr_line_decimal(&line, matched, 1u);
    mmgr_line_put(&line, ", the lift from ");
    kcr_growth_signed(&line, range[0]);
    mmgr_line_put(&line, " to ");
    kcr_growth_signed(&line, range[1]);
    mmgr_line_put(&line, ", ");
    mmgr_line_decimal(&line, past[0], 1u);
    mmgr_line_put(&line, " below 0 and ");
    mmgr_line_decimal(&line, past[1], 1u);
    mmgr_line_put(&line, " above 65535, in ");
    mmgr_line_decimal(&line, spent[0], 1u);
    mmgr_line_put(&line, " ms, ");
    mmgr_line_decimal(&line, spent[1], 1u);
    mmgr_line_put(&line, " ms flat and ");
    mmgr_line_decimal(&line, spent[2], 1u);
    mmgr_line_put(&line, ok ? " ms by the byte coder\n" : " ms by the byte coder, failed\n");
    kcr_growth_said(&line);
    platform_cell_released(lanes, KCR_GROWTH_PLACE);
    krep_side_release(&side);
    return ok;
}

int program_main(int argc, char **argv)
{
    int failed = 0;
    for (int at = 1; at < argc; at += 1)
    {
        failed += (kcr_growth_source(argv[at]) != 0) ? 0 : 1;
    }
    return (failed == 0) ? 0 : 1;
}

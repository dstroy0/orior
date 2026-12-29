// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// engine_codec_test.cu: the codec of the engine from end to end, with the engine linked into the program. The test
// writes one seeded sample as a .npy source. The ingest lifts it, codes it on the host, seals it, writes the crystal,
// reads it back and verifies it. The proof of the set verifies the crystal again from the disk. The load must give
// the samples back. The bits of a lattice of ints must equal the bits of the host's tower and the crystal's code
#include "codecs/kcr/compression.h"
#include "platform/platform.h"
#include "../../../../../src/cu/engine/analysis/tower/tower.h"
#include "../../../../../src/cu/engine/engine.h"

#include "platform/platform_device.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the extent of the sample, t, z, y and x. Each row of 700 samples is more than one chunk of a seal
#define CODEC_TEST_T 2ULL
#define CODEC_TEST_Z 6ULL
#define CODEC_TEST_Y 20ULL
#define CODEC_TEST_X 700ULL
#define CODEC_TEST_LANES (CODEC_TEST_T * CODEC_TEST_Z * CODEC_TEST_Y * CODEC_TEST_X)

// the room of one path of the test
#define CODEC_TEST_PATH 1024u

// the seeded words that the sample draws its noise from
static unsigned int s_seed = 0xC2B2AE35u;

static unsigned int codec_test_drawn(void)
{
    s_seed ^= s_seed << 13u;
    s_seed ^= s_seed >> 17u;
    s_seed ^= s_seed << 5u;
    return s_seed;
}

// one check, printed as it passes or fails
static unsigned int codec_test_check(int held, const char *what)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, (held != 0) ? "  ok   " : "  FAIL ");
    mmgr_line_put(output_line, what);
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
    return (held != 0) ? 0u : 1u;
}

// 1 where the files at `one` and `other` have the same bytes, and at least one byte
static int codec_test_files_same(const char *one, const char *other)
{
    unsigned long long one_size = 0ULL;
    unsigned long long other_size = 0ULL;
    const unsigned char *const one_bytes = platform_file_mapped(one, &one_size);
    const unsigned char *const other_bytes = platform_file_mapped(other, &other_size);
    const int same =
        (one_bytes != EMBED_NULL) && (other_bytes != EMBED_NULL) && (one_size == other_size) && (one_size != 0ULL) &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one_bytes, .other = other_bytes, .bytes = (embed_word)one_size) == 0);
    if (one_bytes != EMBED_NULL)
    {
        platform_file_unmapped(one_bytes, one_size);
    }
    if (other_bytes != EMBED_NULL)
    {
        platform_file_unmapped(other_bytes, other_size);
    }
    return same;
}

// `top`, then `name`, into `out`: 1, or 0 where the path passes the room
static int codec_test_path(char *out, const char *top, const char *name)
{
    const embed_word top_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = top, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const embed_word name_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if ((top_length + name_length + 1u) > CODEC_TEST_PATH)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = top, .bytes = top_length);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + top_length, .src = name, .bytes = name_length + 1u);
    return 1;
}

// The samples written as a .npy file of version 1.0: its magic, its header of 118 bytes, then the samples as u16 in
// little-endian order. The header pads with spaces to a newline. The samples thus start at byte 128
static int codec_test_npy_written(const char *path, const unsigned short *lanes)
{
    char header[118];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = header, .bytes = EMBED_SIZEOF(header), .val = ' ');
    const char *const dictionary = "{'descr': '<u2', 'fortran_order': False, 'shape': (2, 6, 20, 700), }";
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = header, .src = dictionary,
               .bytes = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = dictionary, .cap = PLATFORM_TEXT_TO_TERMINATOR));
    header[EMBED_SIZEOF(header) - 1u] = '\n';
    const unsigned char magic[10] = {0x93u, 'N', 'U', 'M', 'P', 'Y', 1u, 0u, (unsigned char)EMBED_SIZEOF(header), 0u};
    PlatformFile *const file = platform_file_open(path, "wb");
    if (file == EMBED_NULL)
    {
        return 0;
    }
    const int ok = (platform_file_write_items(magic, 1u, EMBED_SIZEOF(magic), file) == EMBED_SIZEOF(magic)) &&
                   (platform_file_write_items(header, 1u, EMBED_SIZEOF(header), file) == EMBED_SIZEOF(header)) &&
                   (platform_file_write_items(lanes, EMBED_SIZEOF(unsigned short), (embed_word)CODEC_TEST_LANES,
                                              file) == (embed_word)CODEC_TEST_LANES);
    return (platform_file_close(file) == 0) && ok;
}

// The bits of the lattice of ints by the host's tower and the crystal's code. The engine lifts on the device where it
// has one, and thus the bits agree only where the device's coefficients are the host's
static long codec_test_bits_host(const int *values, const unsigned long long extent[4], unsigned long long *bits)
{
    const unsigned int place = platform_place_g_program_owner;
    int *const coefficients =
        (int *)platform_cell_taken((embed_word)CODEC_TEST_LANES * EMBED_SIZEOF(int), place, PLATFORM_TIER_TEMPORARY);
    int *const scratch = (int *)platform_cell_taken((embed_word)tower_host_scratch_ints(extent) * EMBED_SIZEOF(int),
                                                    place, PLATFORM_TIER_TEMPORARY);
    long answer = -1L;
    unsigned int floors = 0u;
    if ((coefficients != EMBED_NULL) && (scratch != EMBED_NULL))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = coefficients, .src = values,
                   .bytes = (embed_word)CODEC_TEST_LANES * EMBED_SIZEOF(int));
        EngineError error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        unsigned long long chunks = 0ULL;
        const unsigned long long *offsets = EMBED_NULL;
        const unsigned int *stream = EMBED_NULL;
        CompressionContextEncodeRequest code;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &code, .bytes = EMBED_SIZEOF(code), .val = 0);
        code.coefficients = coefficients;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = code.extent, .src = extent, .bytes = EMBED_SIZEOF(code.extent));
        code.chunks = &chunks;
        code.bits = bits;
        code.offsets = &offsets;
        code.stream = &stream;
        code.error = &error;
        code.planes = 1u;
        // the test keeps the bits alone, and so the stream's cells go back at once
        CompressionCells cells;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &cells, .bytes = EMBED_SIZEOF(cells), .val = 0);
        code.cells = &cells;
        if (tower_host_lift(extent, coefficients, scratch, &floors) == 0L)
        {
            answer = compression_context_encode(&code);
        }
        compression_cells_release(&cells);
    }
    platform_cell_released(scratch, place);
    platform_cell_released(coefficients, place);
    return answer;
}

int program_main(int argc, char **argv)
{
    if (argc < 2)
    {
        return 1;
    }
    const char *const top = argv[1];
    char source[CODEC_TEST_PATH];
    char set[CODEC_TEST_PATH];
    char npy[CODEC_TEST_PATH];
    char back[CODEC_TEST_PATH];
    char npy_back[CODEC_TEST_PATH];
    if (!codec_test_path(source, top, "/source") || !codec_test_path(set, top, "/set") ||
        !codec_test_path(npy, top, "/source/sample_a.npy") || !codec_test_path(back, top, "/back") ||
        !codec_test_path(npy_back, top, "/back/sample_a.npy") || !engine_directories_make(source, 1) ||
        !engine_directories_make(set, 1) || !engine_directories_make(back, 1))
    {
        return 1;
    }
    const unsigned int place = platform_place_g_program_owner;
    unsigned short *const lanes = (unsigned short *)platform_cell_taken(
        (embed_word)CODEC_TEST_LANES * EMBED_SIZEOF(unsigned short), place, PLATFORM_TIER_TEMPORARY);
    int *const values =
        (int *)platform_cell_taken((embed_word)CODEC_TEST_LANES * EMBED_SIZEOF(int), place, PLATFORM_TIER_TEMPORARY);
    if ((lanes == EMBED_NULL) || (values == EMBED_NULL))
    {
        return 1;
    }
    for (unsigned long long at = 0ULL; at < CODEC_TEST_LANES; at++)
    {
        const unsigned long long x = at % CODEC_TEST_X;
        const unsigned long long y = (at / CODEC_TEST_X) % CODEC_TEST_Y;
        // Explicit casts keep a smooth ramp and a little noise below 12 bits as a sample, and its value about 0
        lanes[at] = (unsigned short)(((x * 3ULL) + (y * 5ULL) + (codec_test_drawn() % 40u)) & 0x0FFFULL);
        values[at] = (int)lanes[at] - 2048;
    }
    unsigned int failed = codec_test_check(codec_test_npy_written(npy, lanes), "the sample is written as a .npy");

    char sample_name[] = "sample_a";
    char *const samples[1] = {sample_name};
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    EngineSampleRecord record;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &record, .bytes = EMBED_SIZEOF(record), .val = 0);
    EngineSetReport report;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &report, .bytes = EMBED_SIZEOF(report), .val = 0);
    report.samples = &record;
    const EngineIngestRequest ingest = {source, set, samples, 1u, "tzyx", 0u, &error, &report};
    failed += codec_test_check((engine_ingest_set(&ingest) == 0L) && (record.crystal_written == 1ULL) &&
                                   (record.crystal_read == 1ULL) && (record.voxels_differ == 0ULL) &&
                                   (record.pixels_differ == 0ULL) && (record.roots_differ == 0ULL),
                               "the ingest encodes, seals, writes, reads back and verifies the crystal");

    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &record, .bytes = EMBED_SIZEOF(record), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &report, .bytes = EMBED_SIZEOF(report), .val = 0);
    report.samples = &record;
    const EngineSetRequest prove = {set, samples, 1u, &error, &report};
    failed += codec_test_check((engine_iapx_prove_set(&prove) == 0L) && (record.voxels_differ == 0ULL) &&
                                   (record.roots_differ == 0ULL),
                               "the proof of the set verifies the crystal from the disk");

    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    unsigned long long extent[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    unsigned short *volume = EMBED_NULL;
    EngineSignum root;
    const int loaded = engine_iapx_load(set, sample_name, extent, &volume, &root, EMBED_NULL, &error) == 0L;
    const unsigned long long wanted[4] = {CODEC_TEST_T, CODEC_TEST_Z, CODEC_TEST_Y, CODEC_TEST_X};
    failed += codec_test_check(
        loaded &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = extent, .other = wanted, .bytes = EMBED_SIZEOF(extent)) == 0) &&
            (volume != EMBED_NULL) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = volume, .other = lanes,
                        .bytes = (embed_word)CODEC_TEST_LANES * EMBED_SIZEOF(unsigned short)) == 0),
        "the load gives back the samples that went in");
    platform_cell_released(volume, place);

    // The view of the crystal gives back the array of the .npy. The four axes keep their order and the element is u2.
    // Each sample has its little end first, and so the samples are the bytes of the lanes on the host
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    EngineView view;
    const int viewed = engine_view_open(set, sample_name, &view, &error) == 0L;
    failed +=
        codec_test_check(viewed && (view.parent.format == KREP_PARENT_NPY) && (view.rank == 4u) &&
                             (EMBED_CALL(memor.cmp, MemoriaCfg, .src = view.axes, .other = "tzyx", .bytes = 4u) == 0) &&
                             (EMBED_CALL(memor.cmp, MemoriaCfg, .src = view.sizes, .other = wanted,
                                         .bytes = EMBED_SIZEOF(wanted)) == 0) &&
                             (view.element_bytes == 2u) && (view.element_type == ENGINE_ELEMENT_UNSIGNED) &&
                             (view.count == CODEC_TEST_LANES) &&
                             (EMBED_CALL(memor.cmp, MemoriaCfg, .src = view.elements, .other = lanes,
                                         .bytes = (embed_word)CODEC_TEST_LANES * EMBED_SIZEOF(unsigned short)) == 0),
                         "the view gives the .npy's array back: its axes, its sizes, its element and its samples");
    if (viewed)
    {
        engine_view_release(&view);
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    failed += codec_test_check((engine_parent_write(set, sample_name, back, &error) == 0L) &&
                                   codec_test_files_same(npy, npy_back),
                               "the write of the parent gives the .npy back, byte for byte");

    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    unsigned long long bits = 0ULL;
    unsigned long long bits_host = 1ULL;
    failed += codec_test_check((engine_lattice_bits(values, wanted, &bits, &error) == 0L) &&
                                   (codec_test_bits_host(values, wanted, &bits_host) == 0L) && (bits == bits_host) &&
                                   (bits != 0ULL),
                               "the bits of a lattice of ints equal the host's tower and the crystal's code");

    platform_cell_released(values, place);
    platform_cell_released(lanes, place);
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  engine codec test: 7 checks, ");
    mmgr_line_decimal(output_line, failed, 1u);
    mmgr_line_put(output_line, " failed\n");
    platform_line_out_ended();
    return (failed == 0u) ? 0 : 1;
}

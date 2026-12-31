// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_raster_entry.cu: the entry points of the device renderer, on the host. The macros below stand in for the
// device. A cell is a part of one store of the suite, and each kernel is a function of the suite.
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"
#include "platform/platform_device.h"
#include "src/cu/engine/render/raster_cuda_internal.h"
#include "unity.h"

#include "compute/tessera/tessera_job.h"

#define RASTER_TEST_STORE_WORDS 1024u
#define RASTER_TEST_CELLS 6u
#define RASTER_TEST_CORPUS 8u

static unsigned long long s_store[RASTER_TEST_STORE_WORDS];
static unsigned long long s_store_words;
static unsigned int s_cells;
static unsigned int s_given;
static unsigned int s_blocks;
static unsigned int s_launches;
static unsigned long long s_step;
static unsigned long long s_seven;
static int s_available;
static int s_waited;
static int s_error;

static int raster_test_room(const void *from, unsigned long long bytes, void **cell)
{
    s_cells += 1u;
    *cell = &s_store[s_store_words];
    s_store_words += (bytes + 7ULL) / 8ULL;
    if (s_store_words > RASTER_TEST_STORE_WORDS)
    {
        return 0;
    }
    if ((from != EMBED_NULL) && (bytes != 0ULL))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = *cell, .src = from, .bytes = (embed_word)bytes);
    }
    return 1;
}

static int raster_test_crossed_out(void *into, const void *from, unsigned long long bytes)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = into, .src = from, .bytes = (embed_word)bytes);
    return 1;
}

static int raster_test_counted(int *devices)
{
    *devices = s_available;
    return (s_available >= 0) ? 1 : 0;
}

static void raster_test_raster_identity_kernel(unsigned int blocks, unsigned int *staging, unsigned long long cells,
                                               unsigned int identity)
{
    (void)blocks;
    for (unsigned long long cell = 0ULL; cell < cells; cell += 1ULL)
    {
        staging[cell] = identity;
    }
}

// one arrival in the second cell, and the arguments of the launch kept
static void raster_test_arrived(unsigned int blocks, unsigned int *staging, const DeviceProbe *probes,
                                unsigned long long probe_count, const unsigned long long *occurrences)
{
    s_blocks = blocks;
    s_launches += 1u;
    s_step = (probe_count > 1ULL) ? probes[1].step : 0ULL;
    s_seven = occurrences[7];
    staging[1] = 200u;
}

static void raster_test_render_alignments(unsigned int blocks, unsigned int *staging, const DeviceConfig &config,
                                          const unsigned char *corpus, unsigned long long corpus_len,
                                          const unsigned char *needle, unsigned long long needle_len,
                                          const DeviceProbe *probes, unsigned long long probe_count,
                                          const unsigned long long *occurrences, unsigned long long total)
{
    TEST_ASSERT_EQUAL_UINT64(3ULL, config.width);
    TEST_ASSERT_EQUAL_UINT64(2ULL, config.height);
    TEST_ASSERT_EQUAL_UINT(9u, corpus[RASTER_TEST_CORPUS - 1u]);
    TEST_ASSERT_EQUAL_UINT(7u, needle[needle_len - 1ULL]);
    TEST_ASSERT_EQUAL_UINT64(corpus_len, total);
    raster_test_arrived(blocks, staging, probes, probe_count, occurrences);
}

static void raster_test_render_volume(unsigned int blocks, unsigned int *staging, int *error,
                                      const DeviceVolumeConfig &config, const unsigned char *corpus,
                                      unsigned long long corpus_len, const unsigned char *needle,
                                      unsigned long long needle_len, const DeviceProbe *probes,
                                      unsigned long long probe_count, const unsigned long long *occurrences,
                                      unsigned long long total)
{
    (void)corpus;
    (void)needle;
    (void)needle_len;
    TEST_ASSERT_EQUAL_UINT64(3ULL, config.depth);
    TEST_ASSERT_EQUAL_UINT64(corpus_len, total);
    *error = s_error;
    raster_test_arrived(blocks, staging, probes, probe_count, occurrences);
}

#undef PLATFORM_DEVICE_LAUNCH
#define PLATFORM_DEVICE_LAUNCH(kernel_, blocks_, threads_, shared_, ...) raster_test_##kernel_((blocks_), __VA_ARGS__)
#define platform_device_waited() (s_waited)
#define platform_device_counted(devices_) raster_test_counted(devices_)
#define orior_raster_device_available() ((s_available > 0) ? 1 : 0)
#define tessera_job_cells_in(cells_, from_, bytes_, cell_) raster_test_room((from_), (bytes_), (cell_))
#define tessera_job_cells_room(cells_, bytes_, cell_) raster_test_room(EMBED_NULL, (bytes_), (cell_))
#define tessera_job_cells_given(cells_) (s_given += 1u)
#define tessera_job_crossed_out(into_, cell_, bytes_) raster_test_crossed_out((into_), (cell_), (bytes_))
#include "engine/render/raster_entry_wrap.cu"
#undef tessera_job_crossed_out
#undef tessera_job_cells_given
#undef tessera_job_cells_room
#undef tessera_job_cells_in
#undef orior_raster_device_available
#undef platform_device_counted
#undef platform_device_waited

static const embed_u8 s_corpus[RASTER_TEST_CORPUS] = {1u, 7u, 7u, 3u, 7u, 7u, 2u, 9u};
static const embed_u8 s_needle[2] = {7u, 7u};
static const OriorRasterProbe s_probes[17] = {{0u, 1u, 1u}, {1u, 5u, 1u}};
static const embed_u8 s_expected[RASTER_TEST_CELLS] = {0u, 200u, 0u, 0u, 0u, 0u};
static embed_u8 s_out[RASTER_TEST_CELLS + 1u];
static OriorRasterConfig s_sheet;
static OriorVolumeConfig s_volume;

static int sheet_drawn(embed_word needle_len, embed_word probe_count)
{
    return orior_raster_device(s_out, &s_sheet, s_corpus, RASTER_TEST_CORPUS, s_needle, needle_len, s_probes,
                               probe_count);
}

static int volume_drawn(embed_word needle_len, embed_word probe_count)
{
    return orior_volume_device(s_out, &s_volume, s_corpus, RASTER_TEST_CORPUS, s_needle, needle_len, s_probes,
                               probe_count, EMBED_NULL);
}

static void sheet_set(embed_word width, embed_word height)
{
    s_sheet.width = width;
    s_sheet.height = height;
}

static void volume_set(embed_word width, embed_word height, embed_word depth)
{
    s_volume.width = width;
    s_volume.height = height;
    s_volume.depth = depth;
}

void setUp(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_store, .bytes = EMBED_SIZEOF(s_store), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_sheet, .bytes = EMBED_SIZEOF(s_sheet), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_volume, .bytes = EMBED_SIZEOF(s_volume), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_out, .bytes = EMBED_SIZEOF(s_out), .val = 0x55);
    sheet_set(3u, 2u);
    volume_set(1u, 2u, 3u);
    s_store_words = 0ULL;
    s_cells = 0u;
    s_given = 0u;
    s_blocks = 0u;
    s_launches = 0u;
    s_available = 1;
    s_waited = 1;
    s_error = 0;
}

void tearDown(void)
{
}

// the call returns 0 before it takes a cell, and it writes nothing
static void refused(int drawn)
{
    TEST_ASSERT_EQUAL_INT(0, drawn);
    TEST_ASSERT_EQUAL_UINT(0u, s_cells);
    TEST_ASSERT_EQUAL_UINT(0x55u, s_out[0]);
}

void test_a_cell_with_no_arrival_is_empty_under_each_reduction(void)
{
    static const OriorRasterReduce reduces[2] = {ORIOR_REDUCE_MIN, ORIOR_REDUCE_MAX};
    for (unsigned int reduce = 0u; reduce < 2u; reduce += 1u)
    {
        s_store_words = 0ULL;
        s_sheet.reduce = reduces[reduce];
        s_volume.reduce = reduces[reduce];
        TEST_ASSERT_EQUAL_INT(1, sheet_drawn(2u, 2u));
        TEST_ASSERT_EQUAL_UINT8_ARRAY(s_expected, s_out, RASTER_TEST_CELLS);
        TEST_ASSERT_EQUAL_UINT(0x55u, s_out[RASTER_TEST_CELLS]);
        s_store_words = 0ULL;
        TEST_ASSERT_EQUAL_INT(1, volume_drawn(2u, 2u));
        TEST_ASSERT_EQUAL_UINT8_ARRAY(s_expected, s_out, RASTER_TEST_CELLS);
    }
    TEST_ASSERT_EQUAL_UINT(4u, s_given);
}

void test_the_kernel_has_the_probes_and_the_counts_of_the_corpus(void)
{
    TEST_ASSERT_EQUAL_INT(1, sheet_drawn(2u, 2u));
    TEST_ASSERT_EQUAL_UINT(1u, s_blocks);
    TEST_ASSERT_EQUAL_UINT64(5ULL, s_step);
    TEST_ASSERT_EQUAL_UINT64(4ULL, s_seven);
}

void test_the_probes_are_16_at_max(void)
{
    TEST_ASSERT_EQUAL_INT(1, sheet_drawn(2u, 16u));
    s_store_words = 0ULL;
    TEST_ASSERT_EQUAL_INT(1, volume_drawn(2u, 16u));
    setUp();
    refused(sheet_drawn(2u, 17u));
    refused(volume_drawn(2u, 17u));
}

void test_a_sheet_whose_count_of_cells_passes_a_word_is_refused(void)
{
    // the products are 2^64, which a word holds as 0, and 2^65 + 1, which it holds as 1
    sheet_set((embed_word)1u << 32u, (embed_word)1u << 32u);
    refused(sheet_drawn(2u, 2u));
    sheet_set(3u, 0xAAAAAAAAAAAAAAABULL);
    refused(sheet_drawn(2u, 2u));
}

void test_a_volume_whose_count_of_voxels_passes_a_word_is_refused(void)
{
    volume_set((embed_word)1u << 32u, (embed_word)1u << 31u, 2u);
    refused(volume_drawn(2u, 2u));
    volume_set(3u, 0xAAAAAAAAAAAAAAABULL, 3u);
    refused(volume_drawn(2u, 2u));
}

void test_a_staging_whose_bytes_pass_a_word_is_refused(void)
{
    // 2^62 cells of four bytes are 2^64 bytes, which a word holds as 0
    sheet_set((embed_word)1u << 32u, (embed_word)1u << 30u);
    TEST_ASSERT_EQUAL_INT(0, sheet_drawn(2u, 2u));
    TEST_ASSERT_EQUAL_UINT(0u, s_cells);
    TEST_ASSERT_EQUAL_UINT(1u, s_given);
}

void test_a_layout_that_errors_writes_no_volume(void)
{
    s_error = 1;
    TEST_ASSERT_EQUAL_INT(0, volume_drawn(2u, 2u));
    TEST_ASSERT_EQUAL_UINT(0x55u, s_out[0]);
    TEST_ASSERT_EQUAL_UINT(1u, s_given);
}

void test_a_device_that_refuses_gives_the_cells_back(void)
{
    s_waited = 0;
    TEST_ASSERT_EQUAL_INT(0, sheet_drawn(2u, 2u));
    TEST_ASSERT_EQUAL_INT(0, volume_drawn(2u, 2u));
    TEST_ASSERT_EQUAL_UINT(2u, s_given);
    TEST_ASSERT_EQUAL_UINT(0u, s_launches);
    TEST_ASSERT_EQUAL_UINT(0x55u, s_out[0]);
}

void test_a_host_of_no_device_draws_nothing(void)
{
    TEST_ASSERT_EQUAL_INT(1, orior_volume_device_available());
    s_available = 0;
    TEST_ASSERT_EQUAL_INT(0, orior_volume_device_available());
    refused(sheet_drawn(2u, 2u));
    refused(volume_drawn(2u, 2u));
    s_available = -1;
    TEST_ASSERT_EQUAL_INT(0, orior_volume_device_available());
}

void test_a_call_that_lacks_a_part_is_refused(void)
{
    refused(sheet_drawn(0u, 2u));
    refused(volume_drawn(0u, 2u));
    refused(orior_raster_device(s_out, &s_sheet, s_corpus, 1u, s_needle, 2u, s_probes, 2u));
    refused(orior_volume_device(s_out, &s_volume, s_corpus, 1u, s_needle, 2u, s_probes, 2u, EMBED_NULL));
    refused(orior_raster_device(s_out, &s_sheet, s_corpus, RASTER_TEST_CORPUS, s_needle, 2u, EMBED_NULL, 2u));
    refused(
        orior_volume_device(s_out, &s_volume, s_corpus, RASTER_TEST_CORPUS, s_needle, 2u, EMBED_NULL, 2u, EMBED_NULL));
    refused(orior_raster_device(s_out, EMBED_NULL, s_corpus, RASTER_TEST_CORPUS, s_needle, 2u, s_probes, 2u));
    refused(
        orior_volume_device(s_out, EMBED_NULL, s_corpus, RASTER_TEST_CORPUS, s_needle, 2u, s_probes, 2u, EMBED_NULL));
    sheet_set(0u, 2u);
    refused(sheet_drawn(2u, 2u));
    volume_set(1u, 2u, 0u);
    refused(volume_drawn(2u, 2u));
}

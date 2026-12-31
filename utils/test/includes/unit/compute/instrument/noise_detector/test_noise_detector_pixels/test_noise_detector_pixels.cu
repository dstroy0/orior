// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_noise_detector_pixels.cu: the tables of a set of samples, on the host. The macros below stand in for the
// writer of the run and for the clip pass. The suite keeps the text of each table and gives the clips of a sample.
#include "cellularum_laboro/cellularum_laboro.h"
#include "includes/compute/instrument/noise_detector/noise_detector_internal.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform_device.h"
#include "unity.h"

#define PIXELS_TEST_TABLES 3u
#define PIXELS_TEST_BYTES 1024u
#define PIXELS_TEST_LANES 8u

static char s_text[PIXELS_TEST_TABLES][PIXELS_TEST_BYTES];
static char s_path[PIXELS_TEST_TABLES][PIXELS_TEST_BYTES];
static unsigned int s_written;
static int s_writer;
static NoiseClips s_clips;
static long s_sampled;

static int pixels_test_written(const char *path, const char *bytes, unsigned long long size)
{
    TEST_ASSERT_LESS_THAN_UINT(PIXELS_TEST_TABLES, s_written);
    TEST_ASSERT_LESS_THAN_UINT64(PIXELS_TEST_BYTES, size);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_text[s_written], .src = bytes, .bytes = (embed_word)size);
    s_text[s_written][size] = '\0';
    VerbaLinea line = mmgr_line_over(s_path[s_written], PIXELS_TEST_BYTES);
    mmgr_line_put(&line, path);
    (void)mmgr_line_finish(&line);
    s_written += 1u;
    return s_writer;
}

static long pixels_test_clips(NoiseClips *clips)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = clips, .src = &s_clips, .bytes = EMBED_SIZEOF(s_clips));
    return s_sampled;
}

#define qry_member_written(path_, bytes_, size_) pixels_test_written((path_), (bytes_), (size_))
#define noise_clips_sample(volume_, extent_, clips_, place_, error_) pixels_test_clips(clips_)
#include "compute/instrument/noise_detector/noise_detector_pixels_wrap.cu"
#undef noise_clips_sample
#undef qry_member_written

typedef struct
{
    const char *name;
    unsigned long long extent[4];
    unsigned short lanes[PIXELS_TEST_LANES];
} PixelsTestSample;

// two frames each. The pixel at x = 1 of `narrow` has a constant voxel in its lower half
static const PixelsTestSample s_table[] = {
    {"narrow", {2ULL, 2ULL, 1ULL, 2ULL}, {10u, 5u, 20u, 7u, 13u, 5u, 18u, 8u}},
    {"tall", {2ULL, 2ULL, 2ULL, 1ULL}, {10u, 5u, 20u, 7u, 13u, 5u, 18u, 8u}},
    {"wide", {2ULL, 1ULL, 1ULL, 4ULL}, {4u, 0u, 9u, 65535u, 6u, 1u, 9u, 65534u}},
    {"still", {1ULL, 2ULL, 1ULL, 2ULL}, {1u, 2u, 3u, 4u}},
    // the count of the pixels is 2^65 + 1, which a word holds as 1
    {"wrapped", {2ULL, 1ULL, 0xAAAAAAAAAAAAAAABULL, 3ULL}, {10u, 13u}},
};

#define PIXELS_TEST_SAMPLES (EMBED_SIZEOF(s_table) / EMBED_SIZEOF(s_table[0]))

#define PIXELS_TEST_HEADER                                                                                             \
    "sample\ty\tx\tlower_voxels\tlower_values\tlower_squares\tupper_voxels\tupper_values\tupper_squares\n"

static const unsigned int s_place = (unsigned int)platform_place_g_engine_owner;
static NoiseSettings s_settings;
static EngineError s_error;
static NoiseSetRequest s_request;
static char *s_names[4];
static char s_name_bytes[4][16];

// the volume of a sample of the table above, or a refusal for a name that it lacks
static long pixels_test_load(const char *set, const char *sample, unsigned long long extent[4], unsigned short **volume,
                             EngineError *error)
{
    (void)set;
    (void)error;
    for (unsigned int entry = 0u; entry < PIXELS_TEST_SAMPLES; entry += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = sample, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = s_table[entry].name, .ci = EMBED_FALSE) == 0)
        {
            continue;
        }
        *volume =
            (unsigned short *)platform_cell_taken(EMBED_SIZEOF(s_table[entry].lanes), s_place, PLATFORM_TIER_TEMPORARY);
        TEST_ASSERT_NOT_NULL(*volume);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = *volume, .src = s_table[entry].lanes,
                   .bytes = EMBED_SIZEOF(s_table[entry].lanes));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = extent, .src = s_table[entry].extent,
                   .bytes = EMBED_SIZEOF(s_table[entry].extent));
        return 0L;
    }
    return NOISE_DETECTOR_ERROR;
}

static void sample_add(const char *name)
{
    VerbaLinea line = mmgr_line_over(s_name_bytes[s_request.count], EMBED_SIZEOF(s_name_bytes[0]));
    mmgr_line_put(&line, name);
    (void)mmgr_line_finish(&line);
    s_names[s_request.count] = s_name_bytes[s_request.count];
    s_request.count += 1u;
}

void setUp(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_text, .bytes = EMBED_SIZEOF(s_text), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_clips, .bytes = EMBED_SIZEOF(s_clips), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_settings, .bytes = EMBED_SIZEOF(s_settings), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_error, .bytes = EMBED_SIZEOF(s_error), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_request, .bytes = EMBED_SIZEOF(s_request), .val = 0);
    s_settings.static_share = 1ULL;
    s_settings.level_past = 2u * NOISE_LEVEL_GRAIN;
    s_request.set = "set";
    s_request.samples = s_names;
    s_request.error = &s_error;
    s_request.load = pixels_test_load;
    s_request.place = s_place;
    s_request.settings = &s_settings;
    s_written = 0u;
    s_writer = 1;
    s_sampled = 0L;
}

void tearDown(void)
{
}

void test_each_pixel_has_the_sums_of_its_static_voxels_in_each_half(void)
{
    sample_add("narrow");
    TEST_ASSERT_EQUAL_INT64(0, noise_pixels_set(&s_request));
    TEST_ASSERT_EQUAL_UINT(1u, s_written);
    TEST_ASSERT_EQUAL_STRING("set/noise_pixels.tsv", s_path[0]);
    TEST_ASSERT_EQUAL_STRING(PIXELS_TEST_HEADER "narrow\t0\t0\t1\t23\t9\t1\t38\t4\n"
                                                "narrow\t0\t1\t0\t0\t0\t1\t15\t1\n",
                             s_text[0]);
}

void test_a_pixel_has_its_row_and_its_column(void)
{
    sample_add("tall");
    TEST_ASSERT_EQUAL_INT64(0, noise_pixels_set(&s_request));
    TEST_ASSERT_EQUAL_STRING(PIXELS_TEST_HEADER "tall\t0\t0\t1\t23\t9\t1\t38\t4\n"
                                                "tall\t1\t0\t0\t0\t0\t1\t15\t1\n",
                             s_text[0]);
}

void test_a_pixel_of_no_static_voxel_has_no_row_and_the_maps_begin_empty_for_each_sample(void)
{
    // the voxels of `wide` past the first touch an end of the lane or do not change
    sample_add("narrow");
    sample_add("wide");
    sample_add("narrow");
    TEST_ASSERT_EQUAL_INT64(0, noise_pixels_set(&s_request));
    TEST_ASSERT_EQUAL_STRING(PIXELS_TEST_HEADER "narrow\t0\t0\t1\t23\t9\t1\t38\t4\n"
                                                "narrow\t0\t1\t0\t0\t0\t1\t15\t1\n"
                                                "wide\t0\t0\t0\t0\t0\t1\t10\t4\n"
                                                "narrow\t0\t0\t1\t23\t9\t1\t38\t4\n"
                                                "narrow\t0\t1\t0\t0\t0\t1\t15\t1\n",
                             s_text[0]);
}

void test_a_volume_of_one_frame_is_refused_and_no_table_goes(void)
{
    sample_add("still");
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, noise_pixels_set(&s_request));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
    TEST_ASSERT_EQUAL_UINT(0u, s_written);
}

void test_a_volume_whose_count_of_pixels_passes_a_word_is_refused(void)
{
    sample_add("wrapped");
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, noise_pixels_set(&s_request));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
    TEST_ASSERT_EQUAL_UINT(0u, s_written);
}

void test_a_sample_that_does_not_load_ends_the_set(void)
{
    sample_add("narrow");
    sample_add("absent");
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, noise_pixels_set(&s_request));
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, noise_clips_set(&s_request));
    TEST_ASSERT_EQUAL_UINT(0u, s_written);
}

void test_a_table_that_the_writer_refuses_is_an_error(void)
{
    sample_add("narrow");
    s_writer = 0;
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, noise_pixels_set(&s_request));
    TEST_ASSERT_EQUAL_UINT(1u, s_written);
}

void test_a_set_whose_path_does_not_fit_is_refused(void)
{
    static char name[ENGINE_PATH_CAPACITY + 1u];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = name, .bytes = ENGINE_PATH_CAPACITY, .val = 'a');
    s_request.set = name;
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, noise_pixels_set(&s_request));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
    TEST_ASSERT_EQUAL_UINT(0u, s_written);
}

void test_the_clips_go_to_their_three_tables(void)
{
    static const char clips_row[] = "narrow\t5\t7\t1\t0\t9\t0\t0\t0";
    s_clips.values[5] = 4ULL;
    s_clips.values[7] = 6ULL;
    s_clips.constant_values[7] = 2ULL;
    s_clips.counts[NOISE_CLIPS_AT_TOP] = 9ULL;
    s_clips.spikes[NOISE_SPIKE_SUMS + NOISE_SPIKE_TRIPLES] = 3ULL;
    s_clips.spikes[NOISE_SPIKE_SUMS + NOISE_SPIKE_SUMS - 1u] = 1ULL;
    sample_add("narrow");
    TEST_ASSERT_EQUAL_INT64(0, noise_clips_set(&s_request));
    TEST_ASSERT_EQUAL_UINT(3u, s_written);
    TEST_ASSERT_EQUAL_STRING("set/noise_clips.tsv", s_path[0]);
    TEST_ASSERT_EQUAL_STRING("set/noise_values.tsv", s_path[1]);
    TEST_ASSERT_EQUAL_STRING("set/noise_spikes.tsv", s_path[2]);
    const char *const header =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = s_text[0], .cap = PIXELS_TEST_BYTES, .byte = (embed_u8)0x0A);
    TEST_ASSERT_NOT_NULL(header);
    TEST_ASSERT_EQUAL_STRING_LEN(clips_row, &header[1], EMBED_SIZEOF(clips_row) - 1u);
    TEST_ASSERT_EQUAL_STRING("sample\tvalue\tcount\tconstant_voxels\nnarrow\t5\t4\t0\nnarrow\t7\t6\t2\n", s_text[1]);
    TEST_ASSERT_EQUAL_STRING("sample\tlowest_mean\ttriples\tspikes_16\tdips_16\tspikes_32\tdips_32\tspikes_64\tdips_64"
                             "\tspikes_128\tdips_128\nnarrow\t8\t3\t0\t0\t0\t0\t0\t0\t0\t1\n",
                             s_text[2]);
}

void test_a_clip_pass_that_refuses_writes_no_table(void)
{
    sample_add("narrow");
    s_sampled = NOISE_DETECTOR_ERROR;
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, noise_clips_set(&s_request));
    TEST_ASSERT_EQUAL_UINT(0u, s_written);
}

void test_a_request_that_lacks_a_part_is_refused(void)
{
    s_request.load = EMBED_NULL;
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, noise_pixels_set(&s_request));
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, noise_clips_set(&s_request));
    s_request.load = pixels_test_load;
    s_request.settings = EMBED_NULL;
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, noise_pixels_set(&s_request));
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, noise_clips_set(&s_request));
    TEST_ASSERT_EQUAL_UINT(0u, s_written);
    s_request.error = EMBED_NULL;
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, noise_pixels_set(&s_request));
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, noise_clips_set(&s_request));
}

void test_a_set_of_no_request_is_refused_by_each_pass(void)
{
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, noise_pixels_set(EMBED_NULL));
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, noise_clips_set(EMBED_NULL));
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, noise_flicker_set(EMBED_NULL));
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, noise_lines_set(EMBED_NULL));
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, noise_moments_set(EMBED_NULL));
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, noise_neighbors_set(EMBED_NULL));
}

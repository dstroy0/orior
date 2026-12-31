// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_orior_scan.cu: the scan arm of the device, on the host. The macros below stand in for the device. The suite
// gives the count that the kernel would give, or a refusal, after which the arm counts on the host.
#include "compute/tessera/tessera_job.h"
#include "includes/compute/instrument/orior/orior.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"
#include "platform/platform_device.h"
#include "unity.h"

// the arm that every other arm agrees with, which the engine does not link
#include "includes/compute/instrument/orior/scan.c"

#define SCAN_TEST_BYTES 12u
#define SCAN_TEST_TEXT 64u

static unsigned long long s_cell[2];
static unsigned long long s_count;
static unsigned long long s_in_bytes[2];
static unsigned int s_in;
static unsigned int s_given;
static unsigned int s_blocks;
static int s_room;
static int s_waited;
static int s_devices;
static int s_facts;
static unsigned int s_scans;
static unsigned int s_wide;

// the counter of the scans, in place of that of orior_steer_count.c
extern "C" void orior_steer_scan_counted(int wide)
{
    s_scans += 1u;
    s_wide += (wide != 0) ? 1u : 0u;
}

static int scan_test_in(unsigned long long bytes, void **cell)
{
    s_in_bytes[s_in % 2u] = bytes;
    s_in += 1u;
    *cell = s_cell;
    return 1;
}

static int scan_test_room(void **cell)
{
    *cell = s_cell;
    return s_room;
}

static int scan_test_crossed_out(void *into, unsigned long long bytes)
{
    TEST_ASSERT_LESS_OR_EQUAL_UINT64(EMBED_SIZEOF(s_count), bytes);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = into, .src = &s_count, .bytes = (embed_word)bytes);
    return 1;
}

static int scan_test_counted(int *devices)
{
    *devices = s_devices;
    return (s_devices >= 0) ? 1 : 0;
}

static int scan_test_facts(PlatformDeviceFacts *facts)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = facts, .bytes = EMBED_SIZEOF(*facts), .val = 0);
    facts->major = 8u;
    facts->minor = 6u;
    facts->processors = 84u;
    return s_facts;
}

#undef PLATFORM_DEVICE_LAUNCH
#define PLATFORM_DEVICE_LAUNCH(kernel_, blocks_, ...) (s_blocks = (blocks_))
#define platform_device_waited() (s_waited)
#define platform_device_counted(devices_) scan_test_counted(devices_)
#define platform_device_facts_read(facts_) scan_test_facts(facts_)
#define tessera_job_cells_in(cells_, from_, bytes_, cell_) scan_test_in((bytes_), (cell_))
#define tessera_job_cells_room(cells_, bytes_, cell_) scan_test_room(cell_)
#define tessera_job_crossed_out(into_, cell_, bytes_) scan_test_crossed_out((into_), (bytes_))
#define tessera_job_cells_given(cells_) (s_given += 1u)
#include "compute/instrument/orior/orior_scan_wrap.cu"
#undef tessera_job_cells_given
#undef tessera_job_crossed_out
#undef tessera_job_cells_room
#undef tessera_job_cells_in
#undef platform_device_facts_read
#undef platform_device_counted
#undef platform_device_waited

static const embed_u8 s_corpus[SCAN_TEST_BYTES] = {1u, 7u, 7u, 3u, 7u, 7u, 2u, 7u, 9u, 7u, 7u, 7u};
static const embed_u8 s_alive[SCAN_TEST_BYTES] = {1u, 0u, 1u, 1u, 1u, 0u, 255u, 1u, 1u, 0u, 1u, 1u};
static const unsigned int s_place = (unsigned int)platform_place_g_engine_owner;

static embed_word scanned(embed_word alignments, embed_word offset)
{
    return orior_steer_truthy_after_cuda(s_corpus, alignments, s_alive, 7u, offset, s_place);
}

void setUp(void)
{
    s_scans = 0u;
    s_wide = 0u;
    s_count = 0ULL;
    s_in = 0u;
    s_given = 0u;
    s_blocks = 0u;
    s_room = 1;
    s_waited = 1;
    s_devices = 1;
    s_facts = 1;
}

void tearDown(void)
{
}

void test_the_arm_returns_the_count_of_the_device(void)
{
    s_count = 3ULL;
    TEST_ASSERT_EQUAL_UINT64(3ULL, scanned(10u, 2u));
    // the corpus crosses with the bytes that the offset reaches
    TEST_ASSERT_EQUAL_UINT64(12ULL, s_in_bytes[0]);
    TEST_ASSERT_EQUAL_UINT64(10ULL, s_in_bytes[1]);
    TEST_ASSERT_EQUAL_UINT(1u, s_blocks);
    TEST_ASSERT_EQUAL_UINT(1u, s_given);
}

void test_a_count_past_32_bits_comes_back_whole(void)
{
    s_count = 0x100000005ULL;
    TEST_ASSERT_EQUAL_UINT64(0x100000005ULL, scanned(10u, 2u));
}

void test_the_launch_has_a_thread_for_each_alignment(void)
{
    (void)scanned(256u, 0u);
    TEST_ASSERT_EQUAL_UINT(1u, s_blocks);
    (void)scanned(257u, 0u);
    TEST_ASSERT_EQUAL_UINT(2u, s_blocks);
}

void test_a_device_that_refuses_gives_the_count_of_the_portable_arm(void)
{
    for (embed_word offset = 0u; offset < 3u; offset += 1u)
    {
        const embed_word portable = orior_steer_truthy_after_portable(s_corpus, 9u, s_alive, 7u, offset, s_place);
        s_room = 0;
        TEST_ASSERT_EQUAL_UINT64(portable, scanned(9u, offset));
        s_room = 1;
        s_waited = 0;
        TEST_ASSERT_EQUAL_UINT64(portable, scanned(9u, offset));
        s_waited = 1;
    }
    TEST_ASSERT_EQUAL_UINT(6u, s_given);
}

void test_each_call_counts_one_wide_scan(void)
{
    s_waited = 0;
    (void)scanned(9u, 0u);
    TEST_ASSERT_EQUAL_UINT64(0ULL, orior_steer_truthy_after_cuda(EMBED_NULL, 9u, s_alive, 7u, 0u, s_place));
    TEST_ASSERT_EQUAL_UINT64(0ULL, orior_steer_truthy_after_cuda(s_corpus, 9u, EMBED_NULL, 7u, 0u, s_place));
    TEST_ASSERT_EQUAL_UINT64(0ULL, scanned(0u, 0u));
    TEST_ASSERT_EQUAL_UINT(4u, s_scans);
    TEST_ASSERT_EQUAL_UINT(4u, s_wide);
    TEST_ASSERT_EQUAL_UINT(2u, s_in);
}

void test_the_engine_is_there_where_a_device_is(void)
{
    const OriorSteerEngine *const engine = orior_steer_cuda_engine();
    TEST_ASSERT_NOT_NULL(engine);
    TEST_ASSERT_EQUAL_STRING("cuda", engine->name);
    TEST_ASSERT_TRUE(engine->count == orior_steer_truthy_after_cuda);
    s_devices = 0;
    TEST_ASSERT_NULL(orior_steer_cuda_engine());
    s_devices = -1;
    TEST_ASSERT_NULL(orior_steer_cuda_engine());
}

void test_the_text_names_the_architecture_and_its_processors(void)
{
    char text[SCAN_TEST_TEXT] = {'\0'};
    TEST_ASSERT_EQUAL_INT(1, orior_steer_cuda_describe(text, SCAN_TEST_TEXT));
    TEST_ASSERT_EQUAL_STRING("compute 8.6, 84 SMs", text);
    s_facts = 0;
    TEST_ASSERT_EQUAL_INT(0, orior_steer_cuda_describe(text, SCAN_TEST_TEXT));
    s_facts = 1;
    s_devices = 0;
    TEST_ASSERT_EQUAL_INT(0, orior_steer_cuda_describe(text, SCAN_TEST_TEXT));
}

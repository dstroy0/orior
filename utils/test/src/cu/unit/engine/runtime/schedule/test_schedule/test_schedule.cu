// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_schedule.cu: the program of stages of a set, on the host. The macros below stand in for the device, for the
// heads of the crystals and for the writer of the run. A sample of a test has 64 voxels in each frame.
#include "file_defs/qry/writer/qry_member.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"
#include "platform/platform_device.h"
#include "src/cu/engine/engine.h"
#include "src/cu/engine/runtime/schedule/schedule.h"
#include "unity.h"

#define SCHEDULE_TEST_BYTES 2048u
// 64 voxels of a frame: two bytes each for the lanes, nine limbs, one label, and one bit
#define SCHEDULE_TEST_FRAME_BYTES 2696ULL

#define SCHEDULE_TEST_HEAD                                                                                             \
    "{\n  \"scheme\": \"form\",\n  \"version\": 1,\n  \"tower\": {\"free\": 5000, \"total\": 9000, \"cap\": "
#define SCHEDULE_TEST_STAGES "},\n  \"stages\": [\n"
#define SCHEDULE_TEST_END "\n  ]\n}\n"

static char s_text[SCHEDULE_TEST_BYTES];
static unsigned int s_written;
static unsigned long long s_writer;
static int s_device;
// the frames of each sample by its place in the set, 0 for one that has no crystal
static unsigned long long s_frames[2];
static unsigned int s_heads;

static int schedule_test_facts(PlatformDeviceFacts *facts)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = facts, .bytes = EMBED_SIZEOF(*facts), .val = 0);
    facts->pool_bytes = 9000ULL;
    return s_device;
}

static int schedule_test_free(unsigned long long *bytes)
{
    *bytes = 5000ULL;
    return 1;
}

static long schedule_test_head(unsigned long long extent[4])
{
    const unsigned long long frames = s_frames[s_heads];
    s_heads += 1u;
    extent[0] = frames;
    extent[1] = 1ULL;
    extent[2] = 4ULL;
    extent[3] = 16ULL;
    return (frames != 0ULL) ? 0L : ENGINE_ERROR;
}

static unsigned long long schedule_test_written(const char *bytes, unsigned long long size)
{
    TEST_ASSERT_LESS_THAN_UINT64(SCHEDULE_TEST_BYTES, size);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_text, .src = bytes, .bytes = (embed_word)size);
    s_text[size] = '\0';
    s_written += 1u;
    return s_writer;
}

#define platform_device_facts_read(facts_) schedule_test_facts(facts_)
#define platform_device_free_read(bytes_) schedule_test_free(bytes_)
#define engine_iapx_head(set_, sample_, extent_, error_) schedule_test_head(extent_)
#define qry_member_written(path_, bytes_, size_) schedule_test_written((bytes_), (size_))
#include "engine/runtime/schedule/schedule_wrap.cu"
#undef qry_member_written
#undef engine_iapx_head
#undef platform_device_free_read
#undef platform_device_facts_read

static char s_first[] = "first";
static char s_second[] = "second";
static char *const s_names[2] = {s_first, s_second};
static EngineError s_error;
static ScheduleRequest s_request;

void setUp(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_text, .bytes = EMBED_SIZEOF(s_text), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_error, .bytes = EMBED_SIZEOF(s_error), .val = 0);
    s_request = ScheduleRequest{"stages.sch", "set", s_names, 1u, "form", 3ULL * SCHEDULE_TEST_FRAME_BYTES, &s_error};
    s_frames[0] = 6ULL;
    s_frames[1] = 2ULL;
    s_heads = 0u;
    s_written = 0u;
    s_writer = 1ULL;
    s_device = 1;
}

void tearDown(void)
{
}

void test_each_stage_begins_at_the_last_frame_of_the_stage_before_it(void)
{
    TEST_ASSERT_EQUAL_INT64(3, schedule_program(&s_request));
    TEST_ASSERT_EQUAL_STRING(
        SCHEDULE_TEST_HEAD "8088" SCHEDULE_TEST_STAGES
                           "    {\"sample\": \"first\", \"first\": 0, \"past\": 3, \"bytes\": 8088},\n"
                           "    {\"sample\": \"first\", \"first\": 2, \"past\": 5, \"bytes\": 8088},\n"
                           "    {\"sample\": \"first\", \"first\": 4, \"past\": 6, \"bytes\": 5392}" SCHEDULE_TEST_END,
        s_text);
}

void test_a_budget_of_every_frame_gives_one_stage(void)
{
    s_request.budget = 100ULL * SCHEDULE_TEST_FRAME_BYTES;
    TEST_ASSERT_EQUAL_INT64(1, schedule_program(&s_request));
    TEST_ASSERT_EQUAL_STRING(
        SCHEDULE_TEST_HEAD "269600" SCHEDULE_TEST_STAGES
                           "    {\"sample\": \"first\", \"first\": 0, \"past\": 6, \"bytes\": 16176}" SCHEDULE_TEST_END,
        s_text);
}

void test_a_budget_of_two_frames_is_the_least(void)
{
    s_request.budget = 2ULL * SCHEDULE_TEST_FRAME_BYTES;
    TEST_ASSERT_EQUAL_INT64(5, schedule_program(&s_request));
    s_heads = 0u;
    s_written = 0u;
    s_request.budget -= 1ULL;
    TEST_ASSERT_EQUAL_INT64(SCHEDULE_ERROR, schedule_program(&s_request));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
    TEST_ASSERT_EQUAL_UINT(0u, s_written);
}

void test_a_sample_of_one_frame_has_no_stage(void)
{
    s_frames[0] = 1ULL;
    s_request.budget = 1ULL;
    TEST_ASSERT_EQUAL_INT64(0, schedule_program(&s_request));
    TEST_ASSERT_EQUAL_STRING(SCHEDULE_TEST_HEAD "1" SCHEDULE_TEST_STAGES SCHEDULE_TEST_END, s_text);
}

void test_the_stages_of_the_samples_follow_each_other(void)
{
    s_frames[0] = 2ULL;
    s_request.count = 2u;
    TEST_ASSERT_EQUAL_INT64(2, schedule_program(&s_request));
    TEST_ASSERT_EQUAL_STRING(
        SCHEDULE_TEST_HEAD "8088" SCHEDULE_TEST_STAGES
                           "    {\"sample\": \"first\", \"first\": 0, \"past\": 2, \"bytes\": 5392},\n"
                           "    {\"sample\": \"second\", \"first\": 0, \"past\": 2, \"bytes\": 5392}" SCHEDULE_TEST_END,
        s_text);
}

void test_a_sample_of_no_crystal_is_passed_over(void)
{
    s_frames[0] = 0ULL;
    s_request.count = 2u;
    TEST_ASSERT_EQUAL_INT64(1, schedule_program(&s_request));
    TEST_ASSERT_EQUAL_STRING(
        SCHEDULE_TEST_HEAD "8088" SCHEDULE_TEST_STAGES
                           "    {\"sample\": \"second\", \"first\": 0, \"past\": 2, \"bytes\": 5392}" SCHEDULE_TEST_END,
        s_text);
}

void test_a_writer_that_refuses_is_an_error(void)
{
    s_writer = 0ULL;
    TEST_ASSERT_EQUAL_INT64(SCHEDULE_ERROR, schedule_program(&s_request));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_RESOURCE, (int)s_error.type);
}

void test_a_host_of_no_device_is_an_error(void)
{
    s_device = 0;
    TEST_ASSERT_EQUAL_INT64(SCHEDULE_ERROR, schedule_program(&s_request));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_RESOURCE, (int)s_error.type);
    TEST_ASSERT_EQUAL_UINT(0u, s_heads);
}

// the program refuses the request before it reads a head
static void refused(void)
{
    TEST_ASSERT_EQUAL_INT64(SCHEDULE_ERROR, schedule_program(&s_request));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
    TEST_ASSERT_EQUAL_UINT(0u, s_heads);
    TEST_ASSERT_EQUAL_UINT(0u, s_written);
    setUp();
}

void test_a_request_that_lacks_a_part_is_refused(void)
{
    s_request.path = EMBED_NULL;
    refused();
    s_request.set = EMBED_NULL;
    refused();
    s_request.names = EMBED_NULL;
    refused();
    s_request.scheme = EMBED_NULL;
    refused();
    s_request.budget = 0ULL;
    refused();
}

// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_engine_history.cu: the entry points of the entropy history and of the body table. The macros below stand in for
// the crystal, for the projection and for the disk. One store of the suite is the file that a write leaves.
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"
#include "platform/platform_device.h"
#include "src/cu/engine/engine_internal.h"
#include "unity.h"

// 13 frames give 12 transitions, which are two windows
#define HISTORY_TEST_FRAMES 13ULL
#define HISTORY_TEST_WINDOWS 2ULL
#define HISTORY_TEST_CLOUD 4u
#define HISTORY_TEST_PAYLOAD 8u
#define HISTORY_TEST_BODIES 2ULL
#define HISTORY_TEST_WORDS (2u * ENGINE_BODY_WORDS)

static unsigned long long s_cloud[HISTORY_TEST_CLOUD];
static unsigned long long s_payload[HISTORY_TEST_PAYLOAD];
static EngineHistory s_history;
static EngineBodyTable s_bodies;
static char s_path[ENTRY_PATH_CAPACITY];
static unsigned long long s_broken;
static unsigned int s_loads;
static unsigned int s_writes;
static unsigned int s_removed;
static unsigned int s_reports;
static int s_loaded;
static int s_written;
static int s_head;
// the word that the disk adds to the extent of the file that it gives back
static unsigned long long s_drift;

static void history_test_path(const char *path)
{
    VerbaLinea line = mmgr_line_over(s_path, EMBED_SIZEOF(s_path));
    mmgr_line_put(&line, path);
    (void)mmgr_line_finish(&line);
}

static unsigned long long *history_test_cell(const unsigned long long *from, unsigned int words)
{
    unsigned long long *const cell = (unsigned long long *)platform_cell_cleared(
        words, EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    TEST_ASSERT_NOT_NULL(cell);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = cell, .src = from,
               .bytes = (embed_word)words * EMBED_SIZEOF(unsigned long long));
    return cell;
}

static int history_test_head(EngineSignum *root)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = root, .bytes = EMBED_SIZEOF(*root), .val = 5);
    return s_head;
}

static long history_test_load(unsigned long long extent[4], unsigned short **volume, EngineSignum *root)
{
    s_loads += 1u;
    if (s_loaded == 0)
    {
        return ENGINE_ERROR;
    }
    extent[0] = HISTORY_TEST_FRAMES;
    extent[1] = 1ULL;
    extent[2] = 2ULL;
    extent[3] = 2ULL;
    *volume = (unsigned short *)platform_cell_cleared(HISTORY_TEST_FRAMES * 4ULL, EMBED_SIZEOF(unsigned short),
                                                      platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = root, .bytes = EMBED_SIZEOF(*root), .val = 5);
    return 0L;
}

static long history_test_project(const EntropyHistoryProjectRequest *request, unsigned long long *broken)
{
    EngineHistory *const history = request->history;
    TEST_ASSERT_NOT_NULL(request->volume);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = history->extent, .src = request->extent,
               .bytes = EMBED_SIZEOF(history->extent));
    history->windows = HISTORY_TEST_WINDOWS;
    history->sample = request->sample;
    for (unsigned int word = 0u; word < HISTORY_TEST_CLOUD; word += 1u)
    {
        history->cloud[word] = 10ULL + word;
    }
    for (unsigned int word = 0u; word < HISTORY_TEST_PAYLOAD; word += 1u)
    {
        history->history[word] = 20ULL + word;
    }
    *broken = s_broken;
    return 0L;
}

static int history_test_written(const char *path, const EngineHistory *history)
{
    history_test_path(path);
    s_writes += 1u;
    s_history = *history;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_cloud, .src = history->cloud, .bytes = EMBED_SIZEOF(s_cloud));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_payload, .src = history->history, .bytes = EMBED_SIZEOF(s_payload));
    return s_written;
}

static int history_test_read(EngineHistory *history, unsigned int payload)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = history, .bytes = EMBED_SIZEOF(*history), .val = 0);
    if (s_history.windows == 0ULL)
    {
        return 0;
    }
    *history = s_history;
    history->extent[3] += s_drift;
    history->cloud = history_test_cell(s_cloud, HISTORY_TEST_CLOUD);
    history->history = (payload != 0u) ? history_test_cell(s_payload, HISTORY_TEST_PAYLOAD) : (unsigned long long *)0;
    return 1;
}

static int history_test_bodies_written(const char *path, const EngineBodyTable *table)
{
    history_test_path(path);
    s_writes += 1u;
    s_bodies = *table;
    return s_written;
}

static int history_test_bodies_read(const char *path, EngineBodyTable *table)
{
    history_test_path(path);
    *table = s_bodies;
    table->extent[3] += s_drift;
    table->frame_start = history_test_cell(s_bodies.frame_start, (unsigned int)s_bodies.frames + 1u);
    table->words = history_test_cell(s_bodies.words, HISTORY_TEST_WORDS);
    return 1;
}

static int history_test_removed(void)
{
    s_removed += 1u;
    return 1;
}

#define krep_crystal_head(path_, stream_, root_, error_) history_test_head(root_)
#define engine_iapx_load(set_, sample_, extent_, volume_, root_, side_, error_)                                        \
    history_test_load((extent_), (volume_), (root_))
#define entropy_history_project(request_, broken_) history_test_project((request_), (broken_))
#define entropy_history_report(history_) (s_reports += 1u)
#define engine_directories_make(path_, last_) 1
#define krep_history_write(path_, history_, error_) history_test_written((path_), (history_))
#define krep_history_read(path_, history_, payload_, error_) history_test_read((history_), (payload_))
#define krep_bodies_write(path_, table_, error_) history_test_bodies_written((path_), (table_))
#define krep_bodies_read(path_, table_, error_) history_test_bodies_read((path_), (table_))
#define platform_file_removed(path_) history_test_removed()
#include "engine/engine_history_wrap.cu"
#undef platform_file_removed
#undef krep_bodies_read
#undef krep_bodies_write
#undef krep_history_read
#undef krep_history_write
#undef engine_directories_make
#undef entropy_history_report
#undef entropy_history_project
#undef engine_iapx_load
#undef krep_crystal_head

static char s_name[] = "first";
static char s_long[ENTRY_PATH_CAPACITY + 1u];
static char *s_names[1];
static EngineError s_error;
static EngineEntropySetRequest s_request;
static unsigned long long s_starts[2];
static unsigned long long s_words[HISTORY_TEST_WORDS];
static EngineBodyTable s_table;

void setUp(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_error, .bytes = EMBED_SIZEOF(s_error), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_history, .bytes = EMBED_SIZEOF(s_history), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_bodies, .bytes = EMBED_SIZEOF(s_bodies), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_request, .bytes = EMBED_SIZEOF(s_request), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_table, .bytes = EMBED_SIZEOF(s_table), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_long, .bytes = EMBED_SIZEOF(s_long) - 1u, .val = 'a');
    s_names[0] = s_name;
    s_request.set.set = "set";
    s_request.set.samples = s_names;
    s_request.set.count = 1u;
    s_request.set.error = &s_error;
    s_starts[1] = HISTORY_TEST_BODIES;
    for (unsigned int word = 0u; word < HISTORY_TEST_WORDS; word += 1u)
    {
        s_words[word] = 30ULL + word;
    }
    s_table.extent[0] = 1ULL;
    s_table.extent[1] = 1ULL;
    s_table.extent[2] = 2ULL;
    s_table.extent[3] = 2ULL;
    s_table.frames = 1ULL;
    s_table.bodies = HISTORY_TEST_BODIES;
    s_table.frame_start = s_starts;
    s_table.words = s_words;
    s_path[0] = '\0';
    s_broken = 0ULL;
    s_drift = 0ULL;
    s_loads = 0u;
    s_writes = 0u;
    s_removed = 0u;
    s_reports = 0u;
    s_loaded = 1;
    s_written = 1;
    s_head = 1;
}

void tearDown(void)
{
}

void test_a_sample_gives_its_history_at_its_place(void)
{
    TEST_ASSERT_EQUAL_INT64(0, engine_entropy_set(&s_request));
    TEST_ASSERT_EQUAL_STRING("set/first/first.oapx", s_path);
    TEST_ASSERT_EQUAL_UINT64(HISTORY_TEST_WINDOWS, s_history.windows);
    TEST_ASSERT_EQUAL_UINT64(13ULL, s_cloud[3]);
    TEST_ASSERT_EQUAL_UINT64(27ULL, s_payload[7]);
    TEST_ASSERT_EQUAL_UINT(1u, s_reports);
    TEST_ASSERT_EQUAL_UINT(0u, s_removed);
}

void test_a_stored_history_of_the_same_crystal_is_used_again(void)
{
    TEST_ASSERT_EQUAL_INT64(0, engine_entropy_set(&s_request));
    s_request.reuse = 1u;
    TEST_ASSERT_EQUAL_INT64(0, engine_entropy_set(&s_request));
    TEST_ASSERT_EQUAL_UINT(1u, s_loads);
    TEST_ASSERT_EQUAL_UINT(1u, s_writes);
}

void test_a_stored_history_of_another_crystal_is_projected_again(void)
{
    TEST_ASSERT_EQUAL_INT64(0, engine_entropy_set(&s_request));
    s_history.sample.bytes[0] = 6u;
    s_request.reuse = 1u;
    TEST_ASSERT_EQUAL_INT64(0, engine_entropy_set(&s_request));
    TEST_ASSERT_EQUAL_UINT(2u, s_loads);
    TEST_ASSERT_EQUAL_UINT(2u, s_writes);
    TEST_ASSERT_EQUAL_UINT(5u, s_history.sample.bytes[0]);
}

void test_a_crystal_with_no_head_is_projected(void)
{
    TEST_ASSERT_EQUAL_INT64(0, engine_entropy_set(&s_request));
    s_head = 0;
    s_request.reuse = 1u;
    TEST_ASSERT_EQUAL_INT64(0, engine_entropy_set(&s_request));
    TEST_ASSERT_EQUAL_UINT(2u, s_loads);
}

void test_a_broken_parity_writes_no_history(void)
{
    s_broken = 1ULL;
    TEST_ASSERT_EQUAL_INT64(ENGINE_ERROR, engine_entropy_set(&s_request));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_LOGIC, (int)s_error.type);
    TEST_ASSERT_EQUAL_UINT(0u, s_writes);
    TEST_ASSERT_EQUAL_UINT(0u, s_reports);
}

void test_a_crystal_that_does_not_load_writes_no_history(void)
{
    s_loaded = 0;
    TEST_ASSERT_EQUAL_INT64(ENGINE_ERROR, engine_entropy_set(&s_request));
    TEST_ASSERT_EQUAL_UINT(0u, s_writes);
    TEST_ASSERT_EQUAL_UINT(0u, s_removed);
}

void test_a_history_that_reads_back_different_is_removed(void)
{
    s_drift = 1ULL;
    TEST_ASSERT_EQUAL_INT64(ENGINE_ERROR, engine_entropy_set(&s_request));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_LOGIC, (int)s_error.type);
    TEST_ASSERT_EQUAL_UINT(1u, s_removed);
    TEST_ASSERT_EQUAL_UINT(0u, s_reports);
}

void test_a_history_that_is_not_written_removes_no_file(void)
{
    s_written = 0;
    TEST_ASSERT_EQUAL_INT64(ENGINE_ERROR, engine_entropy_set(&s_request));
    TEST_ASSERT_EQUAL_UINT(1u, s_writes);
    TEST_ASSERT_EQUAL_UINT(0u, s_removed);
}

void test_a_set_that_lacks_a_part_is_refused(void)
{
    TEST_ASSERT_EQUAL_INT64(ENGINE_ERROR, engine_entropy_set(EMBED_NULL));
    s_request.set.error = EMBED_NULL;
    TEST_ASSERT_EQUAL_INT64(ENGINE_ERROR, engine_entropy_set(&s_request));
    setUp();
    s_request.set.set = EMBED_NULL;
    TEST_ASSERT_EQUAL_INT64(ENGINE_ERROR, engine_entropy_set(&s_request));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
    setUp();
    s_request.set.samples = EMBED_NULL;
    TEST_ASSERT_EQUAL_INT64(ENGINE_ERROR, engine_entropy_set(&s_request));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
    TEST_ASSERT_EQUAL_UINT(0u, s_loads);
}

void test_a_name_past_the_room_of_a_path_is_refused(void)
{
    s_names[0] = s_long;
    TEST_ASSERT_EQUAL_INT64(ENGINE_ERROR, engine_entropy_set(&s_request));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
    TEST_ASSERT_EQUAL_UINT(0u, s_loads);
    setUp();
    TEST_ASSERT_EQUAL_INT64(ENGINE_ERROR, engine_bodies_write("set", s_long, &s_table, &s_error));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
    TEST_ASSERT_EQUAL_UINT(0u, s_writes);
}

void test_the_cloud_of_a_history_goes_to_the_caller(void)
{
    unsigned int windows = 0u;
    unsigned long long cloud[HISTORY_TEST_CLOUD + 1u] = {0ULL, 0ULL, 0ULL, 0ULL, 9ULL};
    TEST_ASSERT_EQUAL_INT64(0, engine_entropy_set(&s_request));
    TEST_ASSERT_EQUAL_INT64(0, engine_entropy_cloud(s_path, &windows, cloud, &s_error));
    TEST_ASSERT_EQUAL_UINT(2u, windows);
    TEST_ASSERT_EQUAL_UINT64(10ULL, cloud[0]);
    TEST_ASSERT_EQUAL_UINT64(13ULL, cloud[3]);
    TEST_ASSERT_EQUAL_UINT64(9ULL, cloud[4]);
}

void test_a_cloud_that_lacks_a_part_or_a_file_is_refused(void)
{
    unsigned int windows = 7u;
    unsigned long long cloud[HISTORY_TEST_CLOUD] = {0ULL, 0ULL, 0ULL, 0ULL};
    TEST_ASSERT_EQUAL_INT64(ENGINE_ERROR, engine_entropy_cloud("path", &windows, cloud, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT64(ENGINE_ERROR, engine_entropy_cloud("path", &windows, cloud, &s_error));
    TEST_ASSERT_EQUAL_UINT(7u, windows);
    setUp();
    TEST_ASSERT_EQUAL_INT64(ENGINE_ERROR, engine_entropy_cloud("path", EMBED_NULL, cloud, &s_error));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
    setUp();
    TEST_ASSERT_EQUAL_INT64(ENGINE_ERROR, engine_entropy_cloud("path", &windows, EMBED_NULL, &s_error));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
}

void test_a_history_is_read_and_given_back(void)
{
    EngineHistory history;
    TEST_ASSERT_EQUAL_INT64(ENGINE_ERROR, engine_entropy_history_read("path", &history, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT64(ENGINE_ERROR, engine_entropy_history_read("path", &history, &s_error));
    setUp();
    TEST_ASSERT_EQUAL_INT64(0, engine_entropy_set(&s_request));
    TEST_ASSERT_EQUAL_INT64(0, engine_entropy_history_read(s_path, &history, &s_error));
    TEST_ASSERT_EQUAL_UINT64(20ULL, history.history[0]);
    engine_entropy_history_release(&history);
    TEST_ASSERT_NULL(history.cloud);
    TEST_ASSERT_NULL(history.history);
}

void test_a_body_table_is_written_and_read_at_its_place(void)
{
    EngineBodyTable back;
    TEST_ASSERT_EQUAL_INT64(0, engine_bodies_write("set", "first", &s_table, &s_error));
    TEST_ASSERT_EQUAL_STRING("set/first/first.bapx", s_path);
    TEST_ASSERT_EQUAL_UINT64(crc_words(CRC_TABLE, s_words, HISTORY_TEST_WORDS), s_table.crc);
    TEST_ASSERT_EQUAL_UINT(0u, s_removed);
    s_path[0] = '\0';
    TEST_ASSERT_EQUAL_INT64(0, engine_bodies_read("set", "first", &back, &s_error));
    TEST_ASSERT_EQUAL_STRING("set/first/first.bapx", s_path);
    TEST_ASSERT_EQUAL_UINT64(30ULL, back.words[0]);
    engine_bodies_release(&back);
    TEST_ASSERT_NULL(back.words);
}

void test_a_body_table_of_another_extent_on_the_disk_is_removed(void)
{
    s_drift = 1ULL;
    TEST_ASSERT_EQUAL_INT64(ENGINE_ERROR, engine_bodies_write("set", "first", &s_table, &s_error));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_LOGIC, (int)s_error.type);
    TEST_ASSERT_EQUAL_UINT(1u, s_removed);
}

void test_a_body_table_that_lacks_a_part_is_refused(void)
{
    EngineBodyTable back;
    TEST_ASSERT_EQUAL_INT64(ENGINE_ERROR, engine_bodies_write("set", "first", &s_table, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT64(ENGINE_ERROR, engine_bodies_read("set", "first", &back, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT64(ENGINE_ERROR, engine_bodies_write("set", "first", EMBED_NULL, &s_error));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
    TEST_ASSERT_EQUAL_UINT(0u, s_writes);
}

void test_a_body_table_that_is_not_written_removes_no_file(void)
{
    s_written = 0;
    TEST_ASSERT_EQUAL_INT64(ENGINE_ERROR, engine_bodies_write("set", "first", &s_table, &s_error));
    TEST_ASSERT_EQUAL_UINT(1u, s_writes);
    TEST_ASSERT_EQUAL_UINT(0u, s_removed);
}

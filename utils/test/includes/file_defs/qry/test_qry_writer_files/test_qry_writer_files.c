// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_qry_writer_files.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// deps/base/includes/file_defs/qry/qry_writer_files.c
//
// Each case puts the records of a run in a region of its own, then places the files of the run. The top of the tree is
// the working directory. The writer notes each name that it wrote, and each case writes a name of its own
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

#include "file_defs/qry/writer/qry_writer_internal.h"

#define REGION_PLACES 64u

static _Alignas(64) unsigned char s_region[1u << 16u];

static unsigned long long s_tail;

static char s_folder[PATH_MAX_LEN];

static char s_path[PATH_MAX_LEN];

static unsigned char s_read[256];

// the region of a run whose top of the tree is `top`, with no record
static QryShared *region_made(const char *top)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_region, .bytes = EMBED_SIZEOF(s_region), .val = 0);
    QryShared *const shared = (QryShared *)(void *)s_region;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shared->top, .src = top, .bytes = CLI_UNITY_LENGTH(top));
    shared->places = REGION_PLACES;
    shared->schedule_at = (EMBED_SIZEOF(QryShared) + 63ULL) & ~63ULL;
    shared->records_at = shared->schedule_at + (REGION_PLACES * 8ULL);
    shared->run_bytes = EMBED_SIZEOF(s_region) - shared->records_at;
    s_tail = 0ULL;
    return shared;
}

// a record of `name` and `blob`, next in the schedule
static void record_put(QryShared *shared, const char *name, const char *blob, unsigned long long size)
{
    const unsigned int length = (unsigned int)CLI_UNITY_LENGTH(name);
    const QryRecord head = {.time = 1ULL, .blob_length = size, .name_length = length, .priority = QRY_ORDINARY};
    unsigned char *const at = qry_shared_records(shared) + s_tail;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = at, .src = &head, .bytes = EMBED_SIZEOF(head));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = at + EMBED_SIZEOF(head), .src = name, .bytes = length);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = at + EMBED_SIZEOF(head) + length, .src = blob, .bytes = size);
    const unsigned long long scheduled = EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &shared->scheduled);
    qry_shared_schedule(shared)[scheduled] = s_tail;
    s_tail += QRY_RECORD_BYTES(length, size);
    EMBED_CALL(embed_atomic_u64_store, EmbedAtomicU64StoreCfg, &shared->scheduled, scheduled + 1ULL);
}

// the path of the file `leaf` in the folder of the cases, into s_path
static const char *path_of(const char *leaf)
{
    VerbaLinea line = {s_path, EMBED_SIZEOF(s_path), 0ULL};
    mmgr_line_put(&line, s_folder);
    mmgr_line_put(&line, "/");
    mmgr_line_put(&line, leaf);
    (void)mmgr_line_finish(&line);
    return s_path;
}

// the file `leaf` in the folder of the cases, written with `text`
static void disk_written(const char *leaf, const char *text)
{
    const FilePiece piece[1] = {{text, CLI_UNITY_LENGTH(text)}};
    TEST_ASSERT_TRUE(EMBED_CALL(path_count_internal.file_pieces_write, PathCountCtx, .path = path_of(leaf),
                                .pieces = piece, .count = 1u));
}

// the file `leaf` in the folder of the cases holds exactly `text`
static void assert_file(const char *leaf, const char *text)
{
    const unsigned long long size = qry_member_file_read(path_of(leaf), s_read, EMBED_SIZEOF(s_read));
    TEST_ASSERT_NOT_EQUAL(QRY_MEMBER_UNREAD, size);
    CLI_TEST_ASSERT_TEXT(text, s_read, size);
}

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("qry_writer_files", s_folder);
}

void tearDown(void)
{
}

void test_a_run_with_no_top_places_no_file(void)
{
    QryShared *const shared = region_made("");
    record_put(shared, "qry_writer_files/none.txt", "bytes", 5ULL);
    TEST_ASSERT_TRUE(qry_writer_files_placed(shared, path_of("run.qry")));
    TEST_ASSERT_EQUAL_UINT64(QRY_MEMBER_UNREAD,
                             qry_member_file_read(path_of("none.txt"), s_read, EMBED_SIZEOF(s_read)));
}

void test_a_whole_write_is_placed_as_its_file(void)
{
    QryShared *const shared = region_made(".");
    record_put(shared, "qry_writer_files/whole.txt", "bytes", 5ULL);
    TEST_ASSERT_TRUE(qry_writer_files_placed(shared, path_of("run.qry")));
    assert_file("whole.txt", "bytes");
}

void test_the_latest_whole_write_of_a_name_is_its_file(void)
{
    QryShared *const shared = region_made(".");
    record_put(shared, "qry_writer_files/latest.txt", "first", 5ULL);
    record_put(shared, "qry_writer_files/latest.txt", "latest", 6ULL);
    TEST_ASSERT_TRUE(qry_writer_files_placed(shared, path_of("run.qry")));
    assert_file("latest.txt", "latest");
}

void test_the_additions_after_the_latest_whole_write_follow_it(void)
{
    QryShared *const shared = region_made(".");
    record_put(shared, "+qry_writer_files/added.txt", "before", 6ULL);
    record_put(shared, "qry_writer_files/added.txt", "whole", 5ULL);
    record_put(shared, "+qry_writer_files/added.txt", ",after", 6ULL);
    TEST_ASSERT_TRUE(qry_writer_files_placed(shared, path_of("run.qry")));
    assert_file("added.txt", "whole,after");
}

void test_additions_alone_follow_the_file_on_the_disk(void)
{
    disk_written("alone.txt", "disk");
    QryShared *const shared = region_made(".");
    record_put(shared, "+qry_writer_files/alone.txt", ",added", 6ULL);
    TEST_ASSERT_TRUE(qry_writer_files_placed(shared, path_of("run.qry")));
    assert_file("alone.txt", "disk,added");
}

void test_a_let_go_with_no_addition_after_it_leaves_the_disk_file(void)
{
    disk_written("let_go.txt", "disk");
    QryShared *const shared = region_made(".");
    record_put(shared, "qry_writer_files/let_go.txt", "run", 3ULL);
    record_put(shared, "-qry_writer_files/let_go.txt", "", 0ULL);
    TEST_ASSERT_TRUE(qry_writer_files_placed(shared, path_of("run.qry")));
    assert_file("let_go.txt", "disk");
}

void test_a_handed_write_is_the_bytes_of_its_stream(void)
{
    disk_written("run.qry", "q");
    TEST_ASSERT_TRUE(qry_writer_stream_put(path_of("run.qry"), "handed", 6u, (const unsigned char *)"streamed", 8ULL));
    QryShared *const shared = region_made(".");
    record_put(shared, "@qry_writer_files/handed.txt", "handed", 6ULL);
    TEST_ASSERT_TRUE(qry_writer_files_placed(shared, path_of("run.qry")));
    assert_file("handed.txt", "streamed");
}

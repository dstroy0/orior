// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_qry.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/runs/qry.c
//
// Its cases come from the first suite test_qry.
//
// test_qry.c: the suite reads a finished run whole, and then from where a read stopped. A run's bytes open as its
// names, each joined. The suite lists a tree's runs, reads a lesson line, and skips any other line. With no run, a file
// that the suite writes lands whole on the disk
#include "includes/file_defs/qry/qry.h"
#include "includes/file_defs/qry/qry_read.h"
#include "includes/file_defs/qry/writer/qry_member.h"
#include "includes/file_defs/qry/writer/qry_writer_internal.h"
#include "ui/cli/src/runs/qry.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// a run's bytes begin on a whole word, as qry_record_read takes them
static EMBED_ALIGN(8) unsigned char s_run[4096];

static char s_out[1u << 16u];

// a record of `name` that holds `blob`, written at `time` with `priority`, placed after the `at` bytes of s_run: the
// bytes after it
static unsigned long long record_append(unsigned long long at, const char *name, const char *blob,
                                        unsigned long long time, unsigned int priority)
{
    const unsigned long long name_size = CLI_UNITY_LENGTH(name);
    const unsigned long long blob_size = CLI_UNITY_LENGTH(blob);
    const unsigned long long filled = 24ULL + name_size + blob_size;
    const unsigned long long whole = ((filled + 7ULL) & ~7ULL) + 8ULL;
    unsigned char *const bytes = s_run + at;
    memor.set(&(MemoriaCfg){.dst = bytes, .val = 0, .bytes = whole});
    const unsigned long long fields[4] = {time, blob_size, name_size, priority};
    const unsigned int widths[4] = {8u, 8u, 4u, 4u};
    unsigned int place = 0u;
    for (unsigned int field = 0u; field < 4u; field += 1u)
    {
        for (unsigned int each = 0u; each < widths[field]; each += 1u)
        {
            // a byte of the field, its low eight bits
            bytes[place + each] = (unsigned char)((fields[field] >> (8u * each)) & 0xffu);
        }
        place += widths[field];
    }
    memor.cpy(&(MemoriaCfg){.dst = bytes + 24u, .src = name, .bytes = name_size});
    memor.cpy(&(MemoriaCfg){.dst = bytes + 24u + name_size, .src = blob, .bytes = blob_size});
    const unsigned long long crc = qry_record_crc(bytes, whole - 8ULL);
    for (unsigned int each = 0u; each < 8u; each += 1u)
    {
        // a byte of the CRC, its low eight bits
        bytes[whole - 8ULL + each] = (unsigned char)((crc >> (8u * each)) & 0xffu);
    }
    return at + whole;
}

// a run of three records, two names: its size
static unsigned long long two_names_written(void)
{
    unsigned long long size = record_append(0ULL, "b.txt", "1", 1ULL, QRY_ORDINARY);
    size = record_append(size, "a.txt", "2", 2ULL, QRY_ORDINARY);
    return record_append(size, "b.txt", "3", 3ULL, QRY_ORDINARY);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_runs_names_come_in_the_order_of_their_first_records(void)
{
    const unsigned long long size = two_names_written();
    char names[4][CLI_NAME_MAX_LEN];
    TEST_ASSERT_EQUAL_UINT(2u, EMBED_CALL(cli_qry_data.member_names, CliQryDataCfg, .data = s_run, .size = size,
                                          .names = names, .capacity = 4u));
    TEST_ASSERT_EQUAL_STRING("b.txt", names[0]);
    TEST_ASSERT_EQUAL_STRING("a.txt", names[1]);
}

void test_a_names_records_are_joined(void)
{
    const unsigned long long size = two_names_written();
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    EMBED_CALL(cli_qry_out.member_join, CliQryOutCfg, .data = s_run, .size = size, .name = "b.txt", .out = &out);
    CLI_TEST_ASSERT_TEXT("13", s_out, out.at);
}

void test_another_names_records_are_joined(void)
{
    const unsigned long long size = two_names_written();
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    EMBED_CALL(cli_qry_out.member_join, CliQryOutCfg, .data = s_run, .size = size, .name = "a.txt", .out = &out);
    CLI_TEST_ASSERT_TEXT("2", s_out, out.at);
}

void test_a_members_joined_size_is_its_blobs_and_a_run_that_is_not_there_is_not_live(void)
{
    char folder[CLI_PATH_MAX_LEN];
    char none[CLI_PATH_MAX_LEN];
    unsigned long long panicked = 0ULL;
    const unsigned long long size = two_names_written();
    TEST_ASSERT_EQUAL_UINT64(
        2ULL, EMBED_CALL(cli_qry_out.member_size, CliQryOutCfg, .data = s_run, .size = size, .name = "b.txt"));
    TEST_ASSERT_EQUAL_UINT64(
        1ULL, EMBED_CALL(cli_qry_out.member_size, CliQryOutCfg, .data = s_run, .size = size, .name = "a.txt"));
    TEST_ASSERT_EQUAL_UINT64(
        0ULL, EMBED_CALL(cli_qry_out.member_size, CliQryOutCfg, .data = s_run, .size = size, .name = "c.txt"));
    cli_unity_folder("qry_runs", folder);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = folder, .relative = "none", .joined = none);
    TEST_ASSERT_FALSE(
        EMBED_CALL(cli_qry_path_panicked.existing, CliQryPathPanickedCfg, .path = none, .panicked = &panicked));
    EMBED_CALL(cli_qry_out_root.runs_lose, CliQryOutRootCfg, .root = folder);
}

void test_a_file_written_with_no_run_lands_whole_on_the_disk(void)
{
    char folder[CLI_PATH_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    unsigned long long size = 0ULL;
    cli_unity_folder("qry_written", folder);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = folder, .relative = "written.txt", .joined = path);
    TEST_ASSERT_NULL(qry_member_run());
    TEST_ASSERT_EQUAL_UINT64(0ULL, qry_member_filed(path, "abc", 3ULL));
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, qry_member_written(path, "abc", 3ULL));
    TEST_ASSERT_TRUE(platform_file_read(path, s_out, sizeof(s_out), &size));
    CLI_TEST_ASSERT_TEXT("abc", s_out, size);
}

void test_a_file_read_with_no_run_is_written_again_in_its_place(void)
{
    char folder[CLI_PATH_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    const unsigned char *blob = NULL;
    unsigned long long size = 0ULL;
    cli_unity_folder("qry_rewritten", folder);
    cli_unity_file(folder, "rewritten.txt", "abc");
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = folder, .relative = "rewritten.txt", .joined = path);
    TEST_ASSERT_TRUE(qry_member_file_blob(path, &blob, &size));
    CLI_TEST_ASSERT_TEXT("abc", (const char *)blob, size);
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, qry_member_written(path, "defg", 4ULL));
    TEST_ASSERT_TRUE(platform_file_read(path, s_out, sizeof(s_out), &size));
    CLI_TEST_ASSERT_TEXT("defg", s_out, size);
}

void test_a_file_for_a_tool_with_no_run_lands_on_the_disk_and_the_tool_reads_its_path(void)
{
    char folder[CLI_PATH_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    char read[CLI_PATH_MAX_LEN];
    char again[CLI_PATH_MAX_LEN];
    unsigned long long size = 0ULL;
    cli_unity_folder("qry_tool", folder);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = folder, .relative = "tool.cubin", .joined = path);
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, qry_member_tool_written(path, "abc", 3ULL, read, sizeof(read)));
    TEST_ASSERT_EQUAL_STRING(path, read);
    TEST_ASSERT_TRUE(qry_member_tool_path(path, again, sizeof(again)));
    TEST_ASSERT_EQUAL_STRING(path, again);
    TEST_ASSERT_TRUE(platform_file_read(read, s_out, sizeof(s_out), &size));
    CLI_TEST_ASSERT_TEXT("abc", s_out, size);
}

void test_a_path_for_a_tool_that_does_not_fit_its_room_is_refused(void)
{
    char read[4];
    TEST_ASSERT_FALSE(qry_member_tool_path("folder/tool.cubin", read, sizeof(read)));
    TEST_ASSERT_EQUAL_UINT64(0ULL, qry_member_tool_written("folder/tool.cubin", "abc", 3ULL, read, sizeof(read)));
}

void test_a_stream_reads_back_at_the_path_of_its_qry_a_colon_and_its_name(void)
{
    char folder[CLI_PATH_MAX_LEN];
    char qry[CLI_PATH_MAX_LEN];
    char stream[CLI_PATH_MAX_LEN];
    unsigned long long size = 0ULL;
    cli_unity_folder("qry_stream", folder);
    cli_unity_file(folder, "run.qry", "held");
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = folder, .relative = "run.qry", .joined = qry);
    TEST_ASSERT_TRUE(qry_writer_stream_put(qry, "listing", 7u, (const unsigned char *)"abcd", 4ULL));
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = folder, .relative = "run.qry:listing", .joined = stream);
    TEST_ASSERT_TRUE(platform_file_size(stream, &size));
    TEST_ASSERT_EQUAL_UINT64(4ULL, size);
    TEST_ASSERT_TRUE(platform_file_read(stream, s_out, sizeof(s_out), &size));
    CLI_TEST_ASSERT_TEXT("abcd", s_out, size);
    TEST_ASSERT_TRUE(platform_file_read(qry, s_out, sizeof(s_out), &size));
    CLI_TEST_ASSERT_TEXT("held", s_out, size);
}

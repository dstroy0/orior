// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_qry_member.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// deps/base/includes/file_defs/qry/writer/qry_member.c
#include "file_defs/qry/writer/qry_member.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_read[64];

static char s_folder[PATH_MAX_LEN];

void setUp(void)
{
    cli_unity_begun();
    // the cases run with no run, so that each call reads the disk
    (void)qry_member_joined(EMBED_NULL);
    cli_unity_folder("qry_member", s_folder);
}

void tearDown(void)
{
}

void test_a_file_read_gives_its_bytes_and_their_count(void)
{
    char path[PATH_MAX_LEN];
    cli_unity_file(s_folder, "held.txt", "held");
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "held.txt", .joined = path);
    const unsigned long long size = platform_file_sized_read(path, (unsigned char *)s_read, EMBED_SIZEOF(s_read));
    CLI_TEST_ASSERT_TEXT("held", s_read, size);
}

void test_a_file_that_is_not_there_reads_as_unread(void)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "absent.txt", .joined = path);
    TEST_ASSERT_EQUAL_UINT64(PLATFORM_UNREAD,
                             platform_file_sized_read(path, (unsigned char *)s_read, EMBED_SIZEOF(s_read)));
}

void test_with_no_run_the_member_has_no_run_and_no_path(void)
{
    TEST_ASSERT_NULL(qry_member_run());
    TEST_ASSERT_NULL(qry_member_path());
}

void test_the_process_is_the_id_that_the_system_gives_this_process(void)
{
    TEST_ASSERT_EQUAL_UINT64(platform_process_id(), qry_member_process());
}

void test_the_clock_does_not_go_back(void)
{
    const unsigned long long first = qry_member_clock();
    TEST_ASSERT_GREATER_OR_EQUAL_UINT64(first, qry_member_clock());
}

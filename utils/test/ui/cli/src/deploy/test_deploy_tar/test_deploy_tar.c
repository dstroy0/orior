// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_deploy_tar.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/deploy/deploy_tar.c
//
// Its cases come from the first suite test_deploy.
//
// test_deploy.c: patterns leave out names, paths and folders, a release is named by its UTC time, a place is a machine
// or a local folder, a tar stream contains each file with its mode and a long name in a PAX header, and a difference
// shows removed and added lines
#include "includes/base/callback_cfg/callback_cfg.h"
#include "ui/cli/src/deploy/deploy_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the run that each internal call of a test reads
static CliDeployRun s_run;

static const char s_script[] = "#!/bin/sh\r\necho hi\r\n";

static unsigned char s_stream[8192];

static char s_long_name[256];

// the tar stream of a short and a long name read into s_stream: its size, at least two kibibytes
static unsigned long long tar_written(void)
{
    char dir[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    char tar[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    VerbaLinea name = {s_long_name, EMBED_SIZEOF(s_long_name), 0ULL};
    for (unsigned int at = 0u; at < 20u; at += 1u)
    {
        mmgr_line_put(&name, "folder");
    }
    (void)mmgr_line_finish(&name);
    cli_unity_folder("deploy_tar", dir);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = dir, .relative = s_long_name, .joined = folder);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder));
    mmgr_line_put(&name, "/x.txt");
    (void)mmgr_line_finish(&name);
    cli_unity_file(dir, "run.sh", s_script);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = dir, .relative = s_long_name, .joined = path);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                .bytes = s_script, .size = EMBED_SIZEOF(s_script) - 1u));
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = dir, .relative = "stream.tar", .joined = tar);
    char why[512];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    s_run.root = dir;
    s_run.deployment.from = ".";
    CliDeploySent sent[2] = {{"run.sh", 0755u, ""}, {s_long_name, 0644u, ""}};
    s_run.sent = sent;
    s_run.sents = 2u;
    const int written =
        EMBED_CALL(cli_deploy_err_msg_path_internal.tar, CliDeployErrMsgPathCtx, .run = &s_run, .path = tar,
                   .preserved = EMBED_NULL, .preserved_count = 0u, .time = 1000ULL, .err_msg = &err_msg);
    s_run.sent = EMBED_NULL;
    s_run.sents = 0u;
    TEST_ASSERT_TRUE(written);
    const unsigned long long size = qry_member_file_read(tar, s_stream, EMBED_SIZEOF(s_stream));
    TEST_ASSERT_NOT_EQUAL(QRY_MEMBER_UNREAD, size);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT64(2048ULL, size);
    return size;
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_files_header_names_it_and_its_mode(void)
{
    (void)tar_written();
    TEST_ASSERT_EQUAL_MEMORY("run.sh", s_stream, 6u);
    TEST_ASSERT_EQUAL_MEMORY("0000755", s_stream + 100, 7u);
}

void test_a_files_bytes_follow_its_header(void)
{
    (void)tar_written();
    TEST_ASSERT_EQUAL_MEMORY(s_script, s_stream + 512, EMBED_SIZEOF(s_script) - 1u);
}

void test_a_long_name_goes_in_a_pax_header(void)
{
    (void)tar_written();
    TEST_ASSERT_EQUAL_CHAR('x', (char)s_stream[1024 + 156]);
    char pax[300];
    VerbaLinea pax_line = {pax, EMBED_SIZEOF(pax), 0ULL};
    mmgr_line_put(&pax_line, "path=");
    mmgr_line_put(&pax_line, s_long_name);
    (void)mmgr_line_finish(&pax_line);
    int named = 0;
    for (unsigned long long at = 1536ULL; at + pax_line.at <= 2048ULL; at += 1ULL)
    {
        named |= memor.cmp(&(MemoriaCfg){.src = s_stream + at, .other = pax, .bytes = pax_line.at}) == 0;
    }
    TEST_ASSERT_TRUE(named);
}

void test_a_tar_stream_is_complete_blocks(void)
{
    TEST_ASSERT_EQUAL_UINT64(0ULL, tar_written() % 512ULL);
}

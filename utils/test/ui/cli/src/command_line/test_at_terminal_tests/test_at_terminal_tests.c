// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_at_terminal_tests.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/at_terminal_tests.c
//
// Its cases come from the first suite test_at_terminal.
//
// test_at_terminal.c: a window command runs at the terminal only where the terminal can do it. Branches and stashes go
// through their commands, and tests run and report each failure and the counts. The settings that a sync sends come
// in, and an undo takes them back. A window command with no window open runs at the terminal where it can, and else
// opens a window. A branch with commits of its own goes away only where the delete forces it. The update of the
// snapshots runs at the terminal, and a tree with no build tells why
#include "ui/cli/src/command_line/at_terminal.h"
#include "ui/cli/src/command_line/command_line.h"
#include "ui/cli/src/machine/settings_sync.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_out[1u << 16u];

static char s_err_buf[1u << 16u];

static char s_text[64];

// the text of the file `name` under `root`, empty where it has none, in s_text
static const char *file_text(const char *root, const char *name)
{
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = root, .relative = name, .joined = path);
    const unsigned long long size = qry_member_file_read(path, (unsigned char *)s_text, sizeof(s_text) - 1u);
    s_text[(size == QRY_MEMBER_UNREAD) ? 0u : size] = '\0';
    return s_text;
}

// settings sent from here to between, with their three folders under the test's folder
static void settings_sent(char *base, char *there, char *between)
{
    static char s_sent_out[1024];
    static char s_sent_err[1024];
    char here[CLI_PATH_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    cli_unity_folder("at_terminal_settings_sync", base);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = base, .relative = "here", .joined = here);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = base, .relative = "there", .joined = there);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = base, .relative = "between", .joined = between);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = here));
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = there));
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = between));
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = here, .relative = "user.css", .joined = path);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                .bytes = "body { color: red; }\n", .size = 21ULL));
    VerbaLinea out = {s_sent_out, sizeof(s_sent_out), 0ULL};
    VerbaLinea err_msg = {s_sent_err, sizeof(s_sent_err), 0ULL};
    (void)EMBED_CALL(cli_settings_sync_home_to.send, CliSettingsSyncHomeToCfg, .home = here, .to = between, .out = &out,
                     .err_msg = &err_msg);
}

// the sent settings read in on `there`: 1 with what it printed in s_out, or 0
static int settings_read(const char *there, const char *between)
{
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    VerbaLinea err_msg = {s_err_buf, sizeof(s_err_buf), 0ULL};
    const int read = EMBED_CALL(cli_at_terminal_count.take, CliAtTerminalCountCfg, .home = there, .from = between,
                                .chosen = NULL, .count = 0u, .out = &out, .err_msg = &err_msg);
    (void)mmgr_line_finish(&out);
    (void)mmgr_line_finish(&err_msg);
    return read;
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_settings_sent_are_read_in(void)
{
    char base[CLI_PATH_MAX_LEN];
    char there[CLI_PATH_MAX_LEN];
    char between[CLI_PATH_MAX_LEN];
    settings_sent(base, there, between);
    TEST_ASSERT_TRUE(settings_read(there, between));
    TEST_ASSERT_TRUE(
        cellul.starts(&(CatenaFinitaCfg){.src = s_out, .other = "Imported 1 file", .cap = CLI_POOL_BYTES}));
    TEST_ASSERT_EQUAL_STRING("body { color: red; }\n", file_text(there, "user.css"));
}

void test_settings_read_again_change_nothing(void)
{
    char base[CLI_PATH_MAX_LEN];
    char there[CLI_PATH_MAX_LEN];
    char between[CLI_PATH_MAX_LEN];
    char required[CLI_PATH_MAX_LEN + 64u];
    settings_sent(base, there, between);
    TEST_ASSERT_TRUE(settings_read(there, between));
    VerbaLinea line = {required, sizeof(required), 0ULL};
    mmgr_line_put(&line, between);
    mmgr_line_put(&line, " contains the settings this machine has.");
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_TRUE(settings_read(there, between));
    TEST_ASSERT_EQUAL_STRING(required, s_out);
}

void test_settings_read_in_are_undone(void)
{
    char base[CLI_PATH_MAX_LEN];
    char there[CLI_PATH_MAX_LEN];
    char between[CLI_PATH_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    char id[128] = "";
    settings_sent(base, there, between);
    TEST_ASSERT_TRUE(settings_read(there, between));
    static const char s_undo[] = "preferences sync undo ";
    const char *const undo = cellul.find(
        &(CatenaFinitaCfg){.src = s_out, .cap = CLI_POOL_BYTES, .other = s_undo, .other_cap = CLI_POOL_BYTES});
    TEST_ASSERT_NOT_NULL(undo);
    const char *const named = undo + sizeof(s_undo) - 1u;
    for (unsigned int at = 0u; (at + 1u < sizeof(id)) && (named[at] > ' '); at += 1u)
    {
        id[at] = named[at];
        id[at + 1u] = '\0';
    }
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    VerbaLinea err_msg = {s_err_buf, sizeof(s_err_buf), 0ULL};
    (void)EMBED_CALL(cli_at_terminal.undo, CliAtTerminalCfg, .home = there, .id = id, .out = &out, .err_msg = &err_msg);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = there, .relative = "user.css", .joined = path);
    TEST_ASSERT_FALSE(EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path));
}

// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_command_line_window.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/command_line_window.c
//
// The environment, the start of the remote mode and the close of the programs are the case's own. The start records
// what the window asked of it and starts no link. The read of an address is the tree's own
#include "includes/base/system_calls/query_internal.h"
#include "includes/program/command_line/command_line.h"
#include "ui/cli/src/remote/remote_mode.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// the far tree that ORIOR_REMOTE names and the far imp that ORIOR_REMOTE_IMP names, each EMBED_NULL for none
static const char *s_remote;
static const char *s_imp;

static int environment_read_given(const QueryNameValueCtx *args)
{
    const char *const value =
        cellul.eq(&(CatenaFinitaCfg){
            .src = args->name, .cap = NAME_MAX_LEN, .other = "ORIOR_REMOTE", .other_cap = EMBED_SIZEOF("ORIOR_REMOTE")})
            ? s_remote
            : s_imp;
    if (value != EMBED_NULL)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->value_out, .src = value, .cap = args->capacity});
    }
    return value != EMBED_NULL;
}

// What the start of the remote mode got: its host, its user, its command and its folder. Then whether it starts
static char s_host[PATH_MAX_LEN];
static char s_user[NAME_MAX_LEN];
static char s_command[2u * PATH_MAX_LEN];
static char s_folder[PATH_MAX_LEN];
static int s_begins;

static int remote_mode_begun_given(const CliRemoteModeCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_host, .src = args->host, .cap = EMBED_SIZEOF(s_host)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_user, .src = args->user, .cap = EMBED_SIZEOF(s_user)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_command, .src = args->command, .cap = EMBED_SIZEOF(s_command)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_folder, .src = args->folder, .cap = EMBED_SIZEOF(s_folder)});
    if (!s_begins)
    {
        mmgr_line_put(args->err_msg, "no link");
    }
    return s_begins;
}

// whether the window closed this machine's programs, as the remote mode does
static int s_programs_closed;

static void programs_closed_given(void)
{
    s_programs_closed = 1;
}

static const QueryNameValueNs s_test_environment = {.environment_read = environment_read_given};

// the source compiled here, with the case's environment, remote mode and programs
#define query_name_value_internal s_test_environment
#define cli_remote_mode_begun remote_mode_begun_given
#define platform_programs_closed programs_closed_given
#include "ui/cli/src/command_line/command_line_window.c"
#undef query_name_value_internal
#undef cli_remote_mode_begun
#undef platform_programs_closed

// ---- the fixture ----

static char s_why[ERR_MSG_MAX_LEN];

void setUp(void)
{
    cli_unity_begun();
    s_remote = EMBED_NULL;
    s_imp = EMBED_NULL;
    s_host[0] = '\0';
    s_user[0] = '\0';
    s_command[0] = '\0';
    s_folder[0] = '\0';
    s_begins = 1;
    s_programs_closed = 0;
    s_why[0] = '\0';
    memor.set(&(MemoriaCfg){.dst = &s_window, .val = 0, .bytes = EMBED_SIZEOF(s_window)});
}

void tearDown(void)
{
}

// the remote mode begun where ORIOR_REMOTE names `remote`, EMBED_NULL for none: what the call returns, with why in
// s_why
static int begun(const char *remote)
{
    s_remote = remote;
    VerbaLinea err_msg = {s_why, EMBED_SIZEOF(s_why), 0ULL};
    const int began = window_remote_begun(&err_msg);
    (void)mmgr_line_finish(&err_msg);
    return began;
}

// ---- the remote mode ----

void test_a_far_tree_over_ssh_begins_with_its_user_its_host_and_the_far_imps_command(void)
{
    TEST_ASSERT_TRUE(begun("me@host:/srv/tree"));
    TEST_ASSERT_EQUAL_STRING("host", s_host);
    TEST_ASSERT_EQUAL_STRING("me", s_user);
    TEST_ASSERT_EQUAL_STRING("/srv/tree", s_folder);
    TEST_ASSERT_EQUAL_STRING("imp sessions remote-serve '/srv/tree'", s_command);
    TEST_ASSERT_EQUAL_STRING("/srv/tree", s_window.root);
    TEST_ASSERT_TRUE(s_programs_closed);
    TEST_ASSERT_TRUE(command_line_remote());
}

void test_a_far_tree_in_a_container_or_a_distribution_begins_with_no_user(void)
{
    TEST_ASSERT_TRUE_MESSAGE(begun("docker:box:/srv/tree"), s_why);
    TEST_ASSERT_EQUAL_STRING("box", s_host);
    TEST_ASSERT_EQUAL_STRING("", s_user);
    TEST_ASSERT_EQUAL_STRING("/srv/tree", s_window.root);
    TEST_ASSERT_TRUE_MESSAGE(begun("wsl:Ubuntu:/srv/tree"), s_why);
    TEST_ASSERT_EQUAL_STRING("Ubuntu", s_host);
    TEST_ASSERT_EQUAL_STRING("", s_user);
}

void test_the_far_imp_is_the_one_that_orior_remote_imp_names(void)
{
    s_imp = "/opt/orior/imp";
    TEST_ASSERT_TRUE(begun("me@host:/srv/tree"));
    TEST_ASSERT_EQUAL_STRING("/opt/orior/imp sessions remote-serve '/srv/tree'", s_command);
}

void test_no_far_tree_an_address_that_does_not_read_or_ssh_with_no_user_begins_nothing(void)
{
    TEST_ASSERT_FALSE(begun(EMBED_NULL));
    TEST_ASSERT_FALSE(begun("me@host:"));
    TEST_ASSERT_FALSE(begun("host:/srv/tree"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("command-line-window.type-remote-folder-user"), s_why);
    TEST_ASSERT_FALSE(s_programs_closed);
}

void test_a_command_past_its_room_says_so_and_a_mode_that_does_not_begin_says_why(void)
{
    static char s_long_imp[PATH_MAX_LEN];
    memor.set(&(MemoriaCfg){.dst = s_long_imp, .val = 'i', .bytes = EMBED_SIZEOF(s_long_imp) - 1u});
    s_imp = s_long_imp;
    static char s_far[PATH_MAX_LEN];
    VerbaLinea far = {s_far, EMBED_SIZEOF(s_far), 0ULL};
    mmgr_line_put(&far, "me@host:/");
    // the longest address that ORIOR_REMOTE holds, whose quoted folder and the longest imp pass the command's room
    for (unsigned int at = 0u; at < (PATH_MAX_LEN - 10u); at += 1u)
    {
        mmgr_line_ch(&far, 'f');
    }
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_line_finish(&far));
    TEST_ASSERT_FALSE(begun(s_far));
    TEST_ASSERT_EQUAL_STRING(command_line_message("command-line-window.remote-folder-too-long"), s_why);
    s_imp = EMBED_NULL;
    s_begins = 0;
    TEST_ASSERT_FALSE(begun("me@host:/srv/tree"));
    TEST_ASSERT_EQUAL_STRING("no link", s_why);
    TEST_ASSERT_FALSE(s_programs_closed);
}

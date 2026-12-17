// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_settings_sync_export.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/machine/settings_sync_export.c
//
// Its cases come from the first suite test_settings_sync.
//
// test_settings_sync.c: settings travel by a file, are compared before they are applied, and an application is undone;
// and settings travel by a folder that is a repository and are committed
#include "ui/cli/src/code/git.h"
#include "ui/cli/src/machine/settings_sync_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_out[1u << 20u];

static char s_root[CLI_PATH_MAX_LEN];

static char s_home[CLI_PATH_MAX_LEN];

static char s_repo[CLI_PATH_MAX_LEN];

static char s_error[1024];

static VerbaLinea s_err_msg;

// `text` written to the file `name` under the root, its folder made
static void file_written(const char *name, const char *text)
{
    char path[CLI_PATH_MAX_LEN];
    char folder[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = name, .joined = path);
    if (EMBED_CALL(cli_path_out_type_internal.path_parent, CliPathOutTypeCtx, .path = path, .out = folder))
    {
        TEST_ASSERT_TRUE(
            EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder));
    }
    cli_unity_file(s_root, name, text);
}

// whether the file `name` is under the root
static int file_is(const char *name)
{
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = name, .joined = path);
    return EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path);
}

// git run in the repository with `count` words, its output in `out`: whether it ended well
static int git_run_result(const char *const *words, unsigned int count, VerbaLinea *out)
{
    out->at = 0ULL;
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    return EMBED_CALL(cli_git_root_out_count_err_msg.run, CliGitRootOutCountErrMsgCfg, .root = s_repo, .request = words,
                      .count = count, .out = out, .err_msg = &err_msg);
}

// a home written and a folder made a repository
static void repository_created(void)
{
    static const char *const s_init[2] = {"init", "-q"};
    static const char *const s_email[3] = {"config", "user.email", "orior@example.com"};
    static const char *const s_name[3] = {"config", "user.name", "orior"};
    cli_unity_folder("settings_sync_repo", s_root);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = "home", .joined = s_home);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = "repo", .joined = s_repo);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = s_repo));
    file_written("home/settings.json", "{\"zoom\": 1.1}");
    file_written("home/themes/Day.json", "{\"name\": \"Day\"}");
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    TEST_ASSERT_TRUE(git_run_result(s_init, 2u, &out));
    TEST_ASSERT_TRUE(git_run_result(s_email, 3u, &out));
    TEST_ASSERT_TRUE(git_run_result(s_name, 3u, &out));
    file_written("repo/themes/Gone.json", "{}");
}

// a send of the home to the repository, its report NUL-terminated in s_out: whether the send worked
static int repository_sent(void)
{
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    s_err_msg.at = 0ULL;
    const int sent = EMBED_CALL(cli_settings_sync_home_to.send, CliSettingsSyncHomeToCfg, .home = s_home, .to = s_repo,
                                .out = &out, .err_msg = &s_err_msg);
    s_out[out.at] = '\0';
    return sent;
}

void setUp(void)
{
    cli_unity_begun();
    s_err_msg = (VerbaLinea){s_error, sizeof(s_error), 0ULL};
}

void tearDown(void)
{
}

void test_settings_are_sent_to_a_repository_and_committed(void)
{
    repository_created();
    TEST_ASSERT_TRUE(repository_sent());
    CLI_TEST_ASSERT_CONTAINS("committed", s_out);
}

void test_the_repository_contains_what_travels_and_no_more(void)
{
    repository_created();
    TEST_ASSERT_TRUE(repository_sent());
    TEST_ASSERT_TRUE(file_is("repo/themes/Day.json"));
    TEST_ASSERT_FALSE(file_is("repo/themes/Gone.json"));
}

void test_one_commit_is_created(void)
{
    static const char *const s_log[2] = {"log", "--format=%s"};
    repository_created();
    TEST_ASSERT_TRUE(repository_sent());
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    (void)git_run_result(s_log, 2u, &out);
    // git's answer comes back trimmed: a log that is not empty has one line more than it has line ends
    unsigned int lines = (out.at != 0ULL) ? 1u : 0u;
    for (unsigned long long at = 0ULL; at < out.at; at += 1ULL)
    {
        lines += (s_out[at] == '\n') ? 1u : 0u;
    }
    TEST_ASSERT_EQUAL_UINT(1u, lines);
}

void test_sending_what_is_there_commits_nothing(void)
{
    repository_created();
    TEST_ASSERT_TRUE(repository_sent());
    TEST_ASSERT_TRUE(repository_sent());
    CLI_TEST_ASSERT_CONTAINS("already", s_out);
}

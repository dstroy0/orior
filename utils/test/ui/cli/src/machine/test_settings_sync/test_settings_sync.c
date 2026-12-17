// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_settings_sync.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/machine/settings_sync.c
//
// Its cases come from the first suite test_settings_sync.
//
// test_settings_sync.c: settings travel by a file, are compared before they are applied, and an application is undone;
// and settings travel by a folder that is a repository and are committed
#include "ui/cli/src/code/git.h"
#include "ui/cli/src/machine/settings_sync_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static CliTransferred s_packed;

static CliTransferred s_there;

static char s_out[1u << 20u];

static char s_root[CLI_PATH_MAX_LEN];

static char s_one[CLI_PATH_MAX_LEN];

static char s_two[CLI_PATH_MAX_LEN];

static char s_file[CLI_PATH_MAX_LEN];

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

// two homes written and the first packed into s_packed
static void first_home_packed(void)
{
    cli_unity_folder("settings_sync", s_root);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = "one", .joined = s_one);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = "two", .joined = s_two);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = s_two));
    file_written("one/settings.json",
                 "{\"zoom\": 1.25, \"vim\": true, \"memory-budget\": 900, \"machine\": {\"fonts\": {}}}");
    file_written("one/themes/Night.json", "{\"name\": \"Night\"}");
    file_written("one/plugins/marks/plugin.json", "{\"id\": \"marks\"}");
    file_written("one/plugin_settings/marks.json", "{\"every\": 3}");
    file_written("one/state.json", "{\"panes\": {}}");
    file_written("two/settings.json",
                 "{\"zoom\": 1.0, \"sticky\": false, \"memory-budget\": 400, \"machine\": {\"zoom\": 2}}");
    TEST_ASSERT_TRUE(EMBED_CALL(cli_settings_sync.pack, CliSettingsSyncCfg, .home = s_one, .packed = &s_packed,
                                .err_msg = &s_err_msg));
}

// the first home sent to a file and read back into s_there
static void file_read_back(void)
{
    first_home_packed();
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = "synced.json", .joined = s_file);
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_settings_sync_home_to.send, CliSettingsSyncHomeToCfg, .home = s_one, .to = s_file,
                                .out = &out, .err_msg = &s_err_msg));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_settings_sync_from.read, CliSettingsSyncFromCfg, .from = s_file,
                                .there_out = &s_there, .err_msg = &s_err_msg));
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

void test_what_travels_is_the_settings_themes_plugins_and_their_settings(void)
{
    static const char *const s_positions[4] = {"plugin_settings/marks.json", "plugins/marks/plugin.json",
                                               "settings.json", "themes/Night.json"};
    first_home_packed();
    TEST_ASSERT_EQUAL_UINT(4u, s_packed.count);
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        TEST_ASSERT_EQUAL_STRING(s_positions[at],
                                 EMBED_CALL(cli_settings_sync_transferred_at_internal.transferred_position,
                                            CliSettingsSyncTransferredAtCtx, .synced = &s_packed, .at = at));
    }
}

void test_this_machines_own_settings_stay(void)
{
    first_home_packed();
    const unsigned int settings =
        EMBED_CALL(cli_settings_sync_transferred_internal.transferred_find, CliSettingsSyncTransferredCtx,
                   .synced = &s_packed, .place = "settings.json");
    TEST_ASSERT_LESS_THAN_UINT(s_packed.count, settings);
    CLI_TEST_ASSERT_NOT_CONTAINS("memory-budget",
                                 EMBED_CALL(cli_settings_sync_transferred_at_internal.transferred_value,
                                            CliSettingsSyncTransferredAtCtx, .synced = &s_packed, .at = settings));
    CLI_TEST_ASSERT_NOT_CONTAINS("machine",
                                 EMBED_CALL(cli_settings_sync_transferred_at_internal.transferred_value,
                                            CliSettingsSyncTransferredAtCtx, .synced = &s_packed, .at = settings));
}

void test_a_file_reads_back_as_what_was_packed(void)
{
    file_read_back();
    TEST_ASSERT_EQUAL_UINT(s_packed.count, s_there.count);
    for (unsigned int at = 0u; at < s_there.count; at += 1u)
    {
        TEST_ASSERT_EQUAL_STRING(EMBED_CALL(cli_settings_sync_transferred_at_internal.transferred_position,
                                            CliSettingsSyncTransferredAtCtx, .synced = &s_packed, .at = at),
                                 EMBED_CALL(cli_settings_sync_transferred_at_internal.transferred_position,
                                            CliSettingsSyncTransferredAtCtx, .synced = &s_there, .at = at));
        TEST_ASSERT_EQUAL_STRING(EMBED_CALL(cli_settings_sync_transferred_at_internal.transferred_value,
                                            CliSettingsSyncTransferredAtCtx, .synced = &s_packed, .at = at),
                                 EMBED_CALL(cli_settings_sync_transferred_at_internal.transferred_value,
                                            CliSettingsSyncTransferredAtCtx, .synced = &s_there, .at = at));
    }
}

void test_a_file_that_transfers_no_settings_is_refused(void)
{
    cli_unity_folder("settings_sync", s_root);
    file_written("other.json", "{\"files\": {}}");
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = "other.json", .joined = s_file);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_settings_sync_from.read, CliSettingsSyncFromCfg, .from = s_file,
                                 .there_out = &s_there, .err_msg = &s_err_msg));
    (void)mmgr_line_finish(&s_err_msg);
    CLI_TEST_ASSERT_CONTAINS("no settings impero synced", s_error);
}

void test_the_repository_reads_back_what_was_sent(void)
{
    repository_created();
    TEST_ASSERT_TRUE(repository_sent());
    s_err_msg.at = 0ULL;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_settings_sync_from.read, CliSettingsSyncFromCfg, .from = s_repo,
                                .there_out = &s_there, .err_msg = &s_err_msg));
    const unsigned int day = EMBED_CALL(cli_settings_sync_transferred_internal.transferred_find,
                                        CliSettingsSyncTransferredCtx, .synced = &s_there, .place = "themes/Day.json");
    TEST_ASSERT_LESS_THAN_UINT(s_there.count, day);
    TEST_ASSERT_EQUAL_STRING("{\"name\": \"Day\"}",
                             EMBED_CALL(cli_settings_sync_transferred_at_internal.transferred_value,
                                        CliSettingsSyncTransferredAtCtx, .synced = &s_there, .at = day));
}

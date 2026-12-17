// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_settings_sync_undo.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/machine/settings_sync_undo.c
//
// Its cases come from the first suite test_settings_sync.
//
// test_settings_sync.c: settings travel by a file, are compared before they are applied, and an application is undone;
// and settings travel by a folder that is a repository and are committed
#include "ui/cli/src/code/git.h"
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/pool.h"
#include "ui/cli/src/machine/settings_sync_internal.h"
#include "ui/cli/src/messages/messages.h"
#include "ui/cli/src/text/sort.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the source compiled here, to reach the read of a saved import
#include "ui/cli/src/machine/settings_sync_undo.c"

static CliTransferred s_packed;

static CliTransferred s_there;

static char s_out[1u << 20u];

static char s_now[4096];

static char s_root[CLI_PATH_MAX_LEN];

static char s_one[CLI_PATH_MAX_LEN];

static char s_two[CLI_PATH_MAX_LEN];

static char s_file[CLI_PATH_MAX_LEN];

static char s_id[256];

static char s_error[1024];

static VerbaLinea s_err_msg;

static const CliJson *s_json;

static unsigned int s_settings;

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

// the file `name` under the root read into s_now, NUL-terminated
static void file_read(const char *name)
{
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = name, .joined = path);
    const unsigned long long size = qry_member_file_read(path, (unsigned char *)s_now, sizeof(s_now) - 1u);
    TEST_ASSERT_NOT_EQUAL(QRY_MEMBER_UNREAD, size);
    s_now[size] = '\0';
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

// the chosen files and settings applied to the second home, the record's id in s_id and its settings file parsed:
// s_settings its node
static void settings_applied(void)
{
    static const char *const s_chosen_files[3] = {"settings.json", "themes/Night.json", "../outside.json"};
    static const char *const s_chosen_keys[2] = {"zoom", "sticky"};
    file_read_back();
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_settings_sync_home.take, CliSettingsSyncHomeCfg, .home = s_two,
                                .from = "synced.json", .there = &s_there, .positions = s_chosen_files, .count = 3u,
                                .keys = s_chosen_keys, .key_count = 2u, .out = &out, .err_msg = &s_err_msg));
    unsigned int allocating = CLI_JSON_NONE;
    s_json = cli_unity_parsed(s_out, out.at, &allocating);
    const char *const id = cli_unity_member_text(allocating, "id");
    memor.cpy(&(MemoriaCfg){.dst = s_id, .src = id, .bytes = CLI_UNITY_LENGTH(id) + 1ULL});
    file_read("two/settings.json");
    s_json = cli_unity_parsed(s_now, CLI_UNITY_LENGTH(s_now), &s_settings);
}

// the count of applications recorded in the second home
static unsigned int applications_recorded(void)
{
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    EMBED_CALL(cli_settings_sync_home_to.allocations, CliSettingsSyncHomeToCfg, .home = s_two, .out = &out);
    unsigned int allocations = CLI_JSON_NONE;
    s_json = cli_unity_parsed(s_out, out.at, &allocations);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = s_json,
                                .node = allocations, .type = CFG_JSON_ARRAY));
    return s_json->node[allocations].count;
}

void setUp(void)
{
    cli_unity_begun();
    s_err_msg = (VerbaLinea){s_error, sizeof(s_error), 0ULL};
}

void tearDown(void)
{
}

void test_an_undo_removes_the_record(void)
{
    settings_applied();
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_settings_sync_home_out.undo, CliSettingsSyncHomeOutCfg, .home = s_two, .id = s_id,
                                .out = &out, .err_msg = &s_err_msg));
    TEST_ASSERT_EQUAL_UINT(0u, applications_recorded());
}

// the saved import that `text` writes read: what the read returns
static int saved_read(const char *text)
{
    static CliAllocations s_allocations;
    static char s_places[CLI_ALLOCATING_FILES][CLI_NAME_MAX_LEN];
    static unsigned char s_existed[CLI_ALLOCATING_FILES];
    char dir[CLI_PATH_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    cli_unity_folder("sync_undo_saved", dir);
    cli_unity_file(dir, "import.json", text);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = dir, .relative = "import.json", .joined = path);
    s_allocations.allocating.place = s_places;
    s_allocations.allocating.existed = s_existed;
    return EMBED_CALL(cli_allocating_read, SettingsSyncUndoCtx, .file = path, .allocating = &s_allocations.allocating,
                      .allocations = &s_allocations);
}

// a saved import whose id is `id_size` bytes, whose folder is `from_size` and whose one place is `place_size`
static const char *saved_of(unsigned int id_size, unsigned int from_size, unsigned int place_size)
{
    static char s_text[CLI_PATH_MAX_LEN * 4u];
    VerbaLinea line = {s_text, sizeof(s_text), 0ULL};
    mmgr_line_put(&line, "{\"id\":\"");
    for (unsigned int at = 0u; at < id_size; at += 1u)
    {
        mmgr_line_ch(&line, 'i');
    }
    mmgr_line_put(&line, "\",\"from\":\"/");
    for (unsigned int at = 1u; at < from_size; at += 1u)
    {
        mmgr_line_ch(&line, 'f');
    }
    mmgr_line_put(&line, "\",\"at\":5,\"files\":[[\"");
    for (unsigned int at = 0u; at < place_size; at += 1u)
    {
        mmgr_line_ch(&line, 'p');
    }
    mmgr_line_put(&line, "\",true]]}");
    (void)mmgr_line_finish(&line);
    return s_text;
}

void test_a_saved_import_whose_id_folder_or_place_passes_its_room_does_not_read(void)
{
    TEST_ASSERT_TRUE(saved_read(saved_of(31u, CLI_PATH_MAX_LEN - 1u, CLI_NAME_MAX_LEN - 1u)));
    TEST_ASSERT_FALSE(saved_read(saved_of(32u, 8u, 8u)));
    TEST_ASSERT_FALSE(saved_read(saved_of(8u, CLI_PATH_MAX_LEN, 8u)));
    TEST_ASSERT_FALSE(saved_read(saved_of(8u, 8u, CLI_NAME_MAX_LEN)));
}

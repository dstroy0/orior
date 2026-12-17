// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_state.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/machine/state.c
//
// Its cases come from the first suite test_state.
//
// test_state.c: the window's saved entries read back as saved, settings go to settings.json, each theme has its own
// file, a null entry removes it, and a stored file that cannot be read whole is not saved over
#include "ui/cli/src/machine/state.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

#define STATE_ENTRIES 10u

static const char *const s_entries[STATE_ENTRIES][2] = {
    {"scheme", "dark"},
    {"zoom", "1.1"},
    {"fonts", "{\"--code\":\"Fira Code\"}"},
    {"theme.dark", "Night"},
    {"patterns.explorer", "target\n*.log"},
    {"panes", "{\"folder\":true}"},
    {"session.D:/tree", "[\"a.rs\"]"},
    {"search.set", "\"quoted\""},
    {"themes",
     "[{\"name\":\"A/"
     "B\",\"base\":\"light\",\"colors\":{}},{\"name\":\"Night\",\"base\":\"dark\",\"colors\":{\"--bg\":\"#000\"}}]"},
    {"backup.D:/tree\nsrc/a.rs", "unsaved text"},
};

static char s_folder[CLI_PATH_MAX_LEN];

static char s_text[1u << 16u];

static char s_read[1u << 16u];

static char s_error[1024];

// whether the file `name` is in the folder
static int file_exists(const char *name)
{
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_folder, .relative = name, .joined = path);
    return EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path);
}

// the entries saved
static void entries_saved(void)
{
    VerbaLinea changes = {s_text, sizeof(s_text), 0ULL};
    mmgr_line_ch(&changes, '{');
    for (unsigned int at = 0u; at < STATE_ENTRIES; at += 1u)
    {
        mmgr_line_put(&changes, (at > 0u) ? "," : "");
        EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = &changes,
                   .text = s_entries[at][0], .length = CLI_UNITY_LENGTH(s_entries[at][0]));
        mmgr_line_ch(&changes, ':');
        EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = &changes,
                   .text = s_entries[at][1], .length = CLI_UNITY_LENGTH(s_entries[at][1]));
    }
    mmgr_line_ch(&changes, '}');
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_state_folder.save, CliStateFolderCfg, .folder = s_folder, .changes = s_text,
                                .length = changes.at, .err_msg = &err_msg));
}

// what the folder's state reads, parsed: the root's node, the text NUL-terminated in s_read
static unsigned int state_read(void)
{
    VerbaLinea read = {s_read, sizeof(s_read), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_state_out.read, CliStateOutCfg, .folder = s_folder, .out = &read));
    unsigned int root = CLI_JSON_NONE;
    (void)cli_unity_parsed(s_read, read.at, &root);
    s_read[read.at] = '\0';
    return root;
}

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("state_folder", s_folder);
    cli_unity_file(s_folder, "settings.json", "{\"auto_report\": true}");
}

void tearDown(void)
{
}

void test_nothing_reads_before_anything_is_saved(void)
{
    VerbaLinea read = {s_read, sizeof(s_read), 0ULL};
    TEST_ASSERT_FALSE(file_exists("state.json"));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_state_out.read, CliStateOutCfg, .folder = s_folder, .out = &read));
}

void test_a_value_saved_as_null_takes_its_entry_out(void)
{
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    TEST_ASSERT_TRUE(cli_state_value_save(
        &(CliStateValueCfg){.folder = s_folder, .key = "macro.one", .value = "keys", .err_msg = &err_msg}));
    TEST_ASSERT_EQUAL_STRING("keys", cli_unity_member_text(state_read(), "macro.one"));
    TEST_ASSERT_TRUE(cli_state_value_save(
        &(CliStateValueCfg){.folder = s_folder, .key = "macro.one", .value = NULL, .err_msg = &err_msg}));
    CLI_TEST_ASSERT_NOT_CONTAINS("macro.one", (state_read(), s_read));
}

void test_an_entry_is_read_by_its_place_and_its_size_by_its_key(void)
{
    entries_saved();
    CliStateEntries entries =
        cli_state_entries_alloc(&(CliStateEntriesCfg){.folder = s_folder, .owner = g_cli_text_owner});
    TEST_ASSERT_NOT_NULL(entries.cell);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(STATE_ENTRIES, entries.count);
    int zoom_read = 0;
    for (unsigned int at = 0u; at < entries.count; at += 1u)
    {
        char key_text[CLI_NAME_MAX_LEN];
        char value_text[256];
        const char *const key = cli_state_entry_key(
            &(CliStateEntryCfg){.entries = &entries, .at = at, .out = key_text, .capacity = sizeof(key_text)});
        const char *const text = cli_state_entry_text(
            &(CliStateEntryCfg){.entries = &entries, .at = at, .out = value_text, .capacity = sizeof(value_text)});
        TEST_ASSERT_NOT_NULL(key);
        TEST_ASSERT_NOT_NULL(text);
        if (cellul.eq(&(CatenaFinitaCfg){.src = key, .other = "zoom", .cap = CLI_NAME_MAX_LEN}))
        {
            TEST_ASSERT_EQUAL_STRING("1.1", text);
            zoom_read = 1;
        }
    }
    TEST_ASSERT_TRUE(zoom_read);
    TEST_ASSERT_EQUAL_UINT64(3ULL, cli_state_entry_size(&(CliStateEntryCfg){.entries = &entries, .key = "zoom"}));
    TEST_ASSERT_EQUAL_UINT64(CLI_STATE_NONE,
                             cli_state_entry_size(&(CliStateEntryCfg){.entries = &entries, .key = "none"}));
    cli_state_entries_release(&(CliStateEntriesCfg){.entries = &entries, .owner = g_cli_text_owner});
}

void test_the_synced_entries_are_the_settings_and_the_themes_and_a_value_is_read_back_as_the_page_stores_it(void)
{
    static const char s_values[] = "{\"a\":\"text\",\"b\":[1,2]}";
    char text[64];
    VerbaLinea out = {text, sizeof(text), 0ULL};
    unsigned int root = CLI_JSON_NONE;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_state_table.is_synced, CliStateCfg, .key = "themes"));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_state_table.is_synced, CliStateCfg, .key = "backup.D:/tree\nsrc/a.rs"));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_state_table.is_synced, CliStateCfg, .key = "session.D:/tree"));
    const CliJson *const json = cli_unity_parsed(s_values, sizeof(s_values) - 1u, &root);
    EMBED_CALL(cli_state_json.read_back, CliStateJsonCfg, .json = json,
               .value = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                   .object = root, .name = "a"),
               .out = &out);
    CLI_TEST_ASSERT_TEXT("text", text, out.at);
    out.at = 0ULL;
    EMBED_CALL(cli_state_json.read_back, CliStateJsonCfg, .json = json,
               .value = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                   .object = root, .name = "b"),
               .out = &out);
    CLI_TEST_ASSERT_TEXT("[1,2]", text, out.at);
}

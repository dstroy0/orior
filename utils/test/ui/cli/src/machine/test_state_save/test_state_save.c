// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_state_save.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// deps/base/includes/program/machine/state_save.c
//
// The saved entries of the window read back as they were, and settings go to settings.json. Each theme has its own
// file, and a null entry removes it. A save does not go over a stored file with text that does not read. It goes over a
// file of only zero bytes, which has no entry
#include "program/machine/state.h"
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

static char s_folder[PATH_MAX_LEN];

static char s_text[1u << 16u];

static char s_read[1u << 16u];

static char s_error[1024];

// whether the file `name` is in the folder
static int file_exists(const char *name)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = name, .joined = path);
    return EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path);
}

// the entries saved
static void entries_saved(void)
{
    VerbaLinea changes = {s_text, EMBED_SIZEOF(s_text), 0ULL};
    mmgr_line_ch(&changes, '{');
    for (unsigned int at = 0u; at < STATE_ENTRIES; at += 1u)
    {
        mmgr_line_put(&changes, (at > 0u) ? "," : "");
        EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = &changes, .text = s_entries[at][0],
                   .length = CLI_UNITY_LENGTH(s_entries[at][0]));
        mmgr_line_ch(&changes, ':');
        EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = &changes, .text = s_entries[at][1],
                   .length = CLI_UNITY_LENGTH(s_entries[at][1]));
    }
    mmgr_line_ch(&changes, '}');
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(state_folder.save, StateFolderCfg, .folder = s_folder, .changes = s_text,
                                .length = changes.at, .err_msg = &err_msg));
}

// what the folder's state reads, parsed: the root's node, the text NUL-terminated in s_read
static unsigned int state_read(void)
{
    VerbaLinea read = {s_read, EMBED_SIZEOF(s_read), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(machine_state_out.read, StateOutCfg, .folder = s_folder, .out = &read));
    unsigned int root = JSON_NONE;
    (void)cli_unity_parsed(s_read, read.at, &root);
    s_read[read.at] = '\0';
    return root;
}

// the entries removed by null, the theme A/B gone from the list
static void entries_removed(void)
{
    static const char s_removed[] =
        "{\"zoom\":null,\"themes\":\"[{\\\"name\\\":\\\"Night\\\",\\\"base\\\":\\\"dark\\\","
        "\\\"colors\\\":{}}]\",\"backup.D:/tree\\nsrc/a.rs\":null}";
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(state_folder.save, StateFolderCfg, .folder = s_folder, .changes = s_removed,
                                .length = EMBED_SIZEOF(s_removed) - 1u, .err_msg = &err_msg));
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

void test_every_entry_reads_back_as_saved(void)
{
    entries_saved();
    const unsigned int root = state_read();
    for (unsigned int at = 0u; at < STATE_ENTRIES; at += 1u)
    {
        TEST_ASSERT_EQUAL_STRING_MESSAGE(s_entries[at][1], cli_unity_member_text(root, s_entries[at][0]),
                                         s_entries[at][0]);
    }
}

void test_a_setting_in_settings_json_reads_too(void)
{
    entries_saved();
    TEST_ASSERT_EQUAL_STRING("true", cli_unity_member_text(state_read(), "auto_report"));
}

void test_settings_are_written_to_settings_json(void)
{
    entries_saved();
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "settings.json", .joined = path);
    const unsigned long long size = qry_member_file_read(path, (unsigned char *)s_text, EMBED_SIZEOF(s_text) - 1u);
    TEST_ASSERT_NOT_EQUAL(QRY_MEMBER_UNREAD, size);
    s_text[size] = '\0';
    CLI_TEST_ASSERT_CONTAINS("\"zoom\": 1.1", s_text);
    CLI_TEST_ASSERT_CONTAINS("\"theme.dark\": \"Night\"", s_text);
}

void test_the_windows_own_state_is_not_written_to_settings_json(void)
{
    entries_saved();
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "settings.json", .joined = path);
    const unsigned long long size = qry_member_file_read(path, (unsigned char *)s_text, EMBED_SIZEOF(s_text) - 1u);
    TEST_ASSERT_NOT_EQUAL(QRY_MEMBER_UNREAD, size);
    s_text[size] = '\0';
    CLI_TEST_ASSERT_NOT_CONTAINS("panes", s_text);
}

void test_each_theme_has_its_own_file(void)
{
    entries_saved();
    TEST_ASSERT_TRUE(file_exists("themes/Night.json"));
    TEST_ASSERT_TRUE(file_exists("themes/A_B.json"));
}

void test_a_null_entry_removes_it(void)
{
    entries_saved();
    entries_removed();
    TEST_ASSERT_EQUAL_STRING("", cli_unity_member_text(state_read(), "zoom"));
    CLI_TEST_ASSERT_NOT_CONTAINS("\"backup.", s_read);
}

void test_a_removed_theme_loses_its_file(void)
{
    entries_saved();
    entries_removed();
    TEST_ASSERT_FALSE(file_exists("themes/A_B.json"));
    TEST_ASSERT_TRUE(file_exists("themes/Night.json"));
}

void test_a_save_over_a_file_that_is_not_an_object_is_refused_with_a_reason(void)
{
    static const char s_late[] = "{\"late\":\"x\"}";
    cli_unity_file(s_folder, "state.json", "not an object of entries");
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_FALSE(EMBED_CALL(state_folder.save, StateFolderCfg, .folder = s_folder, .changes = s_late,
                                 .length = EMBED_SIZEOF(s_late) - 1u, .err_msg = &err_msg));
    TEST_ASSERT_NOT_EQUAL(0ULL, err_msg.at);
}

void test_a_save_over_a_file_of_only_zero_bytes_goes(void)
{
    static const char s_late[] = "{\"panes\":\"x\"}";
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "state.json", .joined = path);
    memor.set(&(MemoriaCfg){.dst = s_text, .val = 0, .bytes = 4067u});
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                .bytes = s_text, .size = 4067u));
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(state_folder.save, StateFolderCfg, .folder = s_folder, .changes = s_late,
                                .length = EMBED_SIZEOF(s_late) - 1u, .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_STRING("x", cli_unity_member_text(state_read(), "panes"));
}

void test_a_save_over_zero_bytes_with_text_after_them_is_refused(void)
{
    static const char s_late[] = "{\"panes\":\"x\"}";
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "state.json", .joined = path);
    memor.set(&(MemoriaCfg){.dst = s_text, .val = 0, .bytes = 4067u});
    s_text[4066] = '}';
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                .bytes = s_text, .size = 4067u));
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_FALSE(EMBED_CALL(state_folder.save, StateFolderCfg, .folder = s_folder, .changes = s_late,
                                 .length = EMBED_SIZEOF(s_late) - 1u, .err_msg = &err_msg));
}

void test_a_refused_save_leaves_the_stored_file_unchanged(void)
{
    static const char s_late[] = "{\"late\":\"x\"}";
    cli_unity_file(s_folder, "state.json", "not an object of entries");
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    (void)EMBED_CALL(state_folder.save, StateFolderCfg, .folder = s_folder, .changes = s_late,
                     .length = EMBED_SIZEOF(s_late) - 1u, .err_msg = &err_msg);
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "state.json", .joined = path);
    const unsigned long long size = qry_member_file_read(path, (unsigned char *)s_text, EMBED_SIZEOF(s_text) - 1u);
    CLI_TEST_ASSERT_TEXT("not an object of entries", s_text, size);
}

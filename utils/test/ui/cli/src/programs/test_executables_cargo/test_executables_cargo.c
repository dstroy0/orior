// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_executables_cargo.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/programs/executables_cargo.c
//
// Cargo's named and found binaries, and none where autobins is off or the manifest is a workspace
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/catalog.h"
#include "ui/cli/src/programs/executables_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char s_cargo_manifest[] = "[package]\nname = \"tool\" # the package\n\n[[bin]]\nname = 'second'\npath = "
                                       "\"src/second.rs\"\n\n[dependencies]\nname = \"not this\"\n";

static CliNames s_names;

// a file of the tree `dir` written at `path`, its folder made
static void file_written(const char *dir, const char *path, const char *text)
{
    char file[CLI_PATH_MAX_LEN];
    char folder[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = dir, .relative = path, .joined = file);
    if (EMBED_CALL(cli_path_out_type_internal.path_parent, CliPathOutTypeCtx, .path = file, .out = folder))
    {
        (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder);
    }
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = file,
                                        .bytes = text, .size = CLI_UNITY_LENGTH(text)),
                             path);
}

// the names s_names contains, joined by `|`, each `name=value` where `values`, asserted against `required`
static void assert_names(int values, const char *required)
{
    char out[1024];
    VerbaLinea line = {out, sizeof(out), 0ULL};
    for (unsigned int at = 0u; at < s_names.count; at += 1u)
    {
        mmgr_line_put(&line, (at > 0u) ? "|" : "");
        mmgr_line_put(&line, s_names.name[at]);
        if (values)
        {
            mmgr_line_ch(&line, '=');
            mmgr_line_put(&line, s_names.value[at]);
        }
    }
    CLI_TEST_ASSERT_TEXT(required, out, line.at);
}

// a tree of a Cargo package with four binaries; its manifest's path in `manifest`
static void cargo_tree_written(char *manifest)
{
    char dir[CLI_PATH_MAX_LEN];
    cli_unity_folder("executables_cargo", dir);
    file_written(dir, "Cargo.toml", s_cargo_manifest);
    file_written(dir, "src/main.rs", "fn main() {}\n");
    file_written(dir, "src/bin/third.rs", "fn main() {}\n");
    file_written(dir, "src/bin/fourth/main.rs", "fn main() {}\n");
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = dir, .relative = "Cargo.toml", .joined = manifest);
    s_names.count = 0u;
}

void setUp(void)
{
    cli_unity_begun();
    s_names.count = 0u;
}

void tearDown(void)
{
}

void test_cargo_lists_its_named_and_found_binaries(void)
{
    char manifest[CLI_PATH_MAX_LEN];
    cargo_tree_written(manifest);
    EMBED_CALL(cli_executables_names_internal.cargo_bins, CliExecutablesNamesCtx, .manifest = manifest,
               .text = s_cargo_manifest, .names = &s_names);
    assert_names(0, "second|tool|fourth|third");
}

void test_cargo_lists_no_binaries_where_autobins_is_off(void)
{
    char manifest[CLI_PATH_MAX_LEN];
    cargo_tree_written(manifest);
    EMBED_CALL(cli_executables_names_internal.cargo_bins, CliExecutablesNamesCtx, .manifest = manifest,
               .text = "[package]\nname = \"tool\"\nautobins = false\n", .names = &s_names);
    TEST_ASSERT_EQUAL_UINT(0u, s_names.count);
}

void test_cargo_lists_no_binaries_of_a_workspace(void)
{
    char manifest[CLI_PATH_MAX_LEN];
    cargo_tree_written(manifest);
    EMBED_CALL(cli_executables_names_internal.cargo_bins, CliExecutablesNamesCtx, .manifest = manifest,
               .text = "[workspace]\nmembers = [\"a\"]\n", .names = &s_names);
    TEST_ASSERT_EQUAL_UINT(0u, s_names.count);
}

void test_a_name_past_a_names_room_names_no_binary_and_no_package(void)
{
    static char s_text[CLI_NAME_MAX_LEN * 4u];
    char manifest[CLI_PATH_MAX_LEN];
    cargo_tree_written(manifest);
    // a [[bin]] whose name passes its room: the rest of the package lists as before
    VerbaLinea text = {s_text, sizeof(s_text), 0ULL};
    mmgr_line_put(&text, "[package]\nname = \"tool\"\n\n[[bin]]\nname = \"");
    for (unsigned int at = 0u; at < CLI_NAME_MAX_LEN; at += 1u)
    {
        mmgr_line_ch(&text, 'b');
    }
    mmgr_line_put(&text, "\"\npath = \"src/second.rs\"\n");
    (void)mmgr_line_finish(&text);
    EMBED_CALL(cli_executables_names_internal.cargo_bins, CliExecutablesNamesCtx, .manifest = manifest, .text = s_text,
               .names = &s_names);
    assert_names(0, "tool|fourth|third");
    // a package whose name passes its room lists none
    s_names.count = 0u;
    text.at = 0ULL;
    mmgr_line_put(&text, "[package]\nname = \"");
    for (unsigned int at = 0u; at < CLI_NAME_MAX_LEN; at += 1u)
    {
        mmgr_line_ch(&text, 'p');
    }
    mmgr_line_put(&text, "\"\n");
    (void)mmgr_line_finish(&text);
    EMBED_CALL(cli_executables_names_internal.cargo_bins, CliExecutablesNamesCtx, .manifest = manifest, .text = s_text,
               .names = &s_names);
    TEST_ASSERT_EQUAL_UINT(0u, s_names.count);
}

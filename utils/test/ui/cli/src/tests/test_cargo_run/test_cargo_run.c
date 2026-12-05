// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_cargo_run.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/tests/cargo_run.c
//
// Its cases come from the first suite test_cargo_tests.
//
// test_cargo_tests.c: a tree's Rust tests: tests are found past strings, comments and lifetimes, a package's targets
// and modules name each test, and the harness's report places each result and failure
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/tests/cargo_report.h"
#include "ui/cli/src/tests/cargo_tests_internal.h"
#include "ui/cli/src/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static CliCargoTests s_tests;

static char s_out[4096];

// the `count` files, each a path and its text, written in a fresh folder `folder_name`, and its tests searched into
// s_tests
static void files_found(const char *const (*files)[2], unsigned int count, const char *folder_name)
{
    char dir[CLI_PATH_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    char folder[CLI_PATH_MAX_LEN];
    cli_unity_folder(folder_name, dir);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = dir, .relative = files[at][0], .joined = path);
        if (EMBED_CALL(cli_path_out_type_internal.path_parent, CliPathOutTypeCtx, .path = path, .out = folder))
        {
            TEST_ASSERT_TRUE(
                EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder));
        }
        cli_unity_file(dir, files[at][0], files[at][1]);
    }
    EMBED_CALL(cli_cargo_tests_table.cargo_find, CliCargoTestsCfg, .root = dir, .tests = &s_tests);
}

// a package of a library, a binary, an integration test and a named test searched into s_tests
static void package_found(void)
{
    static const char *const s_files[9][2] = {
        {"crate/Cargo.toml",
         "[package]\nname = \"thing\"\nedition = \"2021\"\n\n[[test]]\nname = \"named\"\npath = \"checks/named.rs\"\n"},
        {"crate/src/lib.rs", "pub mod parts;\nmod flat;\n#[test]\nfn at_top() {}\n"},
        {"crate/src/parts/mod.rs", "mod inner;\n"},
        {"crate/src/parts/inner.rs", "#[cfg(test)]\nmod checks {\n    #[test]\n    fn deep() {}\n}\n"},
        {"crate/src/flat.rs", "mod below;\n"},
        {"crate/src/flat/below.rs", "#[test]\nfn under_flat() {}\n"},
        {"crate/src/main.rs", "#[test]\nfn in_main() {}\n"},
        {"crate/tests/whole.rs", "#[test]\nfn integration() {}\n"},
        {"crate/checks/named.rs", "#[test]\nfn listed() {}\n"}};
    files_found(s_files, 9u, "cargo_found");
}

// a target written as `type` or `type:name`
static void target_written(VerbaLinea *out, const CliCargoTarget *target)
{
    static const char *const s_types[3] = {"lib", "bin", "test"};
    mmgr_line_put(out, s_types[(target->type < 3u) ? target->type : 0u]);
    if (target->name != NULL)
    {
        mmgr_line_ch(out, ':');
        mmgr_line_put(out, target->name);
    }
}

// each test s_tests holds written `id target full class` on a line of its own into s_out, the tests then released: the
// bytes written
static unsigned long long found_written(void)
{
    VerbaLinea line = {s_out, sizeof(s_out), 0ULL};
    for (unsigned int at = 0u; at < s_tests.count; at += 1u)
    {
        const CliCargoFound *const one = &s_tests.found[at];
        mmgr_line_put(&line, (at > 0u) ? "\n" : "");
        mmgr_line_put(&line, one->test.id);
        mmgr_line_ch(&line, ' ');
        target_written(&line, &one->target);
        mmgr_line_ch(&line, ' ');
        mmgr_line_put(&line, one->full);
        mmgr_line_ch(&line, ' ');
        mmgr_line_put(&line, (one->test.class_name != NULL) ? one->test.class_name : "-");
    }
    CliCargoPiece *piece = s_tests.pieces;
    while (piece != NULL)
    {
        CliCargoPiece *const next = piece->next;
        g_platform_guard->buf_release(piece, g_cli_cargo_owner);
        piece = next;
    }
    g_platform_guard->buf_release(s_tests.found, g_cli_cargo_owner);
    *(&s_tests) = (CliCargoTests){NULL, 0u, 0u, NULL, 0ULL, 0};
    return line.at;
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_the_targets_the_tests_given_reach_are_counted_and_the_runs_take_given_back(void)
{
    static const char *const s_supplied[3] = {"crate/src/lib.rs::at_top", "crate/src/main.rs::in_main",
                                              "crate/src/flat/below.rs::under_flat"};
    char dir[CLI_PATH_MAX_LEN];
    package_found();
    const unsigned long long found_in_use = mmgr_owner_in_use(g_cli_cargo_owner);
    (void)found_written();
    TEST_ASSERT_TRUE(EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = "cargo_found",
                                .full = dir, .capacity = CLI_PATH_MAX_LEN));
    const unsigned int targets = EMBED_CALL(cli_cargo_tests_input_table.cargo_targets_free, CliCargoTestsInputCfg,
                                            .root = dir, .supplied = s_supplied, .count = 3u);
    TEST_ASSERT_EQUAL_UINT(2u, targets);
    TEST_ASSERT_EQUAL_UINT64(found_in_use, mmgr_owner_in_use(g_cli_cargo_owner));
}

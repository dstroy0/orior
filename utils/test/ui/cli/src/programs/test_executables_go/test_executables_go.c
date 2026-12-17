// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_executables_go.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/programs/executables_go.c
//
// Go's main packages by folder
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/catalog.h"
#include "ui/cli/src/programs/executables_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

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

void setUp(void)
{
    cli_unity_begun();
    s_names.count = 0u;
}

void tearDown(void)
{
}

void test_go_lists_its_main_packages_by_folder(void)
{
    static const char s_module[] = "module example.com/top/thing\n\ngo 1.22\n";
    char dir[CLI_PATH_MAX_LEN];
    char manifest[CLI_PATH_MAX_LEN];
    cli_unity_folder("executables_go", dir);
    file_written(dir, "go.mod", s_module);
    file_written(dir, "main.go", "// Command thing.\n//go:build linux || windows\n\npackage main\n");
    file_written(dir, "cmd/serve/serve.go", "/* the server\n */\npackage main\n");
    file_written(dir, "cmd/serve/serve_test.go", "package main_test\n");
    file_written(dir, "lib/lib.go", "package lib\n");
    file_written(dir, "inner/go.mod", "module example.com/inner\n");
    file_written(dir, "inner/main.go", "package main\n");
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = dir, .relative = "go.mod", .joined = manifest);
    EMBED_CALL(cli_executables_text_module_internal.go_mains, CliExecutablesTextModuleCtx, .module_text = manifest,
               .text = s_module, .mains = &s_names);
    assert_names(1, "serve=./cmd/serve|thing=.");
}

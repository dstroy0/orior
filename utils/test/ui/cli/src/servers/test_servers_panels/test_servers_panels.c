// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_servers_panels.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/servers/servers_panels.c
//
// Its cases come from the first suite test_references.
//
// test_references.c: the tree lists the references of a name by file, and the callers of a function, each with its
// line. A file's row closes and opens its references, and a reference's row names its place. The tree finds the
// definition in effect. A rename writes the name in every file's view. The rename refuses a new name that is no name.
// A place on no name gives nothing
#include "ui/cli/src/code/references.h"
#include "ui/cli/src/code/symbols.h"
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/editor/view.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char s_shape_text[] = "#ifndef SHAPE_H\n#define SHAPE_H\nint area(int side);\n#define SIDES 4\n#endif\n";

static const char s_area_text[] = "#include \"shape.h\"\nint area(int n)\n{\n    return n * n * SIDES;\n}\n";

static const char s_use_text[] =
    "#include \"shape.h\"\nint total(int n)\n{\n    int w = area(n) + SIDES;\n    return w + area(1);\n}\n";

static char s_tree[CLI_PATH_MAX_LEN];

static char s_why[CLI_ERR_MSG_MAX_LEN];

static VerbaLinea s_err_msg;

static int s_begun;

// the tree made once: a git repository of three C files under src
static void tree_begun(void)
{
    if (s_begun)
    {
        return;
    }
    s_begun = 1;
    cli_unity_folder("build/harness/references_tree", s_tree);
    const char *const init[2] = {"init", "-q"};
    cli_unity_git(s_tree, init, 2u);
    char src[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_tree, .relative = "src", .joined = src);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = src);
    cli_unity_file(s_tree, "src/shape.h", s_shape_text);
    cli_unity_file(s_tree, "src/area.c", s_area_text);
    cli_unity_file(s_tree, "src/use.c", s_use_text);
    const char *const add[2] = {"add", "-A"};
    cli_unity_git(s_tree, add, 2u);
    EMBED_CALL(cli_symbols_context.tree_list, CliSymbolsContextCfg, .root = s_tree);
    // the tree's declarations read on the walk's thread, waited for as the window waits for them
    EMBED_CALL(cli_symbols_root.tree_walk, CliSymbolsRootCfg, .root = s_tree);
    CliWake pause = CLI_WAKE_INIT;
    const unsigned long long last_ms = cli_clock_milliseconds() + 10000ULL;
    while (cli_tree_unwalked() && (cli_clock_milliseconds() < last_ms))
    {
        (void)EMBED_CALL(cli_wake_internal.wake_wait_for, CliWakeCtx, .wake = &pause, .milliseconds_u64 = 5ULL);
    }
    TEST_ASSERT_FALSE_MESSAGE(cli_tree_unwalked(), "the tree is walked");
}

void setUp(void)
{
    cli_unity_begun();
    s_err_msg = (VerbaLinea){s_why, sizeof(s_why), 0ULL};
    tree_begun();
    cli_references_end();
}

void tearDown(void)
{
    cli_references_end();
}

void test_the_definition_is_the_declaration_the_hover_shows_first(void)
{
    char path[CLI_PATH_MAX_LEN];
    unsigned long long line = 0ULL;
    unsigned long long col = 0ULL;
    TEST_ASSERT_EQUAL_INT(1, cli_references_definition(&(CliReferencesPlaceCfg){.root = s_tree,
                                                                                .path = "src/use.c",
                                                                                .line = 3u,
                                                                                .name = "area",
                                                                                .path_out = path,
                                                                                .line_out = &line,
                                                                                .col_out = &col}));
    TEST_ASSERT_EQUAL_STRING("src/area.c", path);
    TEST_ASSERT_EQUAL_UINT64(1ULL, line);
    TEST_ASSERT_EQUAL_UINT64(4ULL, col);
    TEST_ASSERT_EQUAL_INT(0, cli_references_definition(&(CliReferencesPlaceCfg){.root = s_tree,
                                                                                .path = "src/use.c",
                                                                                .line = 3u,
                                                                                .name = "nowhere",
                                                                                .path_out = path,
                                                                                .line_out = &line,
                                                                                .col_out = &col}));
}

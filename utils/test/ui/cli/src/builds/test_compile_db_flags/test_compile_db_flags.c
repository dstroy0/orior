// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_compile_db_flags.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/builds/compile_db_flags.c
//
// Its cases come from the first suite test_compile_db.
//
// test_compile_db.c: the compilation database: a CMake reply gives each source the build's compiler, includes and
// defines, a tree's own database is read for its compilers, and a command line's quoted words stay whole
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/text/text.h"
#include "ui/cli/src/builds/compile_db_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static Words s_words;

static char s_flags_dir[PATH_MAX_LEN];

static int s_flags_run_result;

static char s_listed[1u << 12u];

static VerbaLinea s_listing;

// a path with each `\` a `/` into `out`, PATH_MAX_LEN bytes
static void forward_slashed(const char *path, char *out)
{
    memor.cpy(&(MemoriaCfg){.dst = out, .src = path, .bytes = CLI_UNITY_LENGTH(path) + 1ULL});
    for (char *at = out; at[0] != '\0'; at += 1)
    {
        at[0] = (at[0] == '\\') ? '/' : at[0];
    }
}

// a tree whose own database gives two files defines, include folders and a file included first, written once
static void flags_written(void)
{
    if (s_flags_run_result)
    {
        return;
    }
    s_flags_run_result = 1;
    char out[PATH_MAX_LEN];
    cli_unity_folder("compile_db_flags", s_flags_dir);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_flags_dir, .relative = "out", .joined = out);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = out));
    cli_unity_file(s_flags_dir, ".clangd", "CompileFlags:\n  CompilationDatabase: out\n");
    // the entries' files stand under the tree's top, each named from its folder, the tree's top, written with forward
    // slashes as JSON takes them
    char slashed[PATH_MAX_LEN];
    forward_slashed(s_flags_dir, slashed);
    VerbaLinea database = {s_listed, EMBED_SIZEOF(s_listed), 0ULL};
    mmgr_line_put(&database, "[{\"directory\": \"");
    mmgr_line_put(&database, slashed);
    mmgr_line_put(&database, "\", \"file\": \"");
    mmgr_line_put(&database, slashed);
    mmgr_line_put(
        &database,
        "/src/a.c\", \"command\": \"gcc -DALPHA=1 -DBETA -Iinc -include pre.h -c src/a.c\"}, {\"directory\": \"");
    mmgr_line_put(&database, slashed);
    mmgr_line_put(&database, "\", \"file\": \"");
    mmgr_line_put(&database, slashed);
    mmgr_line_put(&database, "/src/b.c\", \"command\": \"gcc -DALPHA=1 -Iother -c src/b.c\"}]");
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_line_finish(&database));
    cli_unity_file(out, "compile_commands.json", s_listed);
}

// a define written `name=value` on a line of s_listing
static void define_recorded(const CliDefineEachCfg *args)
{
    mmgr_line_put(&s_listing, args->define->name);
    mmgr_line_ch(&s_listing, '=');
    mmgr_line_put(&s_listing, (args->define->value != EMBED_NULL) ? args->define->value : "");
    mmgr_line_ch(&s_listing, '\n');
}

// an include folder or file written on a line of s_listing
static void include_recorded(const EachPathTypeCfg *args)
{
    mmgr_line_put(&s_listing, args->path);
    mmgr_line_ch(&s_listing, '\n');
}

void setUp(void)
{
    cli_unity_begun();
    s_words.count = 0u;
    s_words.used = 0u;
}

void tearDown(void)
{
}

void test_a_files_defines_come_from_its_entry_and_its_folders(void)
{
    flags_written();
    s_listing = (VerbaLinea){s_listed, EMBED_SIZEOF(s_listed), 0ULL};
    EMBED_CALL(cli_compile_db_root.defines_get, CliCompileDbRootCfg, .root = s_flags_dir, .path = "src/a.c",
               .each_define_each = define_recorded, .context = EMBED_NULL);
    (void)mmgr_line_finish(&s_listing);
    CLI_TEST_ASSERT_CONTAINS("ALPHA=1\n", s_listed);
    CLI_TEST_ASSERT_CONTAINS("BETA=", s_listed);
    s_listing = (VerbaLinea){s_listed, EMBED_SIZEOF(s_listed), 0ULL};
    EMBED_CALL(cli_compile_db_root.defines_get, CliCompileDbRootCfg, .root = s_flags_dir, .path = "src/b.c",
               .each_define_each = define_recorded, .context = EMBED_NULL);
    (void)mmgr_line_finish(&s_listing);
    CLI_TEST_ASSERT_CONTAINS("ALPHA=1\n", s_listed);
    TEST_ASSERT_NULL(cellul.find(
        &(CatenaFinitaCfg){.src = s_listed, .other = "BETA", .cap = EMBED_SIZEOF(s_listed), .other_cap = 5ULL}));
}

void test_a_files_includes_are_its_entrys_and_the_trees_are_every_entrys_once(void)
{
    flags_written();
    s_listing = (VerbaLinea){s_listed, EMBED_SIZEOF(s_listed), 0ULL};
    EMBED_CALL(cli_compile_db_root_path.includes_get, CliCompileDbRootPathCfg, .root = s_flags_dir, .path = "src/a.c",
               .each = include_recorded, .context = EMBED_NULL);
    (void)mmgr_line_finish(&s_listing);
    CLI_TEST_ASSERT_CONTAINS("inc\n", s_listed);
    CLI_TEST_ASSERT_CONTAINS("pre.h\n", s_listed);
    TEST_ASSERT_NULL(cellul.find(
        &(CatenaFinitaCfg){.src = s_listed, .other = "other", .cap = EMBED_SIZEOF(s_listed), .other_cap = 6ULL}));
    s_listing = (VerbaLinea){s_listed, EMBED_SIZEOF(s_listed), 0ULL};
    EMBED_CALL(cli_compile_db_root_path.includes_all, CliCompileDbRootPathCfg, .root = s_flags_dir,
               .each = include_recorded, .context = EMBED_NULL);
    (void)mmgr_line_finish(&s_listing);
    CLI_TEST_ASSERT_CONTAINS("inc\n", s_listed);
    CLI_TEST_ASSERT_CONTAINS("other\n", s_listed);
    CLI_TEST_ASSERT_CONTAINS("pre.h\n", s_listed);
}

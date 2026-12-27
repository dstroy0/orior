// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_python_paths_search.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/python_paths_search.c
//
// Each case writes a tree of Python scripts into a folder of its own, and the search reads them from the disk. The
// pool's movable and temporary cells refuse the ones that a case names
#include "ui/cli/src/code/python_paths.h"
#include "ui/cli/src/code/python_paths_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// the movable and the temporary cells at the counts that a case names refused, none where 0
static unsigned int s_movable_refused;
static unsigned int s_movable_taken;
static unsigned int s_temporary_refused;
static unsigned int s_temporary_taken;
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *s_test_guard = &s_guard;

static const CarcerMovableEntry *movable_given(embed_word size, const CellOwner *owner)
{
    s_movable_taken += 1u;
    return (s_movable_taken == s_movable_refused) ? EMBED_NULL : g_platform_guard->movable_buf_alloc(size, owner);
}

static void *temporary_given(embed_word size, const CellOwner *owner)
{
    s_temporary_taken += 1u;
    return (s_temporary_taken == s_temporary_refused) ? EMBED_NULL : g_platform_guard->temporary_buf_alloc(size, owner);
}

// whether the read of a script's bytes fails, as a file the search lists but cannot open
static int s_read_refused;

static unsigned char *file_alloc_given(const CommandLinePathCtx *args)
{
    return s_read_refused ? EMBED_NULL : path_internal.file_alloc(args);
}

static const PathNs s_test_path = {.file_alloc = file_alloc_given};

#define g_platform_guard s_test_guard
#define path_internal s_test_path
#include "ui/cli/src/code/python_paths_search.c"
#undef g_platform_guard
#undef path_internal

// ---- the tree ----

static char s_root[PATH_MAX_LEN];
// the folders that the search gave, each after a `|`, from the tree's top
static char s_found[4096];

static void found(const EachPathCfg *args)
{
    (void)args->context;
    VerbaLinea line = {s_found, EMBED_SIZEOF(s_found), CLI_UNITY_LENGTH(s_found)};
    mmgr_line_ch(&line, '|');
    const unsigned long long root = CLI_UNITY_LENGTH(s_root);
    mmgr_line_put(&line, args->path + ((CLI_UNITY_LENGTH(args->path) > root) ? root + 1u : 0u));
    (void)mmgr_line_finish(&line);
}

// `text` written as the file `name` of the tree, its folder made
static void file(const char *name, const char *text)
{
    char path[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = name, .joined = path);
    if (EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = path, .out = folder))
    {
        (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder);
    }
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                .bytes = text, .size = CLI_UNITY_LENGTH(text)));
}

static void folder(const char *name)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = name, .joined = path);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path));
}

static unsigned int searched(const char *root, unsigned int max)
{
    s_found[0] = '\0';
    return EMBED_CALL(cli_python_paths, CliPythonPathsCfg, .root = root, .max = max, .each = found,
                      .context = EMBED_NULL);
}

// the published reading made older than its thirty seconds
static void reading_aged(void)
{
    const CarcerMovableEntry *const cell = cli_py_counted_cell();
    TEST_ASSERT_NOT_NULL(cell);
    CliPySearchHead head;
    TEST_ASSERT_TRUE(g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .dst = &head, .bytes = EMBED_SIZEOF(head)}));
    head.at -= CLI_PY_FRESH_FOR + 1ULL;
    TEST_ASSERT_TRUE(g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .src = &head, .bytes = EMBED_SIZEOF(head)}));
}

static const char s_lib[] =
    "import os, sys\nsys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), \"lib\"))\n";

void setUp(void)
{
    cli_unity_begun();
    s_guard = *g_platform_guard;
    s_guard.movable_buf_alloc = movable_given;
    s_guard.temporary_buf_alloc = temporary_given;
    s_movable_refused = 0u;
    s_movable_taken = 0u;
    s_temporary_refused = 0u;
    s_temporary_taken = 0u;
    s_read_refused = 0;
    // The listing of a tree's files stays for a while, as the reading of its scripts does. Thus each case has a tree of
    // its own
    static unsigned int s_case;
    char name[32];
    VerbaLinea named = {name, EMBED_SIZEOF(name), 0ULL};
    mmgr_line_put(&named, "python_paths_search_");
    mmgr_line_decimal(&named, s_case, 1u);
    (void)mmgr_line_finish(&named);
    s_case += 1u;
    cli_unity_folder(name, s_root);
    folder("lib");
    folder("tools");
}

void tearDown(void)
{
}

// ---- cli_python_paths ----

void test_the_folders_scripts_put_on_sys_path_come_most_used_first(void)
{
    file("a.py", s_lib);
    file("b.py", "import os, sys\nsys.path.append(os.path.join(os.path.dirname(os.path.abspath(__file__)), "
                 "\"tools\"))\nsys.path.append(os.path.join(os.path.dirname(os.path.abspath(__file__)), \"lib\"))\n");
    TEST_ASSERT_EQUAL_UINT(2u, searched(s_root, 8u));
    TEST_ASSERT_EQUAL_STRING("|lib|tools", s_found);
}

// a script that names `name` under its own folder
static void script_naming(const char *path, const char *name)
{
    char text[512];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    mmgr_line_put(&line, "import os, sys\nsys.path.append(os.path.join(os.path.dirname(os.path.abspath(__file__)), \"");
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, "\"))\n");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line));
    file(path, text);
}

void test_a_folder_named_twice_by_one_script_counts_once(void)
{
    file("c.py", "import os, sys\nHERE = os.path.dirname(os.path.abspath(__file__))\n"
                 "sys.path.append(os.path.join(HERE, \"lib\"))\nsys.path.append(os.path.join(HERE, \"lib\"))\n");
    script_naming("d.py", "tools");
    script_naming("e.py", "tools");
    TEST_ASSERT_EQUAL_UINT(2u, searched(s_root, 8u));
    TEST_ASSERT_EQUAL_STRING("|tools|lib", s_found);
}

void test_the_first_max_folders_go_to_the_call(void)
{
    script_naming("a.py", "tools");
    script_naming("b.py", "lib");
    TEST_ASSERT_EQUAL_UINT(1u, searched(s_root, 1u));
    TEST_ASSERT_EQUAL_STRING("|lib", s_found);
}

void test_the_search_passes_over_files_that_are_no_scripts_it_reads(void)
{
    static const char *const s_skipped[9] = {
        "venv/a.py", ".venv/a.py", "env/a.py", "web/node_modules/a.py", "x/site-packages/a.py", "__pycache__/a.py",
        ".tox/a.py", ".nox/a.py",  "notes.txt"};
    for (unsigned int at = 0u; at < 9u; at += 1u)
    {
        script_naming(s_skipped[at], "../tools");
    }
    file("py", "sys.path");
    script_naming("ok.py", "lib");
    file("plain.py", "print('no path')\n");
    file("bytes.py", "import sys\nsys.path.append('tools') # \xff\n");
    TEST_ASSERT_EQUAL_UINT(1u, searched(s_root, 8u));
    TEST_ASSERT_EQUAL_STRING("|lib", s_found);
}

void test_a_script_with_characters_past_ascii_is_read(void)
{
    file("cafe.py", "# caf\xc3\xa9\nimport os, sys\n"
                    "sys.path.append(os.path.join(os.path.dirname(os.path.abspath(__file__)), \"lib\"))\n");
    TEST_ASSERT_EQUAL_UINT(1u, searched(s_root, 8u));
}

void test_a_script_whose_bytes_cannot_be_read_is_passed_over(void)
{
    script_naming("a.py", "lib");
    s_read_refused = 1;
    TEST_ASSERT_EQUAL_UINT(0u, searched(s_root, 8u));
}

void test_a_folder_too_long_to_hold_is_not_counted(void)
{
    char text[PATH_MAX_LEN * 2u];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    mmgr_line_put(&line, "import os, sys\nsys.path.append(os.path.join(os.path.dirname(os.path.abspath(__file__)), \"");
    for (unsigned int at = 0u; at < PATH_MAX_LEN; at += 1u)
    {
        mmgr_line_ch(&line, 'x');
    }
    mmgr_line_put(&line, "\"))\n");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line));
    file("long.py", text);
    TEST_ASSERT_EQUAL_UINT(0u, searched(s_root, 8u));
}

void test_a_root_too_long_to_hold_whole_is_searched_as_given(void)
{
    char root[PATH_MAX_LEN];
    VerbaLinea line = {root, EMBED_SIZEOF(root), 0ULL};
    while (line.at < (PATH_MAX_LEN - 16u))
    {
        mmgr_line_put(&line, "far/");
    }
    mmgr_line_put(&line, "tree");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line));
    TEST_ASSERT_EQUAL_UINT(0u, searched(root, 8u));
}

// A script of a git tree whose full path passes the room of a path, which git lists and the search cannot open. The
// case makes it from the working folder, by a path from there, and removes it a folder at a time from its deepest
void test_a_script_of_a_git_tree_too_deep_to_open_is_passed_over(void)
{
    static const char *const s_init[1] = {"init"};
    static const char *const s_add[2] = {"add", "-A"};
    cli_unity_git(s_root, s_init, 1u);
    // the case's folder, as the working folder reaches it
    const char *const name = s_root + CLI_UNITY_LENGTH(s_root);
    const char *base = name;
    while ((base > s_root) && (base[-1] != '/'))
    {
        base -= 1;
    }
    // The path in the tree fits a path's room, which git's list holds. The tree's folder and it together pass that room
    const unsigned long long base_length = CLI_UNITY_LENGTH(base);
    const unsigned long long within = (PATH_MAX_LEN + 4u) - CLI_UNITY_LENGTH(s_root);
    char deep[PATH_MAX_LEN * 2u];
    VerbaLinea line = {deep, EMBED_SIZEOF(deep), 0ULL};
    mmgr_line_put(&line, base);
    while ((line.at - base_length) < within)
    {
        mmgr_line_put(&line, "/dddddddd");
    }
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
    // macOS and Windows make no path this long
    if (!EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = deep))
    {
        TEST_IGNORE_MESSAGE("the system makes no folder at a path this long");
    }
    char script[PATH_MAX_LEN * 2u];
    VerbaLinea path = {script, EMBED_SIZEOF(script), 0ULL};
    mmgr_line_put(&path, deep);
    mmgr_line_put(&path, "/x.py");
    (void)mmgr_line_finish(&path);
    PlatformFile *const written = platform_file_open(script, "wb");
    TEST_ASSERT_NOT_NULL(written);
    (void)platform_file_write_items(s_lib, 1u, CLI_UNITY_LENGTH(s_lib), written);
    (void)platform_file_close(written);
    cli_unity_git(s_root, s_add, 2u);
    const unsigned int count = searched(s_root, 8u);
    (void)platform_file_removed(script);
    unsigned long long length = CLI_UNITY_LENGTH(deep);
    const unsigned long long top = CLI_UNITY_LENGTH(base);
    while (length > top)
    {
        deep[length] = '\0';
        (void)platform_folder_removed(deep);
        while ((length > top) && (deep[length - 1u] != '/'))
        {
            length -= 1u;
        }
        length -= (length > top) ? 1u : 0u;
    }
    TEST_ASSERT_EQUAL_UINT(0u, count);
}

void test_a_script_past_the_largest_is_not_read(void)
{
    static char s_big[(1u << 20u) + 256u];
    VerbaLinea line = {s_big, EMBED_SIZEOF(s_big), 0ULL};
    mmgr_line_put(&line, s_lib);
    while (line.at <= (1u << 20u))
    {
        mmgr_line_put(&line, "# padding padding padding padding padding padding\n");
    }
    TEST_ASSERT_TRUE(mmgr_line_finish(&line));
    file("big.py", s_big);
    TEST_ASSERT_EQUAL_UINT(0u, searched(s_root, 8u));
}

void test_the_top_a_folder_outside_the_tree_and_one_not_there_are_not_counted(void)
{
    file("t.py", "import os, sys\nHERE = os.path.dirname(os.path.abspath(__file__))\nsys.path.append(HERE)\n"
                 "sys.path.append(os.path.dirname(HERE))\nsys.path.append(os.path.join(HERE, \"missing\"))\n");
    TEST_ASSERT_EQUAL_UINT(0u, searched(s_root, 8u));
}

void test_many_folders_grow_the_cells_that_count_them(void)
{
    char text[4096];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    mmgr_line_put(&line, "import os, sys\nHERE = os.path.dirname(os.path.abspath(__file__))\n");
    for (unsigned int at = 0u; at < 10u; at += 1u)
    {
        char name[16];
        VerbaLinea named = {name, EMBED_SIZEOF(name), 0ULL};
        mmgr_line_put(&named, "f");
        mmgr_line_decimal(&named, at, 1u);
        (void)mmgr_line_finish(&named);
        folder(name);
        mmgr_line_put(&line, "sys.path.append(os.path.join(HERE, \"");
        mmgr_line_put(&line, name);
        mmgr_line_put(&line, "\"))\n");
    }
    TEST_ASSERT_TRUE(mmgr_line_finish(&line));
    file("many.py", text);
    TEST_ASSERT_EQUAL_UINT(10u, searched(s_root, 16u));
    TEST_ASSERT_EQUAL_STRING("|f0|f1|f2|f3|f4|f5|f6|f7|f8|f9", s_found);
}

// ---- the reading kept ----

void test_a_reading_stays_for_thirty_seconds_of_its_tree(void)
{
    script_naming("a.py", "lib");
    TEST_ASSERT_EQUAL_UINT(1u, searched(s_root, 8u));
    // the script goes, and the reading kept still names its folder
    char script[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "a.py", .joined = script);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = script));
    TEST_ASSERT_EQUAL_UINT(1u, searched(s_root, 8u));
    TEST_ASSERT_EQUAL_STRING("|lib", s_found);
    TEST_ASSERT_EQUAL_UINT(0u, searched(s_root, 0u));
    // past thirty seconds the search reads the tree again, and finds the script gone
    reading_aged();
    TEST_ASSERT_EQUAL_UINT(0u, searched(s_root, 8u));
}

void test_another_tree_is_searched_anew(void)
{
    script_naming("a.py", "lib");
    TEST_ASSERT_EQUAL_UINT(1u, searched(s_root, 8u));
    char other[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "lib", .joined = other);
    TEST_ASSERT_EQUAL_UINT(0u, searched(other, 8u));
}

// ---- the cells refused ----

void test_no_cell_for_a_scripts_folders_counts_none(void)
{
    script_naming("a.py", "lib");
    s_movable_refused = 1u;
    TEST_ASSERT_EQUAL_UINT(0u, searched(s_root, 8u));
}

void test_no_cell_for_the_counts_counts_none(void)
{
    script_naming("a.py", "lib");
    s_movable_refused = 2u;
    TEST_ASSERT_EQUAL_UINT(0u, searched(s_root, 8u));
}

void test_no_cell_to_publish_the_reading_still_gives_it(void)
{
    script_naming("a.py", "lib");
    s_movable_refused = 3u;
    TEST_ASSERT_EQUAL_UINT(1u, searched(s_root, 8u));
    TEST_ASSERT_EQUAL_STRING("|lib", s_found);
}

void test_no_cell_for_a_scripts_reading_passes_it_over(void)
{
    script_naming("a.py", "lib");
    s_temporary_refused = 1u;
    TEST_ASSERT_EQUAL_UINT(0u, searched(s_root, 8u));
}

void test_no_cell_for_the_records_gives_none(void)
{
    script_naming("a.py", "lib");
    s_temporary_refused = 2u;
    TEST_ASSERT_EQUAL_UINT(0u, searched(s_root, 8u));
}

void test_no_cell_for_the_records_kept_gives_none(void)
{
    script_naming("a.py", "lib");
    TEST_ASSERT_EQUAL_UINT(1u, searched(s_root, 8u));
    s_temporary_refused = s_temporary_taken + 1u;
    TEST_ASSERT_EQUAL_UINT(0u, searched(s_root, 8u));
}

// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_templates.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/plugins/templates.c
//
// Its cases come from the first suite test_templates.
//
// Project templates list in order. A project from a template has its own name in each place, and a binary file copies
// unchanged. The code refuses a path that leaves its folder. A tree saves as a template whole, or not at all
#include "includes/base/pool/pool.h"
#include "ui/cli/src/editor/files.h"

// the list of the files that the save reads comes through the suite, which can change the tree in that time
static int listed_each(const FilesRootPathsCfg *args);
static const CliFilesRootPathsNs s_listed = {.each = listed_each};
#define cli_files_root_paths s_listed
#include "ui/cli/src/plugins/templates.c"
#undef cli_files_root_paths
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_home[PATH_MAX_LEN];

static char s_parent[PATH_MAX_LEN];

static char s_created[PATH_MAX_LEN];

static char s_error[1024];

// What the list does before the save reads it. It does nothing, or it gives no list at all. Else a file of it goes, or
// a folder takes the place of a copy
typedef enum
{
    LISTED_WHOLE = 0,
    LISTED_NOT,
    LISTED_GONE,
    LISTED_BLOCKED
} Listed;

static Listed s_listed_as;

// the tree that the suite saves as a template
static char s_tree[PATH_MAX_LEN];

// The files at `view` given to the save, after the change of the case. The context is the call of the save
static void listed_given(const FilesEachCfg *view)
{
    const FilesRootPathsCfg *const args = view->context;
    char path[PATH_MAX_LEN];
    if (s_listed_as == LISTED_GONE)
    {
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_tree, .relative = "gone.txt", .joined = path);
        TEST_ASSERT_TRUE(platform_file_removed(path));
    }
    if (s_listed_as == LISTED_BLOCKED)
    {
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_created, .relative = "gone.txt", .joined = path);
        TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path));
    }
    args->each(&(FilesEachCfg){.context = args->context, .files = view->files});
}

static int listed_each(const FilesRootPathsCfg *args)
{
    // the save passes its call on through the context, which the list gives back as it got it
    return (s_listed_as != LISTED_NOT) && EMBED_CALL(cli_files_root_paths.each, FilesRootPathsCfg, .root = args->root,
                                                     .each = listed_given, .context = (void *)(embed_word)args);
}

// the tree of two files saved as the template `name`: whether it was
static int saved(const char *name)
{
    static const char *const s_names[2] = {"gone.txt", "stays.txt"};
    char path[PATH_MAX_LEN];
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_tree, .relative = s_names[at], .joined = path);
        TEST_ASSERT_TRUE(platform_file_written(path, "x\n", 2ULL));
    }
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    return EMBED_CALL(cli_templates_name.save, CliTemplatesNameCfg, .name = name, .root = s_tree, .made = s_created,
                      .err_msg = &err_msg);
}

// whether the template that the last save made has the file `name`
static int saved_has(const char *name)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_created, .relative = name, .joined = path);
    return EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path);
}

// a project created from `template_name` as `name`: whether it was
static int created(const char *template_name, const char *name)
{
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    return EMBED_CALL(cli_templates_template_name.create, CliTemplatesTemplateNameCfg, .template_name = template_name,
                      .parent = s_parent, .name = name, .made = s_created, .err_msg = &err_msg);
}

void setUp(void)
{
    cli_unity_begun();
    s_listed_as = LISTED_WHOLE;
    cli_unity_folder("templates_tree", s_tree);
    char path[PATH_MAX_LEN];
    cli_unity_folder("templates_home", s_home);
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = s_home));
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_home, .relative = "templates/script/{{name}}",
               .joined = path);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path));
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_home, .relative = "templates/script/{{name}}/main.py",
               .joined = path);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                .bytes = "\"\"\"{{name}}.\"\"\"\n{{name}}()\n", .size = 27ULL));
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_home, .relative = "templates/script/logo.bin",
               .joined = path);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                .bytes = "\xff\xfe\x00", .size = 3ULL));
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_home, .relative = "templates/app", .joined = path);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path));
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_home, .relative = "work", .joined = s_parent);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = s_parent));
}

void tearDown(void)
{
}

void test_a_project_has_its_name_substituted_everywhere(void)
{
    TEST_ASSERT_TRUE(created("script", "counter"));
    char path[PATH_MAX_LEN];
    char text[64];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_created, .relative = "counter/main.py", .joined = path);
    const unsigned long long size = qry_member_file_read(path, (unsigned char *)text, EMBED_SIZEOF(text));
    TEST_ASSERT_NOT_EQUAL(QRY_MEMBER_UNREAD, size);
    CLI_TEST_ASSERT_TEXT("\"\"\"counter.\"\"\"\ncounter()\n", text, size);
}

void test_a_binary_file_copies_unchanged(void)
{
    TEST_ASSERT_TRUE(created("script", "counter"));
    char path[PATH_MAX_LEN];
    char text[64];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_created, .relative = "logo.bin", .joined = path);
    TEST_ASSERT_EQUAL_UINT64(3ULL, qry_member_file_read(path, (unsigned char *)text, EMBED_SIZEOF(text)));
    TEST_ASSERT_EQUAL_MEMORY("\xff\xfe\x00", text, 3u);
}

void test_an_existing_folder_is_not_overwritten(void)
{
    TEST_ASSERT_TRUE(created("script", "counter"));
    TEST_ASSERT_FALSE(created("script", "counter"));
}

void test_a_template_name_that_escapes_its_folder_is_refused(void)
{
    TEST_ASSERT_FALSE(created("../x", "y"));
}

void test_a_project_name_that_escapes_its_folder_is_refused(void)
{
    TEST_ASSERT_FALSE(created("script", "a/b"));
}

void test_a_project_that_cannot_copy_leaves_no_folder(void)
{
    // the name of the project goes eight times into the name of a file, which is then longer than a path
    char name[151];
    char path[PATH_MAX_LEN];
    memor.set(&(MemoriaCfg){.dst = name, .val = 'n', .bytes = EMBED_SIZEOF(name) - 1u});
    name[EMBED_SIZEOF(name) - 1u] = '\0';
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_home,
               .relative = "templates/app/{{name}}{{name}}{{name}}{{name}}{{name}}{{name}}{{name}}{{name}}",
               .joined = path);
    TEST_ASSERT_TRUE(platform_file_written(path, "x\n", 2ULL));
    TEST_ASSERT_FALSE(created("app", name));
    TEST_ASSERT_FALSE(EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = s_created));
    // a name that fits makes the project
    TEST_ASSERT_TRUE_MESSAGE(created("app", "n"), s_error);
}

void test_a_tree_saved_as_a_template_has_its_files_there(void)
{
    TEST_ASSERT_TRUE_MESSAGE(saved("tree"), s_error);
    TEST_ASSERT_TRUE(saved_has("gone.txt"));
    TEST_ASSERT_TRUE(saved_has("stays.txt"));
    TEST_ASSERT_FALSE(saved("tree"));
}

void test_a_file_gone_after_the_list_is_not_in_the_template(void)
{
    s_listed_as = LISTED_GONE;
    TEST_ASSERT_TRUE_MESSAGE(saved("tree"), s_error);
    TEST_ASSERT_FALSE(saved_has("gone.txt"));
    TEST_ASSERT_TRUE(saved_has("stays.txt"));
}

void test_a_save_that_cannot_copy_leaves_no_template(void)
{
    s_listed_as = LISTED_BLOCKED;
    TEST_ASSERT_FALSE(saved("tree"));
    TEST_ASSERT_FALSE(EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = s_created));
    s_listed_as = LISTED_WHOLE;
    TEST_ASSERT_TRUE_MESSAGE(saved("tree"), s_error);
}

void test_a_save_with_no_list_of_the_tree_is_refused(void)
{
    s_listed_as = LISTED_NOT;
    TEST_ASSERT_FALSE(saved("tree"));
    TEST_ASSERT_FALSE(EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = s_created));
}

void test_every_allocation_is_released(void)
{
    (void)created("script", "counter");
    (void)created("script", "counter");
    (void)created("../x", "y");
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_templates_owner));
}

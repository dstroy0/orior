// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_root.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// deps/base/includes/program/machine/root.c
//
// Its cases come from the first suite test_root.
//
// test_root.c: mounts: a folder and a file mounted beside the tree are reached by name, and a path may not leave a
// mount
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_tree[PATH_MAX_LEN];

static char s_folder[NAME_MAX_LEN];

static char s_file[NAME_MAX_LEN];

static char s_other[PATH_MAX_LEN];

static char s_error[1024];

// the file at `path` holds exactly `required`
static void assert_reads(const char *required, const char *path)
{
    char text[256];
    const unsigned long long size = qry_member_file_read(path, (unsigned char *)text, EMBED_SIZEOF(text));
    TEST_ASSERT_NOT_EQUAL(QRY_MEMBER_UNREAD, size);
    CLI_TEST_ASSERT_TEXT(required, text, size);
}

// `@<mount><rest>` into `relative`
static void mounted_path(char *relative, const char *mount, const char *rest)
{
    VerbaLinea named = {relative, PATH_MAX_LEN, 0ULL};
    mmgr_line_ch(&named, '@');
    mmgr_line_put(&named, mount);
    mmgr_line_put(&named, rest);
    (void)mmgr_line_finish(&named);
}

// `relative` resolved under the tree into `full`: whether it is allowed
static int resolved(const char *relative, char *full)
{
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    return EMBED_CALL(root_internal.inside, JupyterRootCtx, .root = s_tree, .relative = relative, .joined = full,
                      .err_msg = &err_msg);
}

void setUp(void)
{
    cli_unity_begun();
    char base[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    char lone[PATH_MAX_LEN];
    cli_unity_folder("mounts", base);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = base, .relative = "tree", .joined = s_tree);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = base, .relative = "other", .joined = s_other);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_other, .relative = "sub", .joined = path);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path));
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = s_tree));
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_other, .relative = "sub/a.txt", .joined = path);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                .bytes = "a", .size = 1ULL));
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = base, .relative = "lone.txt", .joined = lone);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = lone,
                                .bytes = "lone", .size = 4ULL));
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(path_err_msg_name_internal.mount, PathErrMsgNameCtx, .path = s_other,
                                .name_out = s_folder, .err_msg = &err_msg));
    TEST_ASSERT_TRUE(EMBED_CALL(path_err_msg_name_internal.mount, PathErrMsgNameCtx, .path = lone, .name_out = s_file,
                                .err_msg = &err_msg));
}

void tearDown(void)
{
    EMBED_CALL(err_msg_name_internal.unmount, ErrMsgNameCtx, .name = s_folder);
    EMBED_CALL(err_msg_name_internal.unmount, ErrMsgNameCtx, .name = s_file);
}

void test_mounting_a_folder_again_saves_its_name(void)
{
    char again[NAME_MAX_LEN];
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(path_err_msg_name_internal.mount, PathErrMsgNameCtx, .path = s_other, .name_out = again,
                                .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_STRING(s_folder, again);
}

void test_a_file_in_a_mounted_folder_is_reached_by_its_name(void)
{
    char relative[PATH_MAX_LEN];
    char reached[PATH_MAX_LEN];
    mounted_path(relative, s_folder, "/sub/a.txt");
    TEST_ASSERT_TRUE(resolved(relative, reached));
    assert_reads("a", reached);
}

void test_a_mounted_file_is_reached_by_its_name_alone(void)
{
    char relative[PATH_MAX_LEN];
    char reached[PATH_MAX_LEN];
    mounted_path(relative, s_file, "");
    TEST_ASSERT_TRUE(resolved(relative, reached));
    assert_reads("lone", reached);
}

void test_a_mounted_path_written_relative_to_the_tree_names_the_mount(void)
{
    char relative[PATH_MAX_LEN];
    char reached[PATH_MAX_LEN];
    char back[PATH_MAX_LEN];
    mounted_path(relative, s_folder, "/sub/a.txt");
    TEST_ASSERT_TRUE(resolved(relative, reached));
    EMBED_CALL(path_root_internal.relative, PathRootCtx, .root = s_tree, .path = reached, .relative_out = back);
    TEST_ASSERT_EQUAL_STRING(relative, back);
}

void test_a_path_of_the_tree_is_written_from_its_top(void)
{
    char path[PATH_MAX_LEN];
    char back[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_tree, .relative = "x/y.rs", .joined = path);
    EMBED_CALL(path_root_internal.relative, PathRootCtx, .root = s_tree, .path = path, .relative_out = back);
    TEST_ASSERT_EQUAL_STRING("x/y.rs", back);
}

void test_a_path_under_no_tree_is_empty_and_a_whole_one_stays(void)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = EMBED_NULL, .relative = "x/y.rs", .joined = path);
    TEST_ASSERT_EQUAL_STRING("", path);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = EMBED_NULL, .relative = "/x/y.rs", .joined = path);
    TEST_ASSERT_EQUAL_STRING("/x/y.rs", path);
}

void test_a_path_climbing_out_of_a_mount_is_refused(void)
{
    char relative[PATH_MAX_LEN];
    char reached[PATH_MAX_LEN];
    mounted_path(relative, s_folder, "/../escape");
    TEST_ASSERT_FALSE(resolved(relative, reached));
}

void test_a_mount_that_does_not_exist_is_refused(void)
{
    char reached[PATH_MAX_LEN];
    TEST_ASSERT_FALSE(resolved("@nothing/a", reached));
}

void test_mounts_past_the_cells_first_size_are_each_reached(void)
{
    static char s_names[6][NAME_MAX_LEN];
    char base[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    char relative[PATH_MAX_LEN];
    char reached[PATH_MAX_LEN];
    char name[NAME_MAX_LEN];
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    cli_unity_folder("mounts", base);
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        VerbaLinea line = {name, EMBED_SIZEOF(name), 0ULL};
        mmgr_line_put(&line, "many");
        mmgr_line_decimal(&line, at, 1u);
        (void)mmgr_line_finish(&line);
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = base, .relative = name, .joined = folder);
        TEST_ASSERT_TRUE(
            EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder));
        TEST_ASSERT_TRUE(EMBED_CALL(path_err_msg_name_internal.mount, PathErrMsgNameCtx, .path = folder,
                                    .name_out = s_names[at], .err_msg = &err_msg));
    }
    // the mounts set up before and the six here outgrow the cell's first four records
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        mounted_path(relative, s_names[at], "");
        TEST_ASSERT_TRUE(resolved(relative, reached));
        EMBED_CALL(err_msg_name_internal.unmount, ErrMsgNameCtx, .name = s_names[at]);
    }
    mounted_path(relative, s_folder, "/sub/a.txt");
    TEST_ASSERT_TRUE(resolved(relative, reached));
}

void test_an_unmounted_name_is_no_longer_reached(void)
{
    char relative[PATH_MAX_LEN];
    char reached[PATH_MAX_LEN];
    mounted_path(relative, s_folder, "/sub/a.txt");
    EMBED_CALL(err_msg_name_internal.unmount, ErrMsgNameCtx, .name = s_folder);
    TEST_ASSERT_FALSE(resolved(relative, reached));
}

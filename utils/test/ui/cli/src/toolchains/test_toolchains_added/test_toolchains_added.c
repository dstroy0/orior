// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_toolchains_added.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/develop/toolchains/toolchains_added.c
//
// Its cases come from the first suite test_toolchains.
//
// test_toolchains.c: a login shell's PATH is read; the jobs need git, bash and python; a tree uses only the tools its
// files call for; what each search found is stored for the next, and a changed PATH searches again; the manifest reads
// and each id is one tool; the reader adds and removes toolchains and groups; a star matches any run and versions sort
// as numbers; a folder on the PATH is not added twice; a tool in a chosen folder is found there first; and the PATH a
// step runs with begins with the folders put ahead of it
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/develop/toolchains/toolchains_internal.h"
#include "includes/program/command_line/command_line_base.h"
#include "includes/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_out[1u << 18u];

static int s_home_set;

static int s_reader_run_result;

static int s_zig_added;

static char s_zig_id[NAME_MAX_LEN];

static int s_zig_added_again;

static char s_zig_again_error[1024];

static int s_named_git_added;

static int s_empty_group_added;

static char s_groups_stored[1024];

static char s_groups_every[1024];

static unsigned long long s_groups_every_size;

static int s_used_group_removed;

static int s_git_removed;

static char s_git_removed_error[1024];

static int s_zig_removed;

static int s_empty_group_removed;

static char s_groups_after[1024];

// the reader's toolchain added: 1, its id into `id`, or 0 with why into `why`, which is sized for `capacity`
static int toolchain_added(const char *tool, char *id, char *why, unsigned long long capacity)
{
    unsigned int root = JSON_NONE;
    const Json *const json = cli_unity_parsed(tool, CLI_UNITY_LENGTH(tool), &root);
    VerbaLinea err_msg = {why, capacity, 0ULL};
    const int added = EMBED_CALL(toolchains_err_msg.add, ToolchainsErrMsgCfg, .supplied = json, .tool = root,
                                 .id_out = id, .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    return added;
}

// the groups of the reader's file, joined by `|`, into `out`, which is sized for `capacity`
static void reader_groups_read(char *out, unsigned long long capacity)
{
    Json json;
    char path[PATH_MAX_LEN];
    VerbaLinea line = {out, capacity, 0ULL};
    (void)EMBED_CALL(toolchains_internal.file, ToolchainsToolchainsCtx, .name = "user_toolchains.json", .path = path);
    const unsigned int read = EMBED_CALL(toolchains_json_internal.file_read, ToolchainsJsonCtx, .json = &json,
                                         .path_read = path, .nodes_more = 0u, .text_more = 0ULL);
    const unsigned int groups = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                           .object = read, .name = "groups");
    for (unsigned int item = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json,
                                        .node = groups, .type = CFG_JSON_ARRAY)
                                 ? json.node[groups].first
                                 : JSON_NONE;
         item != JSON_NONE; item = json.node[item].next)
    {
        const char *const group = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                             .json_read = &json, .node = item, .length_pointer = EMBED_NULL);
        mmgr_line_put(&line, (line.at > 0ULL) ? "|" : "");
        mmgr_line_put(&line, (group != EMBED_NULL) ? group : "");
    }
    (void)mmgr_line_finish(&line);
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
}

// a group written after the others, joined by `|`
static void group_recorded(const EachGroupCfg *args)
{
    VerbaLinea *const out = args->context;
    mmgr_line_put(out, (out->at > 0ULL) ? "|" : "");
    mmgr_line_put(out, args->group);
}

// a reader's toolchains and groups added and removed, what each answered recorded, once for the process
static void reader_run_result(void)
{
    static const char s_zig[] =
        "{\"id\":\"\",\"name\":\"Zig 0.13\",\"group\":\"Systems\",\"for\":\"\",\"programs\":[\"zig\"]}";
    static const char s_git[] =
        "{\"id\":\"\",\"name\":\"Git\",\"group\":\"Systems\",\"for\":\"\",\"programs\":[\"zig\"]}";
    char id[NAME_MAX_LEN];
    char why[1024];
    if (s_reader_run_result)
    {
        return;
    }
    s_reader_run_result = 1;
    s_zig_added = toolchain_added(s_zig, s_zig_id, why, EMBED_SIZEOF(why));
    s_zig_added_again = toolchain_added(s_zig, id, s_zig_again_error, EMBED_SIZEOF(s_zig_again_error));
    s_named_git_added = toolchain_added(s_git, id, why, EMBED_SIZEOF(why));
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    s_empty_group_added = EMBED_CALL(toolchains_err_msg_name.add_group, ToolchainsErrMsgNameCfg,
                                     .name = "Proof assistants", .err_msg = &err_msg);
    reader_groups_read(s_groups_stored, EMBED_SIZEOF(s_groups_stored));
    VerbaLinea every = {s_groups_every, EMBED_SIZEOF(s_groups_every), 0ULL};
    EMBED_CALL(toolchains_each.groups, ToolchainsEachCfg, .each = group_recorded, .context = &every);
    s_groups_every_size = mmgr_line_finish(&every);
    err_msg.at = 0ULL;
    s_used_group_removed = EMBED_CALL(toolchains_err_msg_name.remove_group, ToolchainsErrMsgNameCfg, .name = "Systems",
                                      .err_msg = &err_msg);
    VerbaLinea git_error = {s_git_removed_error, EMBED_SIZEOF(s_git_removed_error), 0ULL};
    s_git_removed = EMBED_CALL(toolchains_id_err_msg.remove, ToolchainsIdErrMsgCfg, .id = "git", .err_msg = &git_error);
    (void)mmgr_line_finish(&git_error);
    err_msg.at = 0ULL;
    s_zig_removed =
        EMBED_CALL(toolchains_id_err_msg.remove, ToolchainsIdErrMsgCfg, .id = "zig-0-13", .err_msg = &err_msg);
    err_msg.at = 0ULL;
    s_empty_group_removed = EMBED_CALL(toolchains_err_msg_name.remove_group, ToolchainsErrMsgNameCfg, .name = "Systems",
                                       .err_msg = &err_msg);
    reader_groups_read(s_groups_after, EMBED_SIZEOF(s_groups_after));
}

void setUp(void)
{
    char home[PATH_MAX_LEN];
    cli_unity_begun();
    if (!s_home_set)
    {
        s_home_set = 1;
        cli_unity_folder("toolchains_home", home);
        (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = home);
    }
}

void tearDown(void)
{
}

void test_a_check_stores_what_each_search_found_in_oriors_folder(void)
{
    char found_file[PATH_MAX_LEN];
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    EMBED_CALL(toolchains_versions.check, ToolchainsVersionsCfg, .versions = 0, .seen = EMBED_NULL,
               .context_read = EMBED_NULL, .out = &out);
    TEST_ASSERT_TRUE(EMBED_CALL(toolchains_internal.file, ToolchainsToolchainsCtx, .name = "toolchains_found.json",
                                .path = found_file));
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = found_file));
}

void test_a_toolchain_is_added_its_id_created_from_its_name(void)
{
    reader_run_result();
    TEST_ASSERT_TRUE(s_zig_added);
    TEST_ASSERT_EQUAL_STRING("zig-0-13", s_zig_id);
}

void test_a_toolchain_is_not_added_twice(void)
{
    reader_run_result();
    TEST_ASSERT_FALSE(s_zig_added_again);
    CLI_TEST_ASSERT_CONTAINS("already", s_zig_again_error);
}

void test_an_id_impero_has_is_refused(void)
{
    reader_run_result();
    TEST_ASSERT_FALSE(s_named_git_added);
}

void test_an_empty_group_is_added_and_the_readers_groups_are_stored(void)
{
    reader_run_result();
    TEST_ASSERT_TRUE(s_empty_group_added);
    TEST_ASSERT_EQUAL_STRING("Systems|Proof assistants", s_groups_stored);
}

void test_the_readers_groups_come_after_oriors_own(void)
{
    static const char s_last[] = "|Systems|Proof assistants";
    reader_run_result();
    TEST_ASSERT_GREATER_OR_EQUAL_UINT64(EMBED_SIZEOF(s_last) - 1u, s_groups_every_size);
    TEST_ASSERT_EQUAL_STRING(s_last, s_groups_every + s_groups_every_size - (EMBED_SIZEOF(s_last) - 1u));
}

void test_a_group_containing_a_tool_stays(void)
{
    reader_run_result();
    TEST_ASSERT_FALSE(s_used_group_removed);
}

void test_a_toolchain_impero_has_is_not_removed(void)
{
    reader_run_result();
    TEST_ASSERT_FALSE(s_git_removed);
    CLI_TEST_ASSERT_CONTAINS("comes with orior", s_git_removed_error);
}

void test_a_readers_toolchain_and_its_empty_group_are_removed_and_the_other_group_stays(void)
{
    reader_run_result();
    TEST_ASSERT_TRUE(s_zig_removed);
    TEST_ASSERT_TRUE(s_empty_group_removed);
    TEST_ASSERT_EQUAL_STRING("Proof assistants", s_groups_after);
}

void test_a_group_of_the_readers_file_past_a_names_room_goes_unlisted(void)
{
    // the reader's file as the case writes it, its own put back after
    char path[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    TEST_ASSERT_TRUE(
        EMBED_CALL(toolchains_internal.file, ToolchainsToolchainsCtx, .name = "user_toolchains.json", .path = path));
    TEST_ASSERT_TRUE(EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = path, .out = folder));
    unsigned long long kept_size = 0ULL;
    unsigned char *const kept = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path,
                                           .size_pointer = &kept_size, .owner = g_toolchains_owner);
    static char s_file[NAME_MAX_LEN * 4u];
    VerbaLinea text = {s_file, EMBED_SIZEOF(s_file), 0ULL};
    mmgr_line_put(&text, "{\"toolchains\":[],\"groups\":[\"");
    for (unsigned int at = 0u; at < NAME_MAX_LEN; at += 1u)
    {
        mmgr_line_ch(&text, 'g');
    }
    mmgr_line_put(&text, "\",\"Fits\"]}");
    (void)mmgr_line_finish(&text);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder));
    cli_unity_file(folder, "user_toolchains.json", s_file);
    static char s_listed[1u << 14u];
    VerbaLinea listed = {s_listed, EMBED_SIZEOF(s_listed), 0ULL};
    EMBED_CALL(toolchains_each.groups, ToolchainsEachCfg, .each = group_recorded, .context = &listed);
    (void)mmgr_line_finish(&listed);
    if (kept != EMBED_NULL)
    {
        TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                    .bytes = kept, .size = kept_size));
        g_platform_guard->buf_release(kept, g_toolchains_owner);
    }
    CLI_TEST_ASSERT_CONTAINS("Fits", s_listed);
    CLI_TEST_ASSERT_NOT_CONTAINS("ggggg", s_listed);
}

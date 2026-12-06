// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_envs_resolve.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/toolchains/envs_resolve.c
//
// The manifest of the tools is the case's, where it gives one. Each other part is the tree's own
#include "ui/cli/src/command_line/pool.h"
#include "ui/cli/src/messages/messages.h"
#include "ui/cli/src/text/json_tree.h"
#include "ui/cli/src/text/text.h"
#include "ui/cli/src/toolchains/envs.h"
#include "ui/cli/src/toolchains/toolchains_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// the manifest of the case, NULL for the tree's own
static const char *s_manifest;

static unsigned int manifest_given(const CliToolchainsJsonNodesMoreCfg *args)
{
    if (s_manifest == NULL)
    {
        return cli_toolchains_json_nodes_more.manifest(args);
    }
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = args->json_out,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    return EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg, .json = args->json_out,
                      .text = s_manifest, .size = CLI_UNITY_LENGTH(s_manifest), .nodes_more = args->nodes_more,
                      .text_more = args->text_more, .err_msg = &err_msg, .owner = g_cli_toolchains_owner);
}

static const CliToolchainsJsonNodesMoreNs s_test_manifest = {.manifest = manifest_given};

// the source compiled here, with the case's manifest
#define cli_toolchains_json_nodes_more s_test_manifest
#include "ui/cli/src/toolchains/envs_resolve.c"
#undef cli_toolchains_json_nodes_more

// ---- the fixture ----

static char s_root[CLI_PATH_MAX_LEN];
static CliTreeEnvironment s_environment;
static char s_error[CLI_NAME_MAX_LEN * 4u];

void setUp(void)
{
    cli_unity_begun();
    s_manifest = NULL;
    cli_unity_folder("envs_resolve", s_root);
    memor.set(&(MemoriaCfg){.dst = &s_environment, .val = 0, .bytes = sizeof(s_environment)});
}

void tearDown(void)
{
}

// the environment of `type` resolved at the tree: what it returns, why into s_error
static int resolved(const char *type)
{
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    const int done = cli_envs_resolve(&(CliEnvsRootCfg){
        .root = s_root, .type = type, .place = "", .environment = &s_environment, .err_msg = &err_msg});
    (void)mmgr_line_finish(&err_msg);
    return done;
}

// ---- the cases ----

void test_a_tool_not_found_says_so_by_its_name_cut_to_its_room(void)
{
    static char s_json[CLI_NAME_MAX_LEN * 3u];
    VerbaLinea json = {s_json, sizeof(s_json), 0ULL};
    mmgr_line_put(&json, "[{\"id\":\"pipenv\",\"programs\":[\"orior-no-such-pipenv\"],\"name\":\"");
    for (unsigned int at = 0u; at < CLI_NAME_MAX_LEN + 10u; at += 1u)
    {
        mmgr_line_ch(&json, 'N');
    }
    mmgr_line_put(&json, "\"}]");
    (void)mmgr_line_finish(&json);
    s_manifest = s_json;
    TEST_ASSERT_FALSE(resolved("pipenv"));
    // the name, CLI_NAME_MAX_LEN - 1 of its bytes, and then the rest of the message
    TEST_ASSERT_EQUAL_CHAR('N', s_error[CLI_NAME_MAX_LEN - 2u]);
    TEST_ASSERT_EQUAL_CHAR(':', s_error[CLI_NAME_MAX_LEN - 1u]);
    CLI_TEST_ASSERT_CONTAINS(": not found.", s_error);
}

void test_a_place_past_the_room_of_a_path_is_refused(void)
{
    static char s_place[CLI_PATH_MAX_LEN + 1u];
    for (unsigned int at = 0u; at < CLI_PATH_MAX_LEN; at += 1u)
    {
        s_place[at] = 'p';
    }
    s_place[CLI_PATH_MAX_LEN] = '\0';
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    TEST_ASSERT_FALSE(cli_envs_resolve(&(CliEnvsRootCfg){
        .root = s_root, .type = "pipenv", .place = s_place, .environment = &s_environment, .err_msg = &err_msg}));
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_EQUAL_CHAR('p', s_error[0]);
    TEST_ASSERT_EQUAL_CHAR('\0', s_environment.place[0]);
}

void test_a_tool_with_no_name_says_so_by_its_id(void)
{
    s_manifest = "[{\"id\":\"pipenv\",\"programs\":[\"orior-no-such-pipenv\"]}]";
    TEST_ASSERT_FALSE(resolved("pipenv"));
    CLI_TEST_ASSERT_CONTAINS("pipenv: not found.", s_error);
}

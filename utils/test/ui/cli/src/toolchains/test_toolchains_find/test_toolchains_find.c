// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_toolchains_find.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/toolchains/toolchains_find.c
//
// Its cases come from the first suite test_toolchains.
//
// test_toolchains.c: a login shell's PATH is read; the jobs need git, bash and python; a tree uses only the tools its
// files call for; what each search found is stored for the next, and a changed PATH searches again; the manifest reads
// and each id is one tool; the reader adds and removes toolchains and groups; a star matches any run and versions sort
// as numbers; a folder on the PATH is not added twice; a tool in a chosen folder is found there first; and the PATH a
// step runs with begins with the folders put ahead of it
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/cli_internal.h"
#include "ui/cli/src/text/text.h"
#include "ui/cli/src/toolchains/toolchains_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_out[1u << 18u];

static int s_home_set;

// whether a tree of Python files alone contains a file of the name or the ending `type`
static int python_tree_contains(const CliEachTypeCfg *args)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = args->type, .other = ".py", .cap = CLI_POOL_BYTES});
}

// whether the check reported tool `id` of its array `tools` is used
static int tool_used(const CliJson *json, unsigned int tools, const char *id)
{
    for (unsigned int tool = json->node[tools].first; tool != CLI_JSON_NONE; tool = json->node[tool].next)
    {
        const char *const named =
            EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = json,
                       .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                          .object = tool, .name = "id"),
                       .length_pointer = NULL);
        if ((named != NULL) && cellul.eq(&(CatenaFinitaCfg){.src = named, .other = id, .cap = CLI_POOL_BYTES}))
        {
            return EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json,
                              .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                 .json_read = json, .object = tool, .name = "used"),
                              .type = CFG_JSON_TRUE);
        }
    }
    return 0;
}

void setUp(void)
{
    char home[CLI_PATH_MAX_LEN];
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

void test_a_tree_of_python_files_uses_pythons_tools_and_the_tools_the_jobs_need(void)
{
    unsigned int tools = CLI_JSON_NONE;
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    EMBED_CALL(cli_toolchains_versions.check, CliToolchainsVersionsCfg, .versions = 0, .seen = python_tree_contains,
               .context_read = NULL, .out = &out);
    const CliJson *const json = cli_unity_parsed(s_out, out.at, &tools);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json,
                                .node = tools, .type = CFG_JSON_ARRAY));
    TEST_ASSERT_TRUE(tool_used(json, tools, "black"));
    TEST_ASSERT_TRUE(tool_used(json, tools, "ruff"));
    TEST_ASSERT_TRUE(tool_used(json, tools, "git"));
}

void test_a_tree_uses_no_tool_whose_files_it_does_not_contain(void)
{
    unsigned int tools = CLI_JSON_NONE;
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    EMBED_CALL(cli_toolchains_versions.check, CliToolchainsVersionsCfg, .versions = 0, .seen = python_tree_contains,
               .context_read = NULL, .out = &out);
    const CliJson *const json = cli_unity_parsed(s_out, out.at, &tools);
    TEST_ASSERT_FALSE(tool_used(json, tools, "lean"));
    TEST_ASSERT_FALSE(tool_used(json, tools, "rust"));
    TEST_ASSERT_FALSE(tool_used(json, tools, "docker"));
}

void test_with_no_tree_open_only_the_tools_the_jobs_need_are_used(void)
{
    unsigned int tools = CLI_JSON_NONE;
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    EMBED_CALL(cli_toolchains_versions.check, CliToolchainsVersionsCfg, .versions = 0, .seen = NULL,
               .context_read = NULL, .out = &out);
    const CliJson *const json = cli_unity_parsed(s_out, out.at, &tools);
    TEST_ASSERT_FALSE(tool_used(json, tools, "black"));
    TEST_ASSERT_TRUE(tool_used(json, tools, "python"));
}

void test_a_changed_path_searches_again(void)
{
    static const char s_other[1][CLI_PATH_MAX_LEN] = {"/a/folder/put/on/the/path"};
    CliFound found;
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    EMBED_CALL(cli_toolchains_versions.check, CliToolchainsVersionsCfg, .versions = 0, .seen = NULL,
               .context_read = NULL, .out = &out);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_toolchains_id_internal.found_cache, CliToolchainsIdCtx, .id = "git",
                                 .path_callback = s_other, .count = 1u, .found = &found));
}

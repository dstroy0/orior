// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_plugins_text.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/plugins/plugins_text.c
//
// Its cases come from the first suite test_plugins.
//
// test_plugins.c: every bundled plugin reads and names itself, a file opens by its name, its path or its extension, a
// name becomes an id, a plugin from nothing contains what was requested, a plugin from another has its grammar,
// creating writes once and replaces only when requested, a grammar is made whole from the tree's tables, and a plugin
// serves each folder containing its table
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/editor/highlight.h"
#include "ui/cli/src/plugins/plugin_catalog.h"
#include "ui/cli/src/plugins/plugins.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static CliJsonNode s_node[1u << 16u];

static char s_text[1u << 20u];

static CfgJsonToken s_token[1u << 16u];

static CliJson s_json;

static char s_error[256];

static char s_dir[CLI_PATH_MAX_LEN];

static char s_folder[CLI_PATH_MAX_LEN];

// `size` bytes of JSON read into the tree, begun again: its root
static unsigned int tree_read(const char *text, unsigned long long size)
{
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &s_json,
               .node_json_node_pointer = s_node, .nodes_max = sizeof(s_node) / sizeof(s_node[0]), .text_out = s_text,
               .text_max = sizeof(s_text));
    return EMBED_CALL(cli_json_tree_text_size_tokens.json_read, CliJsonTreeTextSizeTokensCfg, .json = &s_json,
                      .text = text, .size = size, .tokens = s_token, .tokens_max = sizeof(s_token) / sizeof(s_token[0]),
                      .err_msg = &err_msg);
}

// the toy language's answers read into the tree: their node
static unsigned int toy_answers(void)
{
    static const char s_spec[] = "{\"name\": \"Toy Lang\", \"extensions\": [\".toy\"], \"lineComment\": \"--\", "
                                 "\"blockComment\": [\"{-\", \"-}\"], \"keywords\": [\"let\", \"in\", \"let\"], "
                                 "\"types\": [\"Int\"], \"constants\": [\"true\"]}";
    return tree_read(s_spec, sizeof(s_spec) - 1u);
}

// a folder of the folder counted
static void folder_counted(const CliEachNameIsFolderCfg *args)
{
    unsigned int *const count = args->context;
    *count += args->is_folder ? 1u : 0u;
}

// a toy plugin created in a fresh folder, its folder in s_folder
static void toy_created(void)
{
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    cli_unity_folder("plugins", s_dir);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_plugins_err_msg.create_in, CliPluginsErrMsgCfg, .dir = s_dir, .json = &s_json,
                                .spec = toy_answers(), .replace = 0, .folder = s_folder, .err_msg = &err_msg));
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_plugin_created_has_its_manifest(void)
{
    char path[CLI_PATH_MAX_LEN];
    toy_created();
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_folder, .relative = "plugin.json", .joined = path);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path));
}

void test_a_plugin_created_has_a_sample_in_its_language(void)
{
    // the buffer for the sample file of a plugin with one language: a few hundred bytes and the null terminator
    static char s_sample[1u << 16u];
    char path[CLI_PATH_MAX_LEN];
    toy_created();
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_folder, .relative = "sample.toy", .joined = path);
    const unsigned long long size = qry_member_file_read(path, (unsigned char *)s_sample, sizeof(s_sample) - 1u);
    s_sample[(size == QRY_MEMBER_UNREAD) ? 0u : size] = '\0';
    TEST_ASSERT_TRUE(cellul.starts(&(CatenaFinitaCfg){.src = s_sample, .other = "-- Toy Lang", .cap = CLI_POOL_BYTES}));
}

void test_a_plugin_is_not_overwritten_unless_requested_and_stays_one_plugin(void)
{
    unsigned int count = 0u;
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    toy_created();
    TEST_ASSERT_FALSE(EMBED_CALL(cli_plugins_err_msg.create_in, CliPluginsErrMsgCfg, .dir = s_dir, .json = &s_json,
                                 .spec = toy_answers(), .replace = 0, .folder = s_folder, .err_msg = &err_msg));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_plugins_err_msg.create_in, CliPluginsErrMsgCfg, .dir = s_dir, .json = &s_json,
                                .spec = toy_answers(), .replace = 1, .folder = s_folder, .err_msg = &err_msg));
    (void)EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = s_dir,
                     .each = folder_counted, .context_bytess = &count);
    TEST_ASSERT_EQUAL_UINT(1u, count);
}

void test_a_plugin_starts_from_another_larger_than_the_answers_own_tree(void)
{
    // the answers parse into a JSON tree sized to fit them. The base plugin in `from` needs many times that capacity
    static const char s_from[] = "{\"name\": \"Snake\", \"extensions\": [\"snk\"], \"from\": \"python\"}";
    CliJson tight = {0};
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    cli_unity_folder("plugins_from", s_dir);
    const unsigned int answers = EMBED_CALL(
        cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg, .json = &tight, .text = s_from,
        .size = sizeof(s_from) - 1u, .nodes_more = 0u, .text_more = 0ULL, .err_msg = &err_msg, .owner = g_checks_owner);
    err_msg.at = 0ULL;
    const int created = EMBED_CALL(cli_plugins_err_msg.create_in, CliPluginsErrMsgCfg, .dir = s_dir, .json = &tight,
                                   .spec = answers, .replace = 0, .folder = s_folder, .err_msg = &err_msg);
    g_platform_guard->buf_release(tight.node, mmgr_owner_of_buf(platform_pool_series(), tight.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&tight),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    TEST_ASSERT_TRUE(created);
}

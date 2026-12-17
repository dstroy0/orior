// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_plugins_tables.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/plugins/plugins_tables.c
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

static char s_out[1u << 18u];

static char s_error[256];

static int s_folders_run_result;

static char s_folders_alpha[CLI_NAME_MAX_LEN];

static char s_folders_beta[CLI_NAME_MAX_LEN];

static char s_folders_gamma[CLI_NAME_MAX_LEN];

static char s_folders_delta[CLI_NAME_MAX_LEN];

static char s_folders_tree[CLI_PATH_MAX_LEN];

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

// `text` written to the file `name` of the folder `folder`, the folders it is in made
static void file_written(const char *folder, const char *name, const char *text)
{
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = folder, .relative = name, .joined = path);
    for (char *at = path + CLI_UNITY_LENGTH(folder) + 1u; at[0] != '\0'; at += 1)
    {
        if (at[0] == '/')
        {
            at[0] = '\0';
            EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path);
            at[0] = '/';
        }
    }
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                        .bytes = text, .size = CLI_UNITY_LENGTH(text)),
                             name);
}

// a plugin that serves the folders of a tree, and what it says of each, read once for the process
static void folders_read(void)
{
    char home[CLI_PATH_MAX_LEN];
    char tree[CLI_PATH_MAX_LEN];
    char empty[CLI_PATH_MAX_LEN];
    if (s_folders_run_result)
    {
        return;
    }
    s_folders_run_result = 1;
    cli_unity_folder("plugins_folders_home", home);
    cli_unity_folder("plugins_folders_tree", tree);
    VerbaLinea tree_copy = {s_folders_tree, sizeof(s_folders_tree), 0ULL};
    mmgr_line_put(&tree_copy, tree);
    (void)mmgr_line_finish(&tree_copy);
    (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = home);
    file_written(home, "plugins/folders/plugin.json",
                 "{\"id\": \"folders\", \"name\": \"Folders\", \"version\": \"1.0.0\", \"type\": \"language\", "
                 "\"each\": {\"folder\": \"defs\", \"table\": \"{name}/{name}.table.tsv\", \"unless\": {\"column\": "
                 "\"where\", \"match\": \"^head \\\\d\"}, \"except\": [\"gamma\"]}, \"grammar\": {\"keywords\": "
                 "{\"table\": \"defs/{name}/{name}.table.tsv\", \"columns\": [\"form\"], \"match\": \"^([a-z]+)\"}, "
                 "\"tokenizer\": {\"root\": [[\"[a-z]+\", {\"cases\": {\"@keywords\": \"keyword\", \"@default\": "
                 "\"identifier\"}}], [\"\\\\s+\", \"\"]]}}}");
    file_written(tree, "defs/alpha/alpha.table.tsv", "where\tform\nline 1\tgo <x>\n");
    file_written(tree, "defs/beta/beta.table.tsv", "where\tform\nhead 0\tmagic\n");
    file_written(tree, "defs/gamma/gamma.table.tsv", "where\tform\nline 1\tgo <x>\n");
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = tree, .relative = "defs/delta", .joined = empty);
    EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = empty);
    EMBED_CALL(cli_plugins_root.set_tree, CliPluginsRootCfg, .root = tree);
    (void)EMBED_CALL(cli_plugins_languages_path.language_for, CliPluginsLanguagesPathCfg, .path = "x/one.alpha",
                     .id_out = s_folders_alpha);
    (void)EMBED_CALL(cli_plugins_languages_path.language_for, CliPluginsLanguagesPathCfg, .path = "x/one.beta",
                     .id_out = s_folders_beta);
    (void)EMBED_CALL(cli_plugins_languages_path.language_for, CliPluginsLanguagesPathCfg, .path = "x/one.gamma",
                     .id_out = s_folders_gamma);
    (void)EMBED_CALL(cli_plugins_languages_path.language_for, CliPluginsLanguagesPathCfg, .path = "x/one.delta",
                     .id_out = s_folders_delta);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_grammar_is_created_complete_from_the_trees_tables(void)
{
    static const char s_grammar[] =
        "{\"types\": {\"table\": \"lng/words.tsv\", \"columns\": [\"word\"], \"rows\": {\"column\": \"type\", "
        "\"match\": "
        "\"^type$\"}, \"match\": \"^[a-z]+\"}, \"others\": {\"table\": \"lng/words.tsv\", \"columns\": [\"word\"], "
        "\"rows\": {\"column\": \"type\", \"skip\": \"^type$\"}}, \"arrows\": {\"table\": \"lng/{name}.tsv\", "
        "\"columns\": [\"arrow\"], \"skip\": \"^(?:[a-z]+|-)?$\"}, \"none\": {\"table\": \"lng/missing.tsv\", "
        "\"columns\": [\"word\"]}, \"tokenizer\": {\"root\": [[{\"words\": \"arrows\", \"before\": \"\\\\s\", "
        "\"after\": \"$\"}, \"operator\"], [{\"words\": \"none\"}, \"keyword\"], [\"[a-z]+\", \"identifier\"]]}}";
    char tree[CLI_PATH_MAX_LEN];
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    cli_unity_folder("plugins_tables_tree", tree);
    file_written(tree, "lng/words.tsv",
                 "# the words of the check\nword\ttype\tarrow\nalpha\ttype\t->\nbeta\tplain\t-\ngamma-x\ttype\tx>\n"
                 "\tplain\t\n");
    const unsigned int grammar = tree_read(s_grammar, sizeof(s_grammar) - 1u);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_plugins_err_msg_json.grammar_resolved, CliPluginsErrMsgJsonCfg, .json = &s_json,
                                .grammar = grammar, .tree = tree, .name = "words", .out = &out, .err_msg = &err_msg));
    CLI_TEST_ASSERT_TEXT(
        "{\"types\":[\"alpha\",\"gamma\"],\"others\":[\"beta\"],\"arrows\":[\"->\",\"x>\"],\"none\":[],"
        "\"tokenizer\":{\"root\":[[\"\\\\s(?:->|x>)$\",\"operator\"],[\"[a-z]+\",\"identifier\"]]}}",
        s_out, out.at);
}

void test_a_folder_is_a_language_of_the_folders_plugin_unless_its_table_says_so_or_it_is_excepted(void)
{
    static const char s_each[] =
        "{\"folder\": \"defs\", \"table\": \"{name}/{name}.table.tsv\", \"unless\": {\"column\": \"where\", "
        "\"match\": \"^head \\\\d\"}, \"except\": [\"gamma\"]}";
    folders_read();
    const unsigned int each = tree_read(s_each, sizeof(s_each) - 1u);
    TEST_ASSERT_NOT_EQUAL(CLI_JSON_NONE, each);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_plugins_json.folder_exists, CliPluginsJsonCfg, .json = &s_json,
                                .tree = s_folders_tree, .name = "alpha", .each_u32 = each));
    TEST_ASSERT_FALSE_MESSAGE(EMBED_CALL(cli_plugins_json.folder_exists, CliPluginsJsonCfg, .json = &s_json,
                                         .tree = s_folders_tree, .name = "beta", .each_u32 = each),
                              "a row matched by unless");
    TEST_ASSERT_FALSE_MESSAGE(EMBED_CALL(cli_plugins_json.folder_exists, CliPluginsJsonCfg, .json = &s_json,
                                         .tree = s_folders_tree, .name = "gamma", .each_u32 = each),
                              "a name among except");
    TEST_ASSERT_FALSE_MESSAGE(EMBED_CALL(cli_plugins_json.folder_exists, CliPluginsJsonCfg, .json = &s_json,
                                         .tree = s_folders_tree, .name = "delta", .each_u32 = each),
                              "a folder with no table");
}

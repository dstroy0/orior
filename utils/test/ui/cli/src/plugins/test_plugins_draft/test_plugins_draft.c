// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_plugins_draft.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/plugins/plugins_draft.c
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

// a member of a node of the tree written compact, asserted against `required`
static void assert_node(unsigned int node, const char *required)
{
    char text[512];
    VerbaLinea line = {text, sizeof(text), 0ULL};
    EMBED_CALL(cli_json_tree_node_out.json_write, CliJsonTreeNodeOutCfg, .json_read = &s_json, .node = node,
               .out = &line, .indent = 0u, .sorted = 0);
    CLI_TEST_ASSERT_TEXT(required, text, line.at);
}

// the toy language's answers read into the tree: their node
static unsigned int toy_answers(void)
{
    static const char s_spec[] = "{\"name\": \"Toy Lang\", \"extensions\": [\".toy\"], \"lineComment\": \"--\", "
                                 "\"blockComment\": [\"{-\", \"-}\"], \"keywords\": [\"let\", \"in\", \"let\"], "
                                 "\"types\": [\"Int\"], \"constants\": [\"true\"]}";
    return tree_read(s_spec, sizeof(s_spec) - 1u);
}

// a plugin drafted from the toy answers: its node
static unsigned int toy_drafted(void)
{
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    const unsigned int plugin = EMBED_CALL(cli_plugins_err_msg_json_spec_type.draft, CliPluginsErrMsgJsonSpecTypeCfg,
                                           .json_out = &s_json, .spec = toy_answers(), .err_msg = &err_msg);
    TEST_ASSERT_NOT_EQUAL(CLI_JSON_NONE, plugin);
    return plugin;
}

// a plugin drafted from rust: its node
static unsigned int rusty_drafted(void)
{
    static const char s_rusty[] =
        "{\"name\": \"Rusty\", \"extensions\": [\"rsy\"], \"from\": \"rust\", \"keywords\": [\"fn\"]}";
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    const unsigned int plugin =
        EMBED_CALL(cli_plugins_err_msg_json_spec_type.draft, CliPluginsErrMsgJsonSpecTypeCfg, .json_out = &s_json,
                   .spec = tree_read(s_rusty, sizeof(s_rusty) - 1u), .err_msg = &err_msg);
    TEST_ASSERT_NOT_EQUAL(CLI_JSON_NONE, plugin);
    return plugin;
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_drafted_plugins_id_is_its_names(void)
{
    assert_node(EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &s_json,
                           .object = toy_drafted(), .name = "id"),
                "\"toy-lang\"");
}

void test_a_drafted_plugins_extensions_have_no_dots(void)
{
    assert_node(EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &s_json,
                           .object = toy_drafted(), .name = "extensions"),
                "[\"toy\"]");
}

void test_a_drafted_plugin_has_its_comments(void)
{
    assert_node(EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &s_json,
                           .object = toy_drafted(), .name = "comments"),
                "{\"line\":\"--\",\"block\":[\"{-\",\"-}\"]}");
}

void test_a_drafted_plugin_has_each_keyword_once(void)
{
    const unsigned int grammar = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                            .json_read = &s_json, .object = toy_drafted(), .name = "grammar");
    assert_node(EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &s_json,
                           .object = grammar, .name = "keywords"),
                "[\"let\",\"in\"]");
}

void test_a_block_comment_opens_the_comment_state(void)
{
    const unsigned int grammar = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                            .json_read = &s_json, .object = toy_drafted(), .name = "grammar");
    const unsigned int whitespace =
        EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &s_json,
                   .object = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &s_json,
                                        .object = grammar, .name = "tokenizer"),
                   .name = "whitespace");
    assert_node(EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg, .json_read = &s_json,
                           .array = whitespace, .index = 1u),
                "[\"\\\\{-\",\"comment\",\"@comment\"]");
}

void test_a_line_comment_runs_to_its_end(void)
{
    const unsigned int grammar = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                            .json_read = &s_json, .object = toy_drafted(), .name = "grammar");
    const unsigned int whitespace =
        EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &s_json,
                   .object = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &s_json,
                                        .object = grammar, .name = "tokenizer"),
                   .name = "whitespace");
    assert_node(EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg, .json_read = &s_json,
                           .array = whitespace, .index = 2u),
                "[\"--.*$\",\"comment\"]");
}

void test_a_drafted_plugins_text_reads_back_as_itself(void)
{
    char written[8192];
    char again[8192];
    unsigned int root = CLI_JSON_NONE;
    const unsigned int plugin = toy_drafted();
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    EMBED_CALL(cli_plugins_json_out.text_get, CliPluginsJsonOutCfg, .json = &s_json, .plugin = plugin, .out = &out);
    VerbaLinea line = {written, sizeof(written), 0ULL};
    EMBED_CALL(cli_json_tree_node_out.json_write, CliJsonTreeNodeOutCfg, .json_read = &s_json, .node = plugin,
               .out = &line, .indent = 0u, .sorted = 1);
    const CliJson *const read = cli_unity_parsed(s_out, out.at, &root);
    VerbaLinea again_line = {again, sizeof(again), 0ULL};
    EMBED_CALL(cli_json_tree_node_out.json_write, CliJsonTreeNodeOutCfg, .json_read = read, .node = root,
               .out = &again_line, .indent = 0u, .sorted = 1);
    TEST_ASSERT_EQUAL_UINT64(line.at, again_line.at);
    TEST_ASSERT_EQUAL_MEMORY(written, again, line.at);
}

void test_a_plugin_from_another_has_its_own_id_extensions_and_words(void)
{
    const unsigned int plugin = rusty_drafted();
    const unsigned int grammar = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                            .json_read = &s_json, .object = plugin, .name = "grammar");
    assert_node(EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &s_json,
                           .object = plugin, .name = "id"),
                "\"rusty\"");
    assert_node(EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &s_json,
                           .object = plugin, .name = "extensions"),
                "[\"rsy\"]");
    assert_node(EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &s_json,
                           .object = grammar, .name = "words"),
                "[\"fn\"]");
}

void test_a_plugin_from_another_has_the_others_grammar(void)
{
    const unsigned int grammar = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                            .json_read = &s_json, .object = rusty_drafted(), .name = "grammar");
    const unsigned int types = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &s_json,
                                          .object = grammar, .name = "types");
    TEST_ASSERT_TRUE(EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = &s_json,
                                .node = types, .type = CFG_JSON_ARRAY));
    TEST_ASSERT_GREATER_THAN_UINT(10u, s_json.node[types].count);
}

void test_a_plugin_from_one_not_there_is_refused(void)
{
    static const char s_none[] = "{\"name\": \"x\", \"extensions\": [\"x\"], \"from\": \"nothing-here\"}";
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    TEST_ASSERT_EQUAL_UINT(CLI_JSON_NONE,
                           EMBED_CALL(cli_plugins_err_msg_json_spec_type.draft, CliPluginsErrMsgJsonSpecTypeCfg,
                                      .json_out = &s_json, .spec = tree_read(s_none, sizeof(s_none) - 1u),
                                      .err_msg = &err_msg));
}

void test_a_draft_tree_is_sized_to_the_answers_and_holds_their_copy(void)
{
    CliJson draft;
    char text[64];
    VerbaLinea line = {text, sizeof(text), 0ULL};
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    const unsigned int answers =
        EMBED_CALL(cli_plugins_err_msg_json_spec.draft_tree, CliPluginsErrMsgJsonSpecCfg, .json = &s_json,
                   .spec = toy_answers(), .draft = &draft, .err_msg = &err_msg);
    TEST_ASSERT_NOT_EQUAL(CLI_JSON_NONE, answers);
    TEST_ASSERT_NOT_NULL(draft.node);
    const unsigned int name = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &draft,
                                         .object = answers, .name = "name");
    TEST_ASSERT_NOT_EQUAL(CLI_JSON_NONE, name);
    EMBED_CALL(cli_json_tree_node_out.json_write, CliJsonTreeNodeOutCfg, .json_read = &draft, .node = name,
               .out = &line, .indent = 0u, .sorted = 0);
    CLI_TEST_ASSERT_TEXT("\"Toy Lang\"", text, line.at);
    g_platform_guard->buf_release(draft.node, mmgr_owner_of_buf(platform_pool_series(), draft.node));
}

void test_a_plugins_sample_tries_a_comment_a_keyword_a_type_and_a_constant(void)
{
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    const unsigned int plugin = toy_drafted();
    EMBED_CALL(cli_plugins_json_out.sample_get, CliPluginsJsonOutCfg, .json = &s_json, .plugin = plugin, .out = &out);
    (void)mmgr_line_finish(&out);
    CLI_TEST_ASSERT_CONTAINS("--", s_out);
    CLI_TEST_ASSERT_CONTAINS("let", s_out);
    CLI_TEST_ASSERT_CONTAINS("Int", s_out);
    CLI_TEST_ASSERT_CONTAINS("true", s_out);
}

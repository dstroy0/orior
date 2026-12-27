// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_plugin_catalog.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/plugins/plugin_catalog.c
//
// Its cases come from the first suite test_plugins.
//
// test_plugins.c: every bundled plugin reads and names itself, a file opens by its name, its path or its extension, a
// name becomes an id, a plugin from nothing contains what was requested, a plugin from another has its grammar,
// creating writes once and replaces only when requested, a grammar is made whole from the tree's tables, and a plugin
// serves each folder containing its table
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/program/plugins/plugins.h"
#include "ui/cli/src/editor/highlight.h"
#include "ui/cli/src/plugins/plugin_catalog.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static JsonTreeJsonNode s_node[1u << 16u];

static char s_text[1u << 20u];

static CfgJsonToken s_token[1u << 16u];

static Json s_json;

static char s_error[256];

// `size` bytes of JSON read into the tree, begun again: its root
static unsigned int tree_read(const char *text, unsigned long long size)
{
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &s_json, .node_json_node_pointer = s_node,
               .nodes_max = EMBED_SIZEOF(s_node) / EMBED_SIZEOF(s_node[0]), .text_out = s_text,
               .text_max = EMBED_SIZEOF(s_text));
    return EMBED_CALL(json_tree_text_size_tokens.json_read, JsonTreeTextSizeTokensCfg, .json = &s_json, .text = text,
                      .size = size, .tokens = s_token, .tokens_max = EMBED_SIZEOF(s_token) / EMBED_SIZEOF(s_token[0]),
                      .err_msg = &err_msg);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_catalog_entry_is_checked_field_by_field(void)
{
    static const char s_good[] = "{\"id\": \"x\", \"name\": \"X\", \"version\": \"1.0.0\", \"reads\": [\"a\"]}";
    static const char s_bad_text[] = "{\"id\": 3}";
    static const char s_bad_list[] = "{\"id\": \"x\", \"reads\": \"a\"}";
    static const char s_not_object[] = "[1]";
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_plugin_catalog_err_msg.entry_read, CliPluginCatalogErrMsgCfg, .json = &s_json,
                                .entry_u32 = tree_read(s_good, EMBED_SIZEOF(s_good) - 1u), .where = "entries[0]",
                                .err_msg = &err_msg));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_plugin_catalog_err_msg.entry_read, CliPluginCatalogErrMsgCfg, .json = &s_json,
                                 .entry_u32 = tree_read(s_bad_text, EMBED_SIZEOF(s_bad_text) - 1u),
                                 .where = "entries[1]", .err_msg = &err_msg));
    (void)mmgr_line_finish(&err_msg);
    CLI_TEST_ASSERT_CONTAINS("entries[1]: invalid type: ", s_error);
    CLI_TEST_ASSERT_CONTAINS("expected a string", s_error);
    err_msg.at = 0ULL;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_plugin_catalog_err_msg.entry_read, CliPluginCatalogErrMsgCfg, .json = &s_json,
                                 .entry_u32 = tree_read(s_bad_list, EMBED_SIZEOF(s_bad_list) - 1u),
                                 .where = "entries[2]", .err_msg = &err_msg));
    (void)mmgr_line_finish(&err_msg);
    CLI_TEST_ASSERT_CONTAINS("expected a sequence", s_error);
    err_msg.at = 0ULL;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_plugin_catalog_err_msg.entry_read, CliPluginCatalogErrMsgCfg, .json = &s_json,
                                 .entry_u32 = tree_read(s_not_object, EMBED_SIZEOF(s_not_object) - 1u),
                                 .where = "entries[3]", .err_msg = &err_msg));
    (void)mmgr_line_finish(&err_msg);
    CLI_TEST_ASSERT_CONTAINS("expected struct Entry", s_error);
}

// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_json_tree.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// deps/base/includes/text/json_tree/json_tree.c
//
// Its cases come from the first suite test_json_tree.
//
// test_json_tree.c: the size a tree reports for its written form holds everything the tree writes on one line
#include "base/pool/pool.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// `text` refused as JSON, with a reason that contains `reason`
static void assert_refused(const char *text, const char *reason)
{
    Json json;
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &json, .node_json_node_pointer = EMBED_NULL,
               .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const unsigned int root = EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg,
                                         .json = &json, .text = text, .size = CLI_UNITY_LENGTH(text), .nodes_more = 0u,
                                         .text_more = 0ULL, .err_msg = &err_msg, .owner = g_text_owner);
    (void)mmgr_line_finish(&err_msg);
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    TEST_ASSERT_EQUAL_UINT(JSON_NONE, root);
    TEST_ASSERT_NOT_NULL_MESSAGE(
        cellul.find(&(CatenaFinitaCfg){.src = why, .cap = POOL_BYTES, .other = reason, .other_cap = POOL_BYTES}), why);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

static char s_written[512];

static char s_why[256];

// a tree read from `text` with room for `nodes_more` nodes and `text_more` bytes to build on: its root
static unsigned int tree_read(Json *json, const char *text, unsigned int nodes_more, unsigned long long text_more)
{
    VerbaLinea err_msg = {s_why, EMBED_SIZEOF(s_why), 0ULL};
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = json, .node_json_node_pointer = EMBED_NULL,
               .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    return EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = json, .text = text,
                      .size = CLI_UNITY_LENGTH(text), .nodes_more = nodes_more, .text_more = text_more,
                      .err_msg = &err_msg, .owner = g_text_owner);
}

// the tree's cell given back
static void tree_released(Json *json)
{
    g_platform_guard->buf_release(json->node, mmgr_owner_of_buf(platform_pool_series(), json->node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = json, .node_json_node_pointer = EMBED_NULL,
               .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
}

// the node `node` written on one line, NUL-terminated in s_written
static const char *written_of(const Json *json, unsigned int node)
{
    VerbaLinea line = mmgr_line_over(s_written, EMBED_SIZEOF(s_written));
    EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = json, .node = node, .out = &line,
               .indent = 0u, .sorted = 0);
    (void)mmgr_line_finish(&line);
    return s_written;
}

void test_a_value_after_a_close_with_no_comma_between_is_refused(void)
{
    assert_refused("[[1] 2]", "no comma or close after it");
    assert_refused("{\"a\":{} \"b\":1}", "no comma or close after it");
}

void test_a_text_of_32_levels_makes_a_tree_and_one_of_33_is_refused(void)
{
    static const char s_deep[] = "[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[7]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]";
    static char s_levels[EMBED_SIZEOF(s_deep)];
    // the text has 33 brackets on each side of its number, and the one with no first and no last bracket has 32
    VerbaLinea line = mmgr_line_over(s_levels, EMBED_SIZEOF(s_levels));
    mmgr_line_put_n(&line, s_deep + 1, EMBED_SIZEOF(s_deep) - 3u);
    TEST_ASSERT_NOT_EQUAL(0, mmgr_line_finish(&line));
    Json json;
    const unsigned int root = tree_read(&json, s_levels, 0u, 0ULL);
    TEST_ASSERT_NOT_EQUAL(JSON_NONE, root);
    TEST_ASSERT_EQUAL_STRING(s_levels, written_of(&json, root));
    tree_released(&json);
    assert_refused(s_deep, "nesting deeper than a .cfg may go");
}

void test_a_tree_is_built_with_members_set_removed_sorted_appended_copied_and_measured(void)
{
    Json json;
    const unsigned int root = tree_read(&json, "{}", 32u, 256ULL);
    TEST_ASSERT_NOT_EQUAL(JSON_NONE, root);
    TEST_ASSERT_TRUE(
        EMBED_CALL(json_tree_nodes.json_capacity, JsonTreeNodesCfg, .json = &json, .nodes = 4u, .text_u64 = 16ULL));
    const unsigned int number = EMBED_CALL(json_tree_text_length_type.json_number_init, JsonTreeTextLengthTypeCfg,
                                           .json = &json, .text = "12", .length = 2ULL);
    EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = &json, .object = root, .name = "b",
               .value = number);
    const unsigned int array =
        EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = &json, .type = CFG_JSON_ARRAY);
    EMBED_CALL(json_tree_array.json_append, JsonTreeArrayCfg, .json = &json, .array = array,
               .value = EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg,
                                   .json = &json, .text = "x", .length = 1ULL));
    EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = &json, .object = root, .name = "a",
               .value = array);
    TEST_ASSERT_EQUAL_STRING("{\"b\":12,\"a\":[\"x\"]}", written_of(&json, root));
    // a member set again takes the place of the one it had
    EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = &json, .object = root, .name = "b",
               .value = EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = &json, .type = CFG_JSON_TRUE));
    TEST_ASSERT_EQUAL_STRING("{\"b\":true,\"a\":[\"x\"]}", written_of(&json, root));
    EMBED_CALL(json_tree_object_name.json_sort, JsonTreeObjectNameCfg, .json = &json, .object = root);
    TEST_ASSERT_EQUAL_STRING("{\"a\":[\"x\"],\"b\":true}", written_of(&json, root));
    EMBED_CALL(json_tree_object_name.json_remove, JsonTreeObjectNameCfg, .json = &json, .object = root, .name = "b");
    TEST_ASSERT_EQUAL_STRING("{\"a\":[\"x\"]}", written_of(&json, root));
    unsigned int nodes = 0u;
    unsigned long long text = 0ULL;
    EMBED_CALL(json_tree_node_nodes.json_extent, JsonTreeNodeNodesCfg, .json_read = &json, .node = root,
               .nodes_pointer = &nodes, .text_u64s = &text);
    TEST_ASSERT_EQUAL_UINT(3u, nodes);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT64(2ULL, text);
    const unsigned int copied = EMBED_CALL(json_tree.json_copy, JsonTreeCfg, .json = &json, .node = array);
    TEST_ASSERT_EQUAL_STRING("[\"x\"]", written_of(&json, copied));
    Json other;
    const unsigned int other_root = tree_read(&other, "[]", 8u, 64ULL);
    const unsigned int moved =
        EMBED_CALL(json_tree_node.json_copy_from, JsonTreeNodeCfg, .node = root, .from = &json, .to = &other);
    TEST_ASSERT_EQUAL_STRING("{\"a\":[\"x\"]}", written_of(&other, moved));
    TEST_ASSERT_EQUAL_STRING("[]", written_of(&other, other_root));
    TEST_ASSERT_GREATER_OR_EQUAL_UINT64(
        EMBED_CALL(json_tree_node_out.json_write_capacity, JsonTreeNodeOutCfg, .json_read = &json, .node = root),
        EMBED_CALL(json_tree_node_out.json_pretty_capacity, JsonTreeNodeOutCfg, .json_read = &json, .node = root,
                   .indent = 2u));
    // a capacity the tree has not marks it full, and a clear takes the mark off
    TEST_ASSERT_FALSE(EMBED_CALL(json_tree_nodes.json_capacity, JsonTreeNodesCfg, .json = &json, .nodes = 100000u,
                                 .text_u64 = 16ULL));
    EMBED_CALL(json_tree.json_clear, JsonTreeCfg, .json = &json);
    TEST_ASSERT_TRUE(
        EMBED_CALL(json_tree_nodes.json_capacity, JsonTreeNodesCfg, .json = &json, .nodes = 4u, .text_u64 = 16ULL));
    tree_released(&other);
    tree_released(&json);
}

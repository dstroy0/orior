// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_schema_values.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/schema_values.c
//
// A file's values come from the schema's reader, and a schema's values from the tree's JSON. The pool's temporary cells
// refuse the one that a case names
#include "ui/cli/src/code/schema_internal.h"
#include "ui/cli/src/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// the temporary cell at count `s_refused` refused, none where it is 0
static unsigned int s_refused;
static unsigned int s_taken;
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *s_test_guard = &s_guard;

static void *temporary_given(size_t size, const CellOwner *owner)
{
    s_taken += 1u;
    return (s_taken == s_refused) ? NULL : g_platform_guard->temporary_buf_alloc(size, owner);
}

#define g_platform_guard s_test_guard
#include "ui/cli/src/code/schema_values.c"
#undef g_platform_guard

// ---- the values ----

static CliSchemaWork *s_work;
static CliSchemaRead s_read;
static CliJson s_json;
static char s_out_text[1024];
static VerbaLinea s_out;

static void read_let_go(void)
{
    g_platform_guard->buf_release(s_read.node, g_cli_schema_owner);
    s_read = (CliSchemaRead){0};
}

static void json_let_go(void)
{
    g_platform_guard->buf_release(s_json.node, mmgr_owner_of_buf(platform_pool_series(), s_json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &s_json,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
}

// `text` read as a file, the one before let go: its root
static unsigned int file_read(const char *text)
{
    read_let_go();
    EMBED_CALL(cli_schema_read_text_internal.read, CliSchemaReadTextCtx, .work = s_work, .text = text,
               .size = CLI_UNITY_LENGTH(text), .read_out = &s_read);
    return s_read.root;
}

// the item at `index` of the file's array `array`
static unsigned int item(unsigned int array, unsigned int index)
{
    unsigned int at = s_read.node[array].first;
    for (unsigned int step = 0u; step < index; step += 1u)
    {
        at = s_read.node[at].next;
    }
    return at;
}

// `text` read as the schema's JSON, the one before let go: its root
static unsigned int json_read(const char *text)
{
    json_let_go();
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const unsigned int root =
        EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg, .json = &s_json,
                   .text = text, .size = CLI_UNITY_LENGTH(text), .nodes_more = 0u, .text_more = 0ULL,
                   .err_msg = &err_msg, .owner = g_cli_schema_owner);
    TEST_ASSERT_NOT_EQUAL_UINT(CLI_JSON_NONE, root);
    return root;
}

// whether the file's value at `index` of the root array is the same as the schema's `json`
static int same(unsigned int index, const char *json)
{
    const unsigned int value = json_read(json);
    return EMBED_CALL(cli_schema_same, CliSchemaReadJsonCtx, .work = s_work, .read = &s_read,
                      .node = item(s_read.root, index), .json = &s_json, .value = value);
}

// whether the file's values at `one` and `other` of the root array are the same
static int same_values(unsigned int one, unsigned int other)
{
    return EMBED_CALL(cli_schema_same_values, CliSchemaReadOneCtx, .work = s_work, .read = &s_read,
                      .one = item(s_read.root, one), .other = item(s_read.root, other));
}

static const char *written(void)
{
    (void)mmgr_line_finish(&s_out);
    return s_out_text;
}

static void out_begun(void)
{
    s_out = (VerbaLinea){s_out_text, sizeof(s_out_text), 0ULL};
    s_out_text[0] = '\0';
}

void setUp(void)
{
    cli_unity_begun();
    s_guard = *g_platform_guard;
    s_guard.temporary_buf_alloc = temporary_given;
    s_refused = 0u;
    s_taken = 0u;
    s_work = cli_schema_work_taken();
    TEST_ASSERT_NOT_NULL(s_work);
    out_begun();
}

void tearDown(void)
{
    read_let_go();
    json_let_go();
    cli_schema_free(s_work);
    s_work = NULL;
}

// ---- cli_schema_text and cli_schema_type ----

void test_a_text_of_the_file_reads_from_its_pool_and_past_it_reads_empty(void)
{
    const unsigned int root = file_read("[\"ab\"]");
    const CliSchemaNode *const text = &s_read.node[item(root, 0u)];
    TEST_ASSERT_EQUAL_MEMORY(
        "ab", EMBED_CALL(cli_schema_text, CliSchemaReadAtCtx, .work = s_work, .read = &s_read, .at = text->text_at),
        2u);
    TEST_ASSERT_EQUAL_STRING(
        "", EMBED_CALL(cli_schema_text, CliSchemaReadAtCtx, .work = s_work, .read = &s_read, .at = s_read.used));
}

void test_a_values_type_names_a_whole_number_an_integer(void)
{
    static const char *const s_types[8] = {"integer", "number", "string", "boolean",
                                           "null",    "object", "array",  "number"};
    const unsigned int root = file_read("[1, 1.5, \"s\", true, null, {}, [], 1e999]");
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        TEST_ASSERT_EQUAL_STRING(s_types[at], EMBED_CALL(cli_schema_type, CliSchemaCtx, .work = s_work,
                                                         .node_schema_node_pointer = &s_read.node[item(root, at)]));
    }
}

// ---- the schema's members ----

void test_a_schemas_member_is_one_of_an_object(void)
{
    const unsigned int root = json_read("{\"a\": \"x\", \"list\": [1], \"t\": true, \"f\": false, \"n\": 5}");
    const unsigned int list =
        EMBED_CALL(cli_schema_get, CliSchemaJsonCtx, .work = s_work, .json = &s_json, .map = root, .name = "list");
    TEST_ASSERT_NOT_EQUAL_UINT(CLI_JSON_NONE, list);
    TEST_ASSERT_EQUAL_UINT(CLI_JSON_NONE, EMBED_CALL(cli_schema_get, CliSchemaJsonCtx, .work = s_work, .json = &s_json,
                                                     .map = list, .name = "a"));
    TEST_ASSERT_EQUAL_UINT(CLI_JSON_NONE, EMBED_CALL(cli_schema_get, CliSchemaJsonCtx, .work = s_work, .json = &s_json,
                                                     .map = CLI_JSON_NONE, .name = "a"));
    unsigned long long size = 0ULL;
    TEST_ASSERT_EQUAL_STRING("x", EMBED_CALL(cli_schema_string, CliSchemaJsonCtx, .work = s_work, .json = &s_json,
                                             .map = root, .name = "a", .size_pointer = &size));
    TEST_ASSERT_EQUAL_UINT64(1ULL, size);
    const unsigned int t =
        EMBED_CALL(cli_schema_get, CliSchemaJsonCtx, .work = s_work, .json = &s_json, .map = root, .name = "t");
    const unsigned int f =
        EMBED_CALL(cli_schema_get, CliSchemaJsonCtx, .work = s_work, .json = &s_json, .map = root, .name = "f");
    TEST_ASSERT_TRUE(EMBED_CALL(cli_schema_true, CliSchemaJsonNodeCtx, .work = s_work, .json = &s_json, .node = t));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_schema_true, CliSchemaJsonNodeCtx, .work = s_work, .json = &s_json, .node = f));
    TEST_ASSERT_FALSE(
        EMBED_CALL(cli_schema_true, CliSchemaJsonNodeCtx, .work = s_work, .json = &s_json, .node = CLI_JSON_NONE));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_schema_false, CliSchemaJsonNodeCtx, .work = s_work, .json = &s_json, .node = f));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_schema_false, CliSchemaJsonNodeCtx, .work = s_work, .json = &s_json, .node = t));
    TEST_ASSERT_FALSE(
        EMBED_CALL(cli_schema_false, CliSchemaJsonNodeCtx, .work = s_work, .json = &s_json, .node = CLI_JSON_NONE));
}

void test_a_schemas_number_reads_as_a_double_and_a_whole_one_as_a_count(void)
{
    static char s_long[700];
    VerbaLinea line = {s_long, sizeof(s_long), 0ULL};
    mmgr_line_put(&line, "[2.5, 7, \"7\", 1.5, -1, 99999999999999999999, 0.");
    for (unsigned int at = 0u; at < 600u; at += 1u)
    {
        mmgr_line_ch(&line, '1');
    }
    mmgr_line_ch(&line, ']');
    TEST_ASSERT_TRUE(mmgr_line_finish(&line));
    const unsigned int root = json_read(s_long);
    unsigned int items[7];
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        items[at] = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg, .json_read = &s_json,
                               .array = root, .index = at);
    }
    double value = 0.0;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_schema_number, CliSchemaJsonNodeCtx, .work = s_work, .json = &s_json,
                                .node = items[0], .value_f64s = &value));
    TEST_ASSERT_TRUE(value == 2.5);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_schema_number, CliSchemaJsonNodeCtx, .work = s_work, .json = &s_json,
                                 .node = items[2], .value_f64s = &value));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_schema_number, CliSchemaJsonNodeCtx, .work = s_work, .json = &s_json,
                                 .node = CLI_JSON_NONE, .value_f64s = &value));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_schema_number, CliSchemaJsonNodeCtx, .work = s_work, .json = &s_json,
                                .node = items[6], .value_f64s = &value));
    TEST_ASSERT_TRUE((value > 0.11) && (value < 0.12));
    unsigned long long count = 0ULL;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_schema_u64, CliSchemaJsonNodeValueU64sCtx, .work = s_work, .json = &s_json,
                                .node = items[1], .value_u64s = &count));
    TEST_ASSERT_EQUAL_UINT64(7ULL, count);
    for (unsigned int at = 2u; at < 6u; at += 1u)
    {
        TEST_ASSERT_FALSE(EMBED_CALL(cli_schema_u64, CliSchemaJsonNodeValueU64sCtx, .work = s_work, .json = &s_json,
                                     .node = items[at], .value_u64s = &count));
    }
    TEST_ASSERT_FALSE(EMBED_CALL(cli_schema_u64, CliSchemaJsonNodeValueU64sCtx, .work = s_work, .json = &s_json,
                                 .node = CLI_JSON_NONE, .value_u64s = &count));
}

// ---- cli_schema_same ----

void test_a_files_value_and_a_schemas_compare_as_json_values(void)
{
    (void)file_read("[1, \"ab\", true, null, 1e999]");
    TEST_ASSERT_TRUE(same(0u, "1.0"));
    TEST_ASSERT_FALSE(same(0u, "2"));
    TEST_ASSERT_FALSE(same(0u, "\"1\""));
    TEST_ASSERT_TRUE(same(1u, "\"ab\""));
    TEST_ASSERT_FALSE(same(1u, "\"abc\""));
    TEST_ASSERT_FALSE(same(1u, "\"ax\""));
    TEST_ASSERT_FALSE(same(1u, "5"));
    TEST_ASSERT_TRUE(same(2u, "true"));
    TEST_ASSERT_FALSE(same(2u, "false"));
    TEST_ASSERT_TRUE(same(3u, "null"));
    TEST_ASSERT_FALSE(same(3u, "0"));
    TEST_ASSERT_TRUE(same(4u, "null"));
}

void test_a_files_list_or_object_compares_item_by_item_and_key_by_key(void)
{
    (void)file_read("[[1, 2], {\"a\": 1, \"b\": [true]}, {\"a\": 1, \"a\": 2}]");
    TEST_ASSERT_TRUE(same(0u, "[1, 2]"));
    TEST_ASSERT_FALSE(same(0u, "{}"));
    TEST_ASSERT_FALSE(same(0u, "[1]"));
    TEST_ASSERT_FALSE(same(0u, "[1, 3]"));
    TEST_ASSERT_TRUE(same(1u, "{\"b\": [true], \"a\": 1}"));
    TEST_ASSERT_FALSE(same(1u, "[]"));
    TEST_ASSERT_FALSE(same(1u, "{\"a\": 1}"));
    TEST_ASSERT_FALSE(same(1u, "{\"a\": 1, \"c\": 2}"));
    TEST_ASSERT_FALSE(same(1u, "{\"a\": 2, \"b\": [true]}"));
    TEST_ASSERT_TRUE(same(2u, "{\"a\": 2}"));
    (void)file_read("[{\"a\": 1, \"bb\": 2}]");
    TEST_ASSERT_TRUE(same(0u, "{\"bb\": 2, \"a\": 1}"));
}

// ---- cli_schema_same_values ----

void test_two_of_a_files_values_compare_as_json_values(void)
{
    (void)file_read("[1, 1, 2, \"a\", \"a\", \"b\", \"ab\", true, true, false, null, 1e999]");
    TEST_ASSERT_TRUE(same_values(0u, 1u));
    TEST_ASSERT_FALSE(same_values(0u, 2u));
    TEST_ASSERT_FALSE(same_values(0u, 3u));
    TEST_ASSERT_TRUE(same_values(3u, 4u));
    TEST_ASSERT_FALSE(same_values(3u, 5u));
    TEST_ASSERT_FALSE(same_values(3u, 6u));
    TEST_ASSERT_TRUE(same_values(7u, 8u));
    TEST_ASSERT_FALSE(same_values(7u, 9u));
    TEST_ASSERT_TRUE(same_values(10u, 11u));
}

void test_two_of_a_files_lists_or_objects_compare_item_by_item_and_key_by_key(void)
{
    (void)file_read("[[1], [1], [2], [1, 2], {\"a\": 1}, {\"a\": 1}, {\"a\": 2}, {\"b\": 1}, {\"a\": 1, \"b\": 2}, "
                    "{\"a\": 1, \"a\": 3}, {\"a\": 3}]");
    TEST_ASSERT_TRUE(same_values(0u, 1u));
    TEST_ASSERT_FALSE(same_values(0u, 2u));
    TEST_ASSERT_FALSE(same_values(0u, 3u));
    TEST_ASSERT_TRUE(same_values(4u, 5u));
    TEST_ASSERT_FALSE(same_values(4u, 6u));
    TEST_ASSERT_FALSE(same_values(4u, 7u));
    TEST_ASSERT_FALSE(same_values(4u, 8u));
    TEST_ASSERT_TRUE(same_values(9u, 10u));
}

void test_a_member_with_no_value_counts_as_none(void)
{
    (void)file_read("[{\"a\": , \"b\": 1}, {\"b\": 1}]");
    TEST_ASSERT_TRUE(same_values(0u, 1u));
    TEST_ASSERT_TRUE(same(0u, "{\"b\": 1}"));
    EMBED_CALL(cli_schema_displayed_value, CliSchemaReadNodeCtx, .work = s_work, .read = &s_read,
               .node = item(s_read.root, 0u), .out = &s_out);
    TEST_ASSERT_EQUAL_STRING("`{\"b\":1.0}`", written());
}

// ---- cli_schema_show and cli_schema_displayed_value ----

void test_a_schemas_value_shows_with_its_keys_in_order(void)
{
    const unsigned int root = json_read("{\"b\": 1, \"a\": [true, null, \"x\"]}");
    EMBED_CALL(cli_schema_show, CliSchemaJsonValueCtx, .work = s_work, .json = &s_json, .value = root, .out = &s_out);
    TEST_ASSERT_EQUAL_STRING("`{\"a\":[true,null,\"x\"],\"b\":1}`", written());
}

void test_a_value_past_forty_characters_is_cut_short(void)
{
    const unsigned int root = json_read("\"0123456789012345678901234567890123456789xyz\"");
    EMBED_CALL(cli_schema_show, CliSchemaJsonValueCtx, .work = s_work, .json = &s_json, .value = root, .out = &s_out);
    TEST_ASSERT_EQUAL_STRING("`\"012345678901234567890123456789012345678\xe2\x80\xa6`", written());
}

void test_a_files_value_shows_as_serde_json_writes_it(void)
{
    (void)file_read("[{\"b\": 1, \"a\": \"x\", \"c\": [true, false, null], \"a\": 2.5}, 1e999, {}]");
    EMBED_CALL(cli_schema_displayed_value, CliSchemaReadNodeCtx, .work = s_work, .read = &s_read,
               .node = item(s_read.root, 0u), .out = &s_out);
    TEST_ASSERT_EQUAL_STRING("`{\"a\":2.5,\"b\":1.0,\"c\":[true,false,null]}`", written());
    out_begun();
    EMBED_CALL(cli_schema_displayed_value, CliSchemaReadNodeCtx, .work = s_work, .read = &s_read,
               .node = item(s_read.root, 1u), .out = &s_out);
    TEST_ASSERT_EQUAL_STRING("`null`", written());
    out_begun();
    EMBED_CALL(cli_schema_displayed_value, CliSchemaReadNodeCtx, .work = s_work, .read = &s_read,
               .node = item(s_read.root, 2u), .out = &s_out);
    TEST_ASSERT_EQUAL_STRING("`{}`", written());
    (void)file_read("[\"say \\\"hi\\\"\"]");
    out_begun();
    EMBED_CALL(cli_schema_displayed_value, CliSchemaReadNodeCtx, .work = s_work, .read = &s_read,
               .node = item(s_read.root, 0u), .out = &s_out);
    TEST_ASSERT_EQUAL_STRING("`\"say \\\"hi\\\"\"`", written());
}

void test_a_value_too_large_to_write_shows_empty(void)
{
    // each 1e9 of the file writes as 1000000000.0, and 90000 of them pass the 1 MiB that a value writes in
    static char s_numbers[(90000u * 4u) + 8u];
    VerbaLinea numbers = {s_numbers, sizeof(s_numbers), 0ULL};
    mmgr_line_ch(&numbers, '[');
    for (unsigned int at = 0u; at < 90000u; at += 1u)
    {
        mmgr_line_put(&numbers, (at > 0u) ? ",1e9" : "1e9");
    }
    mmgr_line_ch(&numbers, ']');
    TEST_ASSERT_TRUE(mmgr_line_finish(&numbers));
    TEST_ASSERT_NOT_EQUAL_UINT(CLI_SCHEMA_NONE, file_read(s_numbers));
    EMBED_CALL(cli_schema_displayed_value, CliSchemaReadNodeCtx, .work = s_work, .read = &s_read, .node = s_read.root,
               .out = &s_out);
    TEST_ASSERT_EQUAL_STRING("``", written());
    out_begun();
    static char s_big[(1u << 20u) + 64u];
    VerbaLinea line = {s_big, sizeof(s_big), 0ULL};
    mmgr_line_ch(&line, '"');
    for (unsigned int at = 0u; at < (1u << 20u); at += 1u)
    {
        mmgr_line_ch(&line, 'z');
    }
    mmgr_line_ch(&line, '"');
    TEST_ASSERT_TRUE(mmgr_line_finish(&line));
    const unsigned int root = json_read(s_big);
    EMBED_CALL(cli_schema_show, CliSchemaJsonValueCtx, .work = s_work, .json = &s_json, .value = root, .out = &s_out);
    TEST_ASSERT_EQUAL_STRING("``", written());
}

// ---- cli_schema_number_show and cli_schema_type_write ----

void test_a_number_shows_without_a_whole_numbers_point(void)
{
    static const double s_numbers[4] = {3.0, 2.5, 100000.0, 1e300};
    static const char *const s_shown[4] = {"3", "2.5", "100000", "1e300"};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        out_begun();
        EMBED_CALL(cli_schema_number_show, CliSchemaOutCtx, .work = s_work, .out = &s_out, .value_f64 = s_numbers[at]);
        TEST_ASSERT_EQUAL_STRING(s_shown[at], written());
    }
}

void test_a_type_takes_its_article(void)
{
    static const char *const s_types[9] = {"object", "array",   "integer", "null",  "string",
                                           "arrax",  "integex", "nulx",    "number"};
    static const char *const s_written[9] = {"an object", "an array",  "an integer", "`null`",  "a string",
                                             "a arrax",   "a integex", "a nulx",     "a number"};
    for (unsigned int at = 0u; at < 9u; at += 1u)
    {
        out_begun();
        EMBED_CALL(cli_schema_type_write, CliSchemaSizeOutCtx, .work = s_work, .out = &s_out, .type = s_types[at],
                   .size = CLI_UNITY_LENGTH(s_types[at]));
        TEST_ASSERT_EQUAL_STRING(s_written[at], written());
    }
}

// ---- cli_schema_matches ----

static int matched(const char *pattern, const char *text)
{
    return EMBED_CALL(cli_schema_matches, CliSchemaTextCtx, .work = s_work, .pattern = pattern,
                      .pattern_size = CLI_UNITY_LENGTH(pattern), .text = text, .size = CLI_UNITY_LENGTH(text));
}

void test_a_pattern_matches_anywhere_in_a_string_as_ecmascript_reads_it(void)
{
    TEST_ASSERT_EQUAL_INT(1, matched("^a+$", "aaa"));
    TEST_ASSERT_EQUAL_INT(0, matched("^a+$", "aab"));
    TEST_ASSERT_EQUAL_INT(1, matched("b", "aab"));
    TEST_ASSERT_EQUAL_INT(1, matched("\\u00e9", "caf\xc3\xa9"));
    TEST_ASSERT_EQUAL_INT(-1, matched("(", "a"));
}

void test_a_pattern_too_long_or_with_no_cell_matches_nothing(void)
{
    static char s_pattern[CLI_SCHEMA_PATTERN + 2u];
    memor.set(&(MemoriaCfg){.dst = s_pattern, .val = 'a', .bytes = CLI_SCHEMA_PATTERN});
    s_pattern[CLI_SCHEMA_PATTERN] = '\0';
    TEST_ASSERT_EQUAL_INT(-1, matched(s_pattern, "a"));
    s_refused = 1u;
    TEST_ASSERT_EQUAL_INT(-1, matched("a", "a"));
    s_taken = 0u;
    s_refused = 2u;
    TEST_ASSERT_EQUAL_INT(-1, matched("a", "a"));
}

void test_a_string_past_the_max_matches_its_first_characters(void)
{
    static char s_text[CLI_SCHEMA_MATCHED + 8u];
    memor.set(&(MemoriaCfg){.dst = s_text, .val = 'a', .bytes = CLI_SCHEMA_MATCHED + 4u});
    s_text[CLI_SCHEMA_MATCHED + 4u] = '\0';
    TEST_ASSERT_EQUAL_INT(1, matched("^a", s_text));
}

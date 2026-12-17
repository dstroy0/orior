// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_json_tree_write.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/text/json_tree_write.c
//
// Its cases come from the first suites test_json_tree and test_lossy.
//
// test_json_tree.c: the size a tree reports for its written form holds everything the tree writes on one line
#include "ui/cli/src/command_line/pool.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// `text` parsed and written into a buffer of the size the tree reports: the output is `text` again, whole
static void assert_round_trip(const char *text)
{
    CliJson json;
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &json,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const unsigned int root = EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg,
                                         .json = &json, .text = text, .size = CLI_UNITY_LENGTH(text), .nodes_more = 0u,
                                         .text_more = 0ULL, .err_msg = &err_msg, .owner = g_cli_text_owner);
    TEST_ASSERT_NOT_EQUAL(CLI_JSON_NONE, root);
    const unsigned long long capacity =
        EMBED_CALL(cli_json_tree_node_out.json_write_capacity, CliJsonTreeNodeOutCfg, .json_read = &json);
    char *const written = g_platform_guard->temporary_buf_alloc(capacity, g_cli_text_owner);
    TEST_ASSERT_NOT_NULL(written);
    VerbaLinea line = mmgr_line_over(written, capacity);
    EMBED_CALL(cli_json_tree_node_out.json_write, CliJsonTreeNodeOutCfg, .json_read = &json, .node = root, .out = &line,
               .indent = 0u, .sorted = 0);
    TEST_ASSERT_TRUE(mmgr_line_ok(&line));
    CLI_TEST_ASSERT_TEXT(text, written, line.at);
    g_platform_guard->buf_release(written, g_cli_text_owner);
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
}

static void json_tree_set_up(void)
{
    cli_unity_begun();
}

static void json_tree_tear_down(void)
{
}

static char s_written[512];

static char s_why[256];

// a tree read from `text` with room for `nodes_more` nodes and `text_more` bytes to build on: its root
static unsigned int tree_read(CliJson *json, const char *text, unsigned int nodes_more, unsigned long long text_more)
{
    VerbaLinea err_msg = {s_why, sizeof(s_why), 0ULL};
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = json, .node_json_node_pointer = NULL,
               .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    return EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg, .json = json,
                      .text = text, .size = CLI_UNITY_LENGTH(text), .nodes_more = nodes_more, .text_more = text_more,
                      .err_msg = &err_msg, .owner = g_cli_text_owner);
}

// the tree's cell given back
static void tree_released(CliJson *json)
{
    g_platform_guard->buf_release(json->node, mmgr_owner_of_buf(platform_pool_series(), json->node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = json, .node_json_node_pointer = NULL,
               .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
}

// the node `node` written on one line, NUL-terminated in s_written
static const char *written_of(const CliJson *json, unsigned int node)
{
    VerbaLinea line = mmgr_line_over(s_written, sizeof(s_written));
    EMBED_CALL(cli_json_tree_node_out.json_write, CliJsonTreeNodeOutCfg, .json_read = json, .node = node, .out = &line,
               .indent = 0u, .sorted = 0);
    (void)mmgr_line_finish(&line);
    return s_written;
}

void test_empty_object(void)
{
    assert_round_trip("{}");
}

void test_empty_array(void)
{
    assert_round_trip("[]");
}

void test_literals_which_have_no_text(void)
{
    assert_round_trip("[null,null,null,true,false]");
}

void test_nested_arrays_whose_nodes_have_no_text(void)
{
    assert_round_trip("[[[[[[[[]]]]]]]]");
}

void test_control_bytes_each_written_as_six(void)
{
    assert_round_trip("{\"\\u0001\\u0002\":\"\\u0003\\u0004\\u0005\"}");
}

void test_number_escapes_and_empty_key(void)
{
    assert_round_trip("{\"a\":-1.5e300,\"b\":[\"\\\"\",\"\\\\\"],\"\":\"\"}");
}

void test_a_string_is_quoted_with_its_escapes_past_a_words_width(void)
{
    // ten plain bytes, then a quote, a backslash and a control byte, each escaped, and a byte past ASCII as it is
    char written[64];
    VerbaLinea line = mmgr_line_over(written, sizeof(written));
    EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .text = "abcdefghij\"k\\l\x01m\xc3\xa9",
               .length = 18ULL, .out = &line);
    TEST_ASSERT_TRUE(mmgr_line_ok(&line));
    CLI_TEST_ASSERT_TEXT("\"abcdefghij\\\"k\\\\l\\u0001m\xc3\xa9\"", written, line.at);
}

void test_json_is_written_compact_a_double_as_serde_writes_it_and_a_values_end_found(void)
{
    char buffer[64];
    VerbaLinea out = mmgr_line_over(buffer, sizeof(buffer));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_json_tree_text.json_compact, CliJsonTreeTextCfg, .text = " { \"a\" : [ 1 , 2 ] } ",
                                .size = 21ULL, .out = &out));
    CLI_TEST_ASSERT_TEXT("{\"a\":[1,2]}", buffer, out.at);
    out = mmgr_line_over(buffer, sizeof(buffer));
    TEST_ASSERT_FALSE(
        EMBED_CALL(cli_json_tree_text.json_compact, CliJsonTreeTextCfg, .text = "{\"a\":", .size = 5ULL, .out = &out));
    out = mmgr_line_over(buffer, sizeof(buffer));
    EMBED_CALL(cli_json_tree_out_value.json_double, CliJsonTreeOutValueCfg, .out = &out, .value_f64 = 0.5);
    CLI_TEST_ASSERT_TEXT("0.5", buffer, out.at);
    out = mmgr_line_over(buffer, sizeof(buffer));
    EMBED_CALL(cli_json_tree_out_value.json_double, CliJsonTreeOutValueCfg, .out = &out, .value_f64 = 100000.0);
    CLI_TEST_ASSERT_TEXT("100000.0", buffer, out.at);
    out = mmgr_line_over(buffer, sizeof(buffer));
    EMBED_CALL(cli_json_tree_out_value.json_double, CliJsonTreeOutValueCfg, .out = &out, .value_f64 = 1.5e300);
    CLI_TEST_ASSERT_TEXT("1.5e300", buffer, out.at);
    out = mmgr_line_over(buffer, sizeof(buffer));
    EMBED_CALL(cli_json_tree_length_out.json_escaped_lossy, CliJsonTreeLengthOutCfg,
               .text_bytes = (const unsigned char *)"a\"b\n", .length = 4ULL, .out = &out);
    CLI_TEST_ASSERT_TEXT("a\\\"b\\n", buffer, out.at);
    TEST_ASSERT_EQUAL_UINT64(4ULL, EMBED_CALL(cli_json_tree_text_size.json_value_end, CliJsonTreeTextSizeCfg,
                                              .text = "  12 ,", .size = 6ULL, .at = 0ULL));
    TEST_ASSERT_EQUAL_UINT64(0ULL, EMBED_CALL(cli_json_tree_text_size.json_value_end, CliJsonTreeTextSizeCfg,
                                              .text = "[1,", .size = 3ULL, .at = 0ULL));
}

void test_a_file_is_read_into_a_tree_and_a_missing_file_is_refused_with_why(void)
{
    char root[CLI_PATH_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    VerbaLinea joined = {path, sizeof(path), 0ULL};
    VerbaLinea err_msg = {s_why, sizeof(s_why), 0ULL};
    cli_unity_folder("json_file", root);
    cli_unity_file(root, "a.json", "{\"k\":[1]}");
    mmgr_line_put(&joined, root);
    mmgr_line_put(&joined, "/a.json");
    (void)mmgr_line_finish(&joined);
    CliJson json;
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &json,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    const unsigned int read = EMBED_CALL(cli_json_tree_err_msg.json_file_alloc, CliJsonTreeErrMsgCfg, .json = &json,
                                         .path = path, .err_msg = &err_msg, .owner = g_cli_text_owner);
    TEST_ASSERT_NOT_EQUAL(CLI_JSON_NONE, read);
    TEST_ASSERT_EQUAL_STRING("{\"k\":[1]}", written_of(&json, read));
    tree_released(&json);
    joined.at = 0ULL;
    mmgr_line_put(&joined, root);
    mmgr_line_put(&joined, "/none.json");
    (void)mmgr_line_finish(&joined);
    err_msg.at = 0ULL;
    TEST_ASSERT_EQUAL_UINT(CLI_JSON_NONE,
                           EMBED_CALL(cli_json_tree_err_msg.json_file_alloc, CliJsonTreeErrMsgCfg, .json = &json,
                                      .path = path, .err_msg = &err_msg, .owner = g_cli_text_owner));
    TEST_ASSERT_NOT_EQUAL(0ULL, err_msg.at);
}

void test_a_tree_is_stored_in_one_cell_and_pinned_back_as_it_was(void)
{
    CliJson json;
    CliJson pinned;
    CliJsonStored stored = {NULL, NULL, 0u, 0ULL};
    const unsigned int root = tree_read(&json, "{\"a\":[1,2],\"b\":\"text\"}", 0u, 0ULL);
    TEST_ASSERT_NOT_EQUAL(CLI_JSON_NONE, root);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_json_tree_stored.json_stored, CliJsonTreeStoredCfg, .json_read = &json,
                                .stored = &stored, .owner = g_cli_text_owner));
    TEST_ASSERT_NOT_NULL(stored.cell);
    TEST_ASSERT_EQUAL_UINT(json.nodes, stored.nodes);
    tree_released(&json);
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_json_tree_stored.json_pinned, CliJsonTreeStoredCfg, .stored_read = &stored, .json = &pinned));
    TEST_ASSERT_EQUAL_STRING("{\"a\":[1,2],\"b\":\"text\"}", written_of(&pinned, root));
    tree_released(&pinned);
    cli_json_stored_release(&(CliJsonStoredCfg){.stored = &stored});
    TEST_ASSERT_NULL(stored.cell);
}

void test_a_string_is_quoted_piece_by_piece_with_its_escapes_and_a_character_split_over_two_pieces(void)
{
    char buffer[128];
    char piece[5];
    VerbaLinea out = {buffer, sizeof(buffer), 0ULL};
    VerbaLinea line;
    CliJsonQuoting quoting;
    EMBED_CALL(cli_json_tree_out.json_quoting_begin, CliJsonTreeOutCfg, .out = &out, .quoting = &quoting, .line = &line,
               .piece = piece, .piece_size = sizeof(piece));
    mmgr_line_put(&line, "ab\"c\\d\n");
    mmgr_line_put(&line, "\xe2\x82\xac!");
    EMBED_CALL(cli_json_tree_out.json_quoting_end, CliJsonTreeOutCfg, .out = &out, .quoting = &quoting, .line = &line);
    CLI_TEST_ASSERT_TEXT("\"ab\\\"c\\\\d\\n\xe2\x82\xac!\"", buffer, out.at);
}

// ---- the cases of the first suite test_lossy ----

static char s_out[64];

// `size` bytes of `text` decoded into a line of `capacity` bytes, written to s_out: whether they fit
static int decoded(const char *text, unsigned long long size, unsigned long long capacity)
{
    VerbaLinea line = {s_out, capacity, 0ULL};
    EMBED_CALL(cli_json_tree_length_out.lossy, CliJsonTreeLengthOutCfg, .out = &line,
               .text_bytes = (const unsigned char *)text, .length = size);
    const int fits = mmgr_line_ok(&line);
    (void)mmgr_line_finish(&line);
    return fits;
}

static void lossy_set_up(void)
{
    cli_unity_begun();
}

static void lossy_tear_down(void)
{
}

void test_ascii_passes_through(void)
{
    const char ascii[] = "plain text, every byte a character";
    TEST_ASSERT_TRUE(decoded(ascii, sizeof(ascii) - 1u, sizeof(s_out)));
    TEST_ASSERT_EQUAL_STRING(ascii, s_out);
}

void test_a_bad_byte_past_a_run_of_whole_words_of_ascii_is_found(void)
{
    // 21 ASCII bytes, past two 8-byte words, then a byte that starts no character, then more ASCII
    const char broken[] = "abcdefghijklmnopqrstu\xff"
                          "vwxyz";
    TEST_ASSERT_TRUE(decoded(broken, sizeof(broken) - 1u, sizeof(s_out)));
    TEST_ASSERT_EQUAL_STRING("abcdefghijklmnopqrstu\xef\xbf\xbd"
                             "vwxyz",
                             s_out);
}

void test_two_three_and_four_byte_sequences_pass_through(void)
{
    const char characters[] = "a\xc3\xa9 \xe2\x82\xac \xf0\x9f\x98\x80 z";
    TEST_ASSERT_TRUE(decoded(characters, sizeof(characters) - 1u, sizeof(s_out)));
    TEST_ASSERT_EQUAL_STRING(characters, s_out);
}

void test_an_invalid_prefix_byte_and_a_truncated_sequence_become_replacement_characters(void)
{
    const char broken[] = "a\xff"
                          "b\xc3";
    (void)decoded(broken, sizeof(broken) - 1u, sizeof(s_out));
    TEST_ASSERT_EQUAL_STRING("a\xef\xbf\xbd"
                             "b\xef\xbf\xbd",
                             s_out);
}

void test_each_byte_of_a_surrogate_becomes_a_replacement_character(void)
{
    const char surrogate[] = "\xed\xa0\x80"
                             "c";
    (void)decoded(surrogate, sizeof(surrogate) - 1u, sizeof(s_out));
    TEST_ASSERT_EQUAL_STRING("\xef\xbf\xbd\xef\xbf\xbd\xef\xbf\xbd"
                             "c",
                             s_out);
}

void test_a_full_line_stops_before_a_character_that_does_not_fit(void)
{
    // "ab", the euro sign's three bytes, "cd": five bytes of capacity hold four and the euro sign does not fit
    const char text[] = "ab\xe2\x82\xac"
                        "cd";
    TEST_ASSERT_FALSE(decoded(text, sizeof(text) - 1u, 5ULL));
    TEST_ASSERT_EQUAL_STRING("ab", s_out);
}

void test_a_full_line_stops_before_a_replacement_that_does_not_fit(void)
{
    // "ab", a byte that starts no character, "c": four bytes of capacity hold three and U+FFFD's three bytes do not fit
    // after "ab"
    const char text[] = "ab\xff"
                        "c";
    TEST_ASSERT_FALSE(decoded(text, sizeof(text) - 1u, 4ULL));
    TEST_ASSERT_EQUAL_STRING("ab", s_out);
}

void test_a_full_line_saves_a_character_that_fits_complete(void)
{
    const char text[] = "ab\xe2\x82\xac"
                        "cd";
    TEST_ASSERT_FALSE(decoded(text, sizeof(text) - 1u, 6ULL));
    TEST_ASSERT_EQUAL_STRING("ab\xe2\x82\xac", s_out);
}

void test_one_character_is_read_at_a_place_with_the_bytes_it_takes(void)
{
    const unsigned char text[] = "a\xc3\xa9\xff";
    unsigned int character = 0u;
    TEST_ASSERT_EQUAL_UINT64(1ULL, EMBED_CALL(cli_json_tree_length.lossy_character, CliJsonTreeLengthCfg,
                                              .text_bytes = text, .length = 4ULL, .at = 0ULL, .character = &character));
    TEST_ASSERT_EQUAL_UINT('a', character);
    TEST_ASSERT_EQUAL_UINT64(2ULL, EMBED_CALL(cli_json_tree_length.lossy_character, CliJsonTreeLengthCfg,
                                              .text_bytes = text, .length = 4ULL, .at = 1ULL, .character = &character));
    TEST_ASSERT_EQUAL_UINT(0xE9u, character);
    TEST_ASSERT_EQUAL_UINT64(1ULL, EMBED_CALL(cli_json_tree_length.lossy_character, CliJsonTreeLengthCfg,
                                              .text_bytes = text, .length = 4ULL, .at = 3ULL, .character = &character));
    TEST_ASSERT_EQUAL_UINT(0xFFFDu, character);
}

void test_bytes_are_whole_utf8_or_not(void)
{
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_json_tree_size.utf8_valid, CliJsonTreeSizeCfg, .bytes = "a\xe2\x82\xac", .size = 4ULL));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_json_tree_size.utf8_valid, CliJsonTreeSizeCfg, .bytes = "", .size = 0ULL));
    TEST_ASSERT_FALSE(
        EMBED_CALL(cli_json_tree_size.utf8_valid, CliJsonTreeSizeCfg, .bytes = "a\xe2\x82", .size = 3ULL));
    TEST_ASSERT_FALSE(
        EMBED_CALL(cli_json_tree_size.utf8_valid, CliJsonTreeSizeCfg, .bytes = "\xed\xa0\x80", .size = 3ULL));
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_json_tree[] = {
    "test_a_file_is_read_into_a_tree_and_a_missing_file_is_refused_with_why",
    "test_a_string_is_quoted_piece_by_piece_with_its_escapes_and_a_character_split_over_two_pieces",
    "test_a_string_is_quoted_with_its_escapes_past_a_words_width",
    "test_a_tree_is_stored_in_one_cell_and_pinned_back_as_it_was",
    "test_control_bytes_each_written_as_six",
    "test_empty_array",
    "test_empty_object",
    "test_json_is_written_compact_a_double_as_serde_writes_it_and_a_values_end_found",
    "test_literals_which_have_no_text",
    "test_nested_arrays_whose_nodes_have_no_text",
    "test_number_escapes_and_empty_key",
    NULL};
static const char *const s_fixture_lossy[] = {
    "test_ascii_passes_through",
    "test_a_bad_byte_past_a_run_of_whole_words_of_ascii_is_found",
    "test_two_three_and_four_byte_sequences_pass_through",
    "test_an_invalid_prefix_byte_and_a_truncated_sequence_become_replacement_characters",
    "test_each_byte_of_a_surrogate_becomes_a_replacement_character",
    "test_a_full_line_stops_before_a_character_that_does_not_fit",
    "test_a_full_line_stops_before_a_replacement_that_does_not_fit",
    "test_a_full_line_saves_a_character_that_fits_complete",
    "test_one_character_is_read_at_a_place_with_the_bytes_it_takes",
    "test_bytes_are_whole_utf8_or_not",
    NULL};

// whether the case that runs is among `cases`
static int fixture_holds(const char *const *cases)
{
    for (unsigned int at = 0u; cases[at] != NULL; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = Unity.CurrentTestName, .other = cases[at], .cap = CLI_POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

void setUp(void)
{
    if (fixture_holds(s_fixture_json_tree))
    {
        json_tree_set_up();
    }
    if (fixture_holds(s_fixture_lossy))
    {
        lossy_set_up();
    }
}

void tearDown(void)
{
    if (fixture_holds(s_fixture_json_tree))
    {
        json_tree_tear_down();
    }
    if (fixture_holds(s_fixture_lossy))
    {
        lossy_tear_down();
    }
}

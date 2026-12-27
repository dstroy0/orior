// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_command_line_bridge.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/command_line_bridge.c
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "includes/base/pool/pool.h"
#include "includes/program/command_line/command_line_internal.h"
#include "includes/text/json_tree/json_tree.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "ui/cli/src/editor/bridge.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the bridge that the test's reader gives, as JSON's text
static const char *s_bridge;
// what the command wrote to its output and to its errors, each line ended
static char s_out_text[1u << 18u];
static VerbaLinea s_out = {s_out_text, EMBED_SIZEOF(s_out_text), 0ULL};
static char s_err_text[4096];
static VerbaLinea s_err = {s_err_text, EMBED_SIZEOF(s_err_text), 0ULL};

static unsigned int bridge_given(const CliBridgeCfg *args)
{
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    return EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = args->json,
                      .text = s_bridge, .size = CLI_UNITY_LENGTH(s_bridge), .nodes_more = 0u, .text_more = 0ULL,
                      .err_msg = &err_msg, .owner = g_command_line_owner);
}

static void out_given(const CommandLineCommandLineCtx *args)
{
    mmgr_line_put(&s_out, args->text);
    mmgr_line_ch(&s_out, '\n');
    (void)mmgr_line_finish(&s_out);
}

static void err_given(const CommandLineCommandLineCtx *args)
{
    mmgr_line_put(&s_err, args->text);
    mmgr_line_ch(&s_err, '\n');
    (void)mmgr_line_finish(&s_err);
}

static void out_line_given(const CommandLineTextSizeCtx *args)
{
    mmgr_line_put_n(&s_out, args->text, args->size);
    mmgr_line_ch(&s_out, '\n');
    (void)mmgr_line_finish(&s_out);
}

static const CliBridgeNs s_test_bridge = {.read = bridge_given};
static CommandLineNsTable s_test_command_line;
static CommandLineTextSizeNs s_test_text_size;

// the source compiled here, with the test's bridge and output
#define cli_bridge s_test_bridge
#define command_line_internal s_test_command_line
#define command_line_text_size_internal s_test_text_size
#include "ui/cli/src/command_line/command_line_bridge.c"
#undef cli_bridge
#undef command_line_internal
#undef command_line_text_size_internal

// the bridge of the cases: a key with each kind of pair, a key with none and one with an empty list. Then the maps and
// the rulesets that name the first
#define TEST_BRIDGE                                                                                                    \
    "{\"klq\": {\"path\": \"a.klq\", \"keys\": {\"alpha\": {\"line\": 4, \"pairs\": [{\"first\": \"x\", \"second\": "  \
    "\"y\", \"verdict\": {\"word\": \"open\", \"rest\": \"because \"}, \"line\": 12e1, \"notes\": [{\"word\": "        \
    "\"note\", \"rest\": \"r\"}]}, {\"verdict\": {\"word\": \"closed\"}, \"line\": \"x\", \"notes\": 7}, "             \
    "{\"verdict\": "                                                                                                   \
    "7}, {\"verdict\": {\"word\": \"other\"}}]}, \"b\": {}, \"gamma\": {\"pairs\": []}}}, \"maps\": [{\"language\": "  \
    "\"c\", \"path\": \"m.klm\", \"names\": {\"alpha\": {\"key\": \"\", \"line\": 2, \"type\": {\"rest\": \"int\"}, "  \
    "\"breaks\": [{\"rest\": \"x\"}, {\"rest\": \"y\"}]}, \"al\": {\"key\": \"alpha\", \"line\": 3, \"type\": 7}, "    \
    "\"zzz\": {\"key\": \"other\"}, \"alpha2\": {\"key\": \"alpha2\"}}}, {\"language\": \"py\", \"names\": 7}, "       \
    "{\"names\": {\"alpha\": {\"key\": \"alpha\"}}}], \"rulesets\": [{\"path\": \"r/one.rules\", \"entries\": "        \
    "{\"alpha\": [{\"type\": \"t\", \"line\": 1}, {\"type\": \"u\"}]}}, {\"path\": \"plain.rules\", \"entries\": "     \
    "{\"alpha\": [{\"type\": \"v\"}]}}, {\"path\": \"x\", \"entries\": {\"beta\": []}}, {\"path\": \"y\"}, "           \
    "{\"path\": \"z\", \"entries\": {\"alpha\": 7}}]}"

// the bridge shown for `word`, EMBED_NULL for none: the command's code
static int shown(const char *word)
{
    s_out.at = 0ULL;
    s_out_text[0] = '\0';
    s_err.at = 0ULL;
    s_err_text[0] = '\0';
    return command_line_bridge_words(&(CommandLineWordCtx){.word_text = word, .root = "/tree", .menu = 0u});
}

void setUp(void)
{
    cli_unity_begun();
    s_bridge = TEST_BRIDGE;
    s_test_command_line = command_line_internal;
    s_test_command_line.out = out_given;
    s_test_command_line.err = err_given;
    s_test_text_size = command_line_text_size_internal;
    s_test_text_size.out_line = out_line_given;
}

void tearDown(void)
{
    cli_unity_pool_emptied();
}

void test_a_bridge_with_no_klq_says_where_it_looks(void)
{
    s_bridge = "{}";
    TEST_ASSERT_EQUAL_INT(NO_CODE, shown(EMBED_NULL));
    CLI_TEST_ASSERT_CONTAINS(CLI_BRIDGE_DIR, s_err_text);
    s_bridge = "[]";
    TEST_ASSERT_EQUAL_INT(NO_CODE, shown("alpha"));
}

void test_each_key_is_listed_with_its_pairs_counted_and_padded_to_the_longest(void)
{
    TEST_ASSERT_EQUAL_INT(0, shown(EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("alpha  4 pairs, 1 open, 1 closed\nb\ngamma\n", s_out_text);
}

void test_a_word_that_names_no_key_lists_the_keys_that_contain_it(void)
{
    TEST_ASSERT_EQUAL_INT(0, shown("AM"));
    TEST_ASSERT_EQUAL_STRING("gamma\n", s_out_text);
    TEST_ASSERT_EQUAL_INT(NO_CODE, shown("zz"));
    CLI_TEST_ASSERT_CONTAINS(command_line_message("command-line-bridge.no-key-contains-word"), s_err_text);
}

void test_keys_that_are_no_object_list_nothing(void)
{
    s_bridge = "{\"klq\": {\"keys\": 7}}";
    TEST_ASSERT_EQUAL_INT(NO_CODE, shown(EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("", s_out_text);
}

void test_a_key_named_whole_shows_its_pairs_maps_and_rulesets_each_with_its_place(void)
{
    TEST_ASSERT_EQUAL_INT(0, shown("alpha"));
    CLI_TEST_ASSERT_CONTAINS("alpha  a.klq:5\n", s_out_text);
    // a line of 12e1 reads as 12, its digits up to the first that is not one
    CLI_TEST_ASSERT_CONTAINS("  x ~ y  open because  a.klq:13\n    note r\n", s_out_text);
    CLI_TEST_ASSERT_CONTAINS("   ~   closed  a.klq:1\n", s_out_text);
    CLI_TEST_ASSERT_CONTAINS("maps\n  c  alpha  int  breaks x  breaks y  m.klm:3\n", s_out_text);
    CLI_TEST_ASSERT_CONTAINS("  c  al -> alpha  m.klm:4\n", s_out_text);
    CLI_TEST_ASSERT_NOT_CONTAINS("zzz", s_out_text);
    CLI_TEST_ASSERT_NOT_CONTAINS("alpha2", s_out_text);
    CLI_TEST_ASSERT_CONTAINS("    alpha  :1\n", s_out_text);
    CLI_TEST_ASSERT_CONTAINS("rulesets\n  one.rules  t  r/one.rules:2\n  one.rules  u  r/one.rules:1\n", s_out_text);
    CLI_TEST_ASSERT_CONTAINS("  plain.rules  v  plain.rules:1\n", s_out_text);
}

void test_a_key_with_no_pairs_says_so_and_names_no_maps_or_rulesets_it_has_none_of(void)
{
    TEST_ASSERT_EQUAL_INT(0, shown("b"));
    CLI_TEST_ASSERT_CONTAINS(command_line_message("command-line-bridge.no-pairs"), s_out_text);
    CLI_TEST_ASSERT_NOT_CONTAINS("maps", s_out_text);
    CLI_TEST_ASSERT_NOT_CONTAINS("rulesets", s_out_text);
    TEST_ASSERT_EQUAL_INT(0, shown("gamma"));
    CLI_TEST_ASSERT_CONTAINS(command_line_message("command-line-bridge.no-pairs"), s_out_text);
}

void test_a_line_past_its_buffer_is_written_empty(void)
{
    static char s_big[1u << 18u];
    static char s_long[(1u << 16u) + 16u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'w', .bytes = EMBED_SIZEOF(s_long) - 1u});
    s_long[EMBED_SIZEOF(s_long) - 1u] = '\0';
    VerbaLinea line = {s_big, EMBED_SIZEOF(s_big), 0ULL};
    mmgr_line_put(&line, "{\"klq\": {\"path\": \"a.klq\", \"keys\": {\"k\": {\"pairs\": [{\"first\": \"");
    mmgr_line_put(&line, s_long);
    mmgr_line_put(&line, "\", \"verdict\": {\"word\": \"");
    mmgr_line_put_n(&line, s_long, 5000ULL);
    mmgr_line_put(&line, "\"}}]}}}, \"maps\": [{\"language\": \"");
    mmgr_line_put(&line, s_long);
    mmgr_line_put(&line, "\", \"names\": {\"k\": {}}}]}");
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_line_finish(&line));
    s_bridge = s_big;
    TEST_ASSERT_EQUAL_INT(0, shown("k"));
    CLI_TEST_ASSERT_CONTAINS("k  a.klq:1\n\nmaps\n\n", s_out_text);
}

void test_a_ruleset_line_past_its_buffer_is_written_empty(void)
{
    static char s_big[(1u << 17u) + 512u];
    static char s_long[(1u << 16u) + 16u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 't', .bytes = EMBED_SIZEOF(s_long) - 1u});
    s_long[EMBED_SIZEOF(s_long) - 1u] = '\0';
    VerbaLinea line = {s_big, EMBED_SIZEOF(s_big), 0ULL};
    mmgr_line_put(
        &line,
        "{\"klq\": {\"keys\": {\"k\": {}}}, \"rulesets\": [{\"path\": \"r\", \"entries\": {\"k\": [{\"type\": \"");
    mmgr_line_put(&line, s_long);
    mmgr_line_put(&line, "\"}]}}]}");
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_line_finish(&line));
    s_bridge = s_big;
    TEST_ASSERT_EQUAL_INT(0, shown("k"));
    CLI_TEST_ASSERT_CONTAINS("rulesets\n\n", s_out_text);
}

void test_a_bridge_whose_cell_the_pool_refuses_says_so(void)
{
    cli_unity_pool_filled(g_command_line_owner);
    TEST_ASSERT_EQUAL_INT(NO_CODE, shown(EMBED_NULL));
    cli_unity_pool_emptied();
    CLI_TEST_ASSERT_CONTAINS(command_line_message("command-line-bridge.not-enough-memory-show"), s_err_text);
}

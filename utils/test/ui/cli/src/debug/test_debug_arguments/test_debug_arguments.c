// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_debug_arguments.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/debug/debug_arguments.c
//
// Its cases come from the first suite test_debug.
//
// test_debug.c: the checks read a function's bytecode with its lines. The machine's list of processes gives each one
// with the line that it started with. Launch arguments read the program and the folder, and a frame counts its line
// from zero. Breakpoints carry their conditions, counts and messages, and memory comes as base64. A step sets
// debugpy's rules and lldb's patterns, and C, Rust and Python each have a debugger
#include "ui/cli/src/debug/debug_internal.h"
#include "ui/cli/src/debug/debug_start.h"
#include "ui/cli/src/debug/profile.h"
#include "ui/cli/src/runs/runner.h"
#include "ui/cli/src/tests/test_runs.h"
#include "ui/cli/src/toolchains/toolchains.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_out[1u << 20u];

static CliJson s_step_tree;

static CliJsonNode s_to_nodes[1024];

static char s_to_text[1u << 14u];

// `text` read into the step tree, in a cell sized to it with room for the arguments that a case adds. The call
// releases the tree before it, and gives the root
static unsigned int step_tree_read(const char *text)
{
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    g_platform_guard->buf_release(s_step_tree.node, mmgr_owner_of_buf(platform_pool_series(), s_step_tree.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&s_step_tree),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    return EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg, .json = &s_step_tree,
                      .text = text, .size = CLI_UNITY_LENGTH(text), .nodes_more = 64u, .text_more = 4096ULL,
                      .err_msg = &err_msg, .owner = g_checks_owner);
}

// node `node` of `json` written compact, its keys in order, into s_out
static const char *node_written(const CliJson *json, unsigned int node)
{
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    EMBED_CALL(cli_json_tree_node_out.json_write, CliJsonTreeNodeOutCfg, .json_read = json, .node = node, .out = &out,
               .indent = 0u, .sorted = 1);
    (void)mmgr_line_finish(&out);
    return s_out;
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_launch_arguments_read_the_program_and_the_folder(void)
{
    static const char *const s_names[3] = {"program", "path", "root"};
    static const char *const s_withs[3] = {"a.exe", "a.c", "/t"};
    CliJson to;
    unsigned int read = CLI_JSON_NONE;
    const CliJson *const json = cli_unity_parsed(
        "{\"program\":\"{program}\",\"cwd\":\"{root}\",\"args\":[],\"deep\":{\"file\":\"{path}\"}}", 73ULL, &read);
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &to,
               .node_json_node_pointer = s_to_nodes, .nodes_max = 1024u, .text_out = s_to_text,
               .text_max = sizeof(s_to_text));
    const unsigned int filled =
        EMBED_CALL(cli_debug_json_internal.fill, CliDebugJsonCtx, .to = &to, .json = json, .from = read,
                   .names = s_names, .withs = s_withs, .count = 3u, .numbered = 0);
    TEST_ASSERT_EQUAL_STRING("{\"args\":[],\"cwd\":\"/t\",\"deep\":{\"file\":\"a.c\"},\"program\":\"a.exe\"}",
                             node_written(&to, filled));
}

void test_a_number_filled_in_is_a_number(void)
{
    static const char *const s_pid[1] = {"pid"};
    static const char *const s_number[1] = {"412"};
    CliJson to;
    unsigned int read = CLI_JSON_NONE;
    const CliJson *const json = cli_unity_parsed("{\"processId\":\"{pid}\"}", 21ULL, &read);
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &to,
               .node_json_node_pointer = s_to_nodes, .nodes_max = 1024u, .text_out = s_to_text,
               .text_max = sizeof(s_to_text));
    const unsigned int filled = EMBED_CALL(cli_debug_json_internal.fill, CliDebugJsonCtx, .to = &to, .json = json,
                                           .from = read, .names = s_pid, .withs = s_number, .count = 1u, .numbered = 1);
    TEST_ASSERT_EQUAL_STRING("{\"processId\":412}", node_written(&to, filled));
}

void test_breakpoints_retain_their_conditions_counts_and_messages(void)
{
    static const char s_sent[] = "[{\"line\":4},{\"line\":9,\"condition\":\"x > 2\",\"hits\":\">= 3\",\"log\":\"\"},{"
                                 "\"line\":11,\"log\":\"x is {x}\"}]";
    unsigned int read = CLI_JSON_NONE;
    const CliJson *const json = cli_unity_parsed(s_sent, sizeof(s_sent) - 1u, &read);
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    EMBED_CALL(cli_debug_session_internal.breakpoints_write, CliDebugSessionCtx, .json = json, .breakpoints = read,
               .out = &out);
    CLI_TEST_ASSERT_TEXT("[{\"line\":5},{\"line\":10,\"condition\":\"x > 2\",\"hitCondition\":\">= 3\"},{\"line\":12,"
                         "\"logMessage\":\"x is {x}\"}]",
                         s_out, out.at);
}

void test_a_session_accepts_the_files_of_its_language(void)
{
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_debug_file_internal.allocs, CliDebugFileCtx, .language = "python", .file = "a/b.py"));
    TEST_ASSERT_FALSE(
        EMBED_CALL(cli_debug_file_internal.allocs, CliDebugFileCtx, .language = "python", .file = "a/b.c"));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_debug_file_internal.allocs, CliDebugFileCtx, .language = "c", .file = "a/b.c"));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_debug_file_internal.allocs, CliDebugFileCtx, .language = "rust", .file = "x.py"));
}

void test_memory_comes_as_base64(void)
{
    unsigned char bytes[16];
    TEST_ASSERT_EQUAL_UINT64(5ULL, EMBED_CALL(cli_debug_text_internal.base64, CliDebugTextCtx, .text = "SGVsbG8=",
                                              .size = 8ULL, .out_bytes = bytes, .capacity = sizeof(bytes)));
    TEST_ASSERT_EQUAL_MEMORY("Hello", bytes, 5u);
}

void test_every_byte_of_memory_comes_through_base64(void)
{
    static const unsigned char s_requested[4] = {0u, 1u, 2u, 255u};
    unsigned char bytes[16];
    TEST_ASSERT_EQUAL_UINT64(4ULL, EMBED_CALL(cli_debug_text_internal.base64, CliDebugTextCtx, .text = "AAEC/w==",
                                              .size = 8ULL, .out_bytes = bytes, .capacity = sizeof(bytes)));
    TEST_ASSERT_EQUAL_MEMORY(s_requested, bytes, 4u);
}

void test_debugpy_steps_only_in_the_users_code(void)
{
    static const char s_python[] = "{\"mine_only\":true,\"skip\":[\"requests\",\"**/vendor/**\"]}";
    unsigned int read = CLI_JSON_NONE;
    const CliJson *const json = cli_unity_parsed(s_python, sizeof(s_python) - 1u, &read);
    const unsigned int arguments = step_tree_read("{\"program\":\"a.py\"}");
    EMBED_CALL(cli_debug_json_language_internal.step_arguments, CliDebugJsonLanguageCtx, .language = "python",
               .json = json, .stepping = read, .to = &s_step_tree, .arguments = arguments);
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = &s_step_tree,
                   .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &s_step_tree,
                                      .object = arguments, .name = "justMyCode"),
                   .type = CFG_JSON_TRUE));
}

void test_debugpy_skips_a_module_or_a_path(void)
{
    static const char s_python[] = "{\"mine_only\":true,\"skip\":[\"requests\",\"**/vendor/**\"]}";
    unsigned int read = CLI_JSON_NONE;
    const CliJson *const json = cli_unity_parsed(s_python, sizeof(s_python) - 1u, &read);
    const unsigned int arguments = step_tree_read("{\"program\":\"a.py\"}");
    EMBED_CALL(cli_debug_json_language_internal.step_arguments, CliDebugJsonLanguageCtx, .language = "python",
               .json = json, .stepping = read, .to = &s_step_tree, .arguments = arguments);
    TEST_ASSERT_EQUAL_STRING(
        "[{\"include\":false,\"module\":\"requests\"},{\"include\":false,\"path\":\"**/vendor/**\"}]",
        node_written(&s_step_tree, EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                              .json_read = &s_step_tree, .object = arguments, .name = "rules")));
}

void test_lldb_avoids_the_patterns_it_is_sent(void)
{
    static const char s_native[] = "{\"mine_only\":false,\"skip\":[\"^std::\",\"^boost::\"]}";
    unsigned int read = CLI_JSON_NONE;
    const CliJson *const json = cli_unity_parsed(s_native, sizeof(s_native) - 1u, &read);
    const unsigned int arguments = step_tree_read("{\"program\":\"a.exe\",\"initCommands\":[\"x\"]}");
    EMBED_CALL(cli_debug_json_language_internal.step_arguments, CliDebugJsonLanguageCtx, .language = "c", .json = json,
               .stepping = read, .to = &s_step_tree, .arguments = arguments);
    TEST_ASSERT_EQUAL_STRING(
        "[\"x\",\"settings set target.process.thread.step-avoid-regexp ^std::|^boost::\"]",
        node_written(&s_step_tree, EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                              .json_read = &s_step_tree, .object = arguments, .name = "initCommands")));
}

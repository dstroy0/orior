// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_debug_bytecode.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/debug/debug_bytecode.c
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

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_functions_bytecode_is_read_with_its_name_and_lines(void)
{
    static const char s_area[] = "x = 1\n\n\ndef area(width, height):\n    return width * height\n";
    char dir[CLI_PATH_MAX_LEN];
    char file[CLI_PATH_MAX_LEN];
    char python[CLI_PATH_MAX_LEN];
    char why[1024];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    cli_unity_folder("debug_bytecode", dir);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = dir, .relative = "a.py", .joined = file);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = file,
                                .bytes = s_area, .size = sizeof(s_area) - 1u));
    EMBED_CALL(cli_runner_name.python, CliRunnerNameCfg, .path = python);
    const char *const version[3] = {python, "--version", NULL};
    CliRunResult *const run_result = cli_run_result_alloc();
    const int has_python = EMBED_CALL(cli_words_internal.run, CliWordsCtx, .words = version, .folder = NULL,
                                      .settings = NULL, .count = 0u, .run_result = run_result, .err_msg = &err_msg) &&
                           (run_result->code == 0LL);
    EMBED_CALL(cli_words_internal.run_result_free, CliWordsCtx, .run_result = run_result);
    if (!has_python)
    {
        TEST_IGNORE_MESSAGE("no Python to compile the function with");
    }
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    err_msg.at = 0ULL;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_debug_root_out.bytecode, CliDebugRootOutCfg, .root = dir, .path = file, .line = 4u,
                                .out = &out, .err_msg = &err_msg));
    unsigned int read = CLI_JSON_NONE;
    const CliJson *const json = cli_unity_parsed(s_out, out.at, &read);
    TEST_ASSERT_EQUAL_STRING(
        "area", EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = json,
                           .node = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                              .json_read = json, .array = read, .index = 0u),
                           .length_pointer = NULL));
    const unsigned int instructions = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                                 .json_read = json, .array = read, .index = 1u);
    int found = 0;
    for (unsigned int at = 0u;
         !found && (EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg, .json_read = json,
                               .array = instructions, .index = at) != CLI_JSON_NONE);
         at += 1u)
    {
        const unsigned int one = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                            .json_read = json, .array = instructions, .index = at);
        const unsigned int line = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                             .object = one, .name = "line");
        found = cellul.starts(&(CatenaFinitaCfg){
                    .src = cli_unity_member_text(one, "text"), .other = "BINARY_OP", .cap = CLI_POOL_BYTES}) &&
                (line != CLI_JSON_NONE) && (json->node[line].length == 1ULL) &&
                (json->text[json->node[line].text] == '4');
    }
    TEST_ASSERT_TRUE(found);
}

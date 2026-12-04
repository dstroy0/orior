// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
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
static int s_processes_run_result;
static int s_process_started;
static int s_own_listing;
static int s_child_listing;
static char s_child_line[4096];
static unsigned long long s_in_use_before;
static unsigned long long s_in_use_after;
static unsigned long long s_high_water;
static unsigned long long s_list_consumed;

// `text` read into the step tree, in a cell sized to it with room for the arguments that a case adds. The call
// releases the tree before it, and gives the root
static unsigned int step_tree_read(const char *text)
{
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    g_platform_guard->persistent_buf_release(s_step_tree.node,
                                        mmgr_owner_of_buf(platform_pool_series(), s_step_tree.node));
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

// the word of the line that the child starts with
#if defined(_WIN32)
static const char s_expected[] = "127.0.0.1";
#else
static const char s_expected[] = "3";
#endif

// whether the list of processes holds `pid` with a line that it started with. Its line goes into s_child_line, and a
// flag records whether the list holds this process
static int process_listing(unsigned long long pid)
{
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    EMBED_CALL(cli_debug_out_err_msg_id_step.processes, CliDebugOutErrMsgIdStepCfg, .out = &out);
    unsigned int read = CLI_JSON_NONE;
    const CliJson *const json = cli_unity_parsed(s_out, out.at, &read);
    s_child_line[0] = '\0';
    int found = 0;
    for (unsigned int at = 0u; EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                          .json_read = json, .array = read, .index = at) != CLI_JSON_NONE;
         at += 1u)
    {
        const unsigned int one = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                            .json_read = json, .array = read, .index = at);
        const unsigned int number = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                               .json_read = json, .object = one, .name = "pid");
        unsigned long long value = 0ULL;
        for (unsigned long long digit = 0ULL; (number != CLI_JSON_NONE) && (digit < json->node[number].length);
             digit += 1ULL)
        {
            // a digit's value is below 10
            value = (value * 10ULL) + (unsigned long long)(json->text[json->node[number].text + digit] - '0');
        }
        s_own_listing = s_own_listing || (value == cli_process_own());
        if (value == pid)
        {
            const char *const command = cli_unity_member_text(one, "command");
            memor.cpy(&(MemoriaCfg){.dst = s_child_line, .src = command, .bytes = CLI_UNITY_LENGTH(command) + 1u});
            found = 1;
        }
    }
    return found && (s_child_line[0] != '\0');
}

// a child process started and listed, what the list reported recorded, once for the process
static void processes_run_result(void)
{
#if defined(_WIN32)
    const char *const words[8] = {"cmd", "/c", "ping", "-n", "4", "127.0.0.1", ">NUL", NULL};
#else
    const char *const words[3] = {"sleep", "3", NULL};
#endif
    PlatformProgram child;
    char why[1024];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (s_processes_run_result)
    {
        return;
    }
    s_processes_run_result = 1;
    s_process_started =
        EMBED_CALL(cli_words_err_msg_internal.spawn, CliWordsErrMsgCtx, .spawned = &child, .words = words,
                   .folder = NULL, .settings = NULL, .count = 0u, .detached = 1, .err_msg = &err_msg);
    if (!s_process_started)
    {
        return;
    }
    s_in_use_before = mmgr_owner_in_use(g_cli_debug_processes_owner);
    const unsigned long long began = cli_clock_milliseconds();
    s_child_listing = process_listing(child.id);
    s_list_consumed = cli_clock_milliseconds() - began;
    s_in_use_after = mmgr_owner_in_use(g_cli_debug_processes_owner);
    s_high_water = mmgr_owner_hw(g_cli_debug_processes_owner);
    // On Linux a process shows its parent's line until it starts its program, and its own line an instant after. The
    // loop reads the list again until the child's own line shows
    for (unsigned int tries = 0u;
         (!s_child_listing ||
          (cellul.find(&(CatenaFinitaCfg){
               .src = s_child_line, .cap = CLI_POOL_BYTES, .other = s_expected, .other_cap = CLI_POOL_BYTES}) ==
           NULL)) &&
         (tries < 40u);
         tries += 1u)
    {
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 25u);
        s_child_listing = process_listing(child.id);
    }
    EMBED_CALL(cli_id_internal.spawn_tree_end, CliIdCtx, .id_u64 = child.id);
    (void)EMBED_CALL(cli_spawned_internal.spawn_wait, CliSpawnedCtx, .spawned = &child);
    EMBED_CALL(cli_spawned_internal.spawn_close, CliSpawnedCtx, .spawned = &child);
}

// a session's place with 100 breakpoints and a start planned on it
static CliDebugSession *position_planned(void)
{
    static const char s_start[] = "{\"type\":\"record\",\"path\":\"x.py\"}";
    static CliDebugPlan s_plan;
    CliDebugSession *const place = cli_debug_position();
    TEST_ASSERT_NOT_NULL(place);
    for (long long number = 0LL; number < 100LL; number += 1LL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = place->positioned_cell,
                                .offset = (unsigned long long)place->positioned_count * sizeof(number),
                                .src = &number,
                                .bytes = sizeof(number)});
        place->positioned_count += 1u;
    }
    unsigned int read = CLI_JSON_NONE;
    const CliJson *const json = cli_unity_parsed(s_start, sizeof(s_start) - 1u, &read);
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    (void)EMBED_CALL(cli_debug_start_table.debug_plan, CliDebugStartCfg, .place = place, .root = ".", .json = json,
                     .start = read, .options = CLI_JSON_NONE, .plan = &s_plan, .err_msg = &err_msg);
    return place;
}

// `place` freed under the debugger's lock
static void position_freed(CliDebugSession *place)
{
    EMBED_CALL(cli_debug_session_err_msg_internal.lists_released, CliDebugSessionErrMsgCtx, .session = place);
    cli_json_stored_release(&(CliJsonStoredCfg){.stored = &place->start});
    place->reserved = 0;
}

// whether a tool of the manifest debugs `language`, or builds `type`
static int tool_has(const CliJson *json, unsigned int manifest, const char *language, const char *type)
{
    for (unsigned int tool = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json,
                                        .node = manifest, .type = CFG_JSON_ARRAY)
                                 ? json->node[manifest].first
                                 : CLI_JSON_NONE;
         tool != CLI_JSON_NONE; tool = json->node[tool].next)
    {
        if (type != NULL)
        {
            if (EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                           .object = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                .json_read = json, .object = tool, .name = "builds"),
                           .name = type) != CLI_JSON_NONE)
            {
                return 1;
            }
            continue;
        }
        const unsigned int languages =
            EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                       .object = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                            .object = tool, .name = "debugger"),
                       .name = "languages");
        for (unsigned int at = 0u; EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                              .json_read = json, .array = languages, .index = at) != CLI_JSON_NONE;
             at += 1u)
        {
            const char *const one =
                EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = json,
                           .node = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                              .json_read = json, .array = languages, .index = at),
                           .length_pointer = NULL);
            if ((one != NULL) && cellul.eq(&(CatenaFinitaCfg){.src = one, .other = language, .cap = CLI_POOL_BYTES}))
            {
                return 1;
            }
        }
    }
    return 0;
}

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

void test_the_machines_processes_are_listing_with_the_lines_they_started_with(void)
{
    processes_run_result();
    TEST_ASSERT_TRUE(s_process_started);
    TEST_ASSERT_TRUE(s_child_listing);
    CLI_TEST_ASSERT_CONTAINS(s_expected, s_child_line);
}

void test_this_process_is_not_listing(void)
{
    processes_run_result();
    TEST_ASSERT_FALSE(s_own_listing);
}

void test_the_processes_are_listing_in_their_own_cells_released_once_written(void)
{
    processes_run_result();
    TEST_ASSERT_EQUAL_UINT64(s_in_use_before, s_in_use_after);
    TEST_ASSERT_GREATER_THAN_UINT64(0ULL, s_high_water);
}

void test_the_list_is_quick_enough_for_a_picker(void)
{
    processes_run_result();
    TEST_ASSERT_LESS_THAN_UINT64(2000ULL, s_list_consumed);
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

void test_a_frame_counts_its_line_from_zero(void)
{
    static const char s_frame[] = "{\"id\":7,\"name\":\"main\",\"source\":{\"path\":\"/t/a.c\"},\"line\":6,\"column\":"
                                  "13,\"instructionPointerReference\":\"0x1000\"}";
    unsigned int read = CLI_JSON_NONE;
    const CliJson *const json = cli_unity_parsed(s_frame, sizeof(s_frame) - 1u, &read);
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    EMBED_CALL(cli_debug_out_internal.frame_write, CliDebugOutCtx, .json = json, .frame = read, .named = NULL,
               .context = NULL, .out = &out);
    CLI_TEST_ASSERT_TEXT("{\"id\":7,\"name\":\"main\",\"path\":\"/t/a.c\",\"line\":5,\"col\":12,\"ip\":\"0x1000\"}",
                         s_out, out.at);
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

void test_a_positions_breakpoints_are_in_one_cell_of_the_max_it_accepts(void)
{
    CliDebugSession *const place = position_planned();
    TEST_ASSERT_EQUAL_UINT(100u, place->positioned_count);
    TEST_ASSERT_EQUAL_UINT(CLI_DEBUG_POSITIONED, place->positioned_capacity);
    long long placed = 0LL;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = place->positioned_cell, .offset = 99ULL * sizeof(placed), .dst = &placed, .bytes = sizeof(placed)});
    TEST_ASSERT_EQUAL_INT64(99LL, placed);
    position_freed(place);
}

void test_a_positions_start_is_a_tree_of_its_own(void)
{
    CliDebugSession *const place = position_planned();
    TEST_ASSERT_NOT_NULL(place->start.cell);
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_owner_in_use(g_cli_debug_owner));
    position_freed(place);
}

void test_all_of_a_position_is_released_as_it_is_freed(void)
{
    CliDebugSession *const place = position_planned();
    position_freed(place);
    TEST_ASSERT_FALSE(place->reserved);
    TEST_ASSERT_NULL(place->positioned_cell);
    TEST_ASSERT_NULL(place->start.cell);
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_cli_debug_owner));
}

void test_c_rust_and_python_each_have_a_debugger(void)
{
    CliJson json;
    const unsigned int manifest = EMBED_CALL(cli_toolchains_json_nodes_more.manifest, CliToolchainsJsonNodesMoreCfg,
                                             .json_out = &json, .nodes_more = 0u, .text_more = 0ULL);
    const int c_debugger = tool_has(&json, manifest, "c", NULL);
    const int rust_debugger = tool_has(&json, manifest, "rust", NULL);
    const int python_debugger = tool_has(&json, manifest, "python", NULL);
    g_platform_guard->persistent_buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    TEST_ASSERT_TRUE(c_debugger);
    TEST_ASSERT_TRUE(rust_debugger);
    TEST_ASSERT_TRUE(python_debugger);
}

void test_c_and_rust_have_a_build_and_python_does_not(void)
{
    CliJson json;
    const unsigned int manifest = EMBED_CALL(cli_toolchains_json_nodes_more.manifest, CliToolchainsJsonNodesMoreCfg,
                                             .json_out = &json, .nodes_more = 0u, .text_more = 0ULL);
    const int c_build = tool_has(&json, manifest, NULL, "c.c");
    const int rust_build = tool_has(&json, manifest, NULL, "rust");
    const int python_build = tool_has(&json, manifest, NULL, "python");
    g_platform_guard->persistent_buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    TEST_ASSERT_TRUE(c_build);
    TEST_ASSERT_TRUE(rust_build);
    TEST_ASSERT_FALSE(python_build);
}

// the reports of a profile, each after the last, and the wake that each report moves
static char s_profile_reports[1u << 16u];
static unsigned long long s_profile_reports_at;
static CliWake s_profile_wake = CLI_WAKE_INIT;

// The reports as the profile gives them: a ticket ring of embedded_types over its places, behind its turnstiles, as
// profile_pane.c holds them. The reader of the output and the reader of the errors each push a report's cell under the
// next ticket. The test alone pops them in order, and it alone reads and writes the next ticket that it pops
#define PROFILE_REPORTS_SHIFT 8u
static EmbedTicketRingSlot s_profile_report_slots[1u << PROFILE_REPORTS_SHIFT];
static EmbedTicketRing s_profile_report_ring = {.mask = (1u << PROFILE_REPORTS_SHIFT) - 1u,
                                                .slots = s_profile_report_slots};
static EmbedTurnstiles s_profile_report_turnstiles;
static embed_atomic_u32 s_profile_report_ticket;
static embed_u32 s_profile_report_taken;
static CliWake s_profile_room_wake = CLI_WAKE_INIT;

// A report of the profile, its size and then its text, in a movable cell of its own. The reader's thread pushes it on
// the ring under the next ticket. The reader waits while the place of the ticket holds the ticket of one lap before.
// Then the test wakes. The code passes over a report that the cells cannot meet
static void profile_reported(const CliEachJsonSizeCfg *args)
{
    const unsigned long long size = args->size;
    const unsigned long long bytes = sizeof(size) + size;
    const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(bytes, g_checks_owner);
    const int written =
        (cell != NULL) &&
        g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .src = &size, .bytes = sizeof(size)}) &&
        ((size == 0ULL) || g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                               .cell = cell, .offset = sizeof(size), .src = args->json, .bytes = size}));
    if (!written)
    {
        (void)g_platform_guard->movable_buf_release(cell, g_checks_owner);
        return;
    }
    const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&s_profile_report_ticket, 1u);
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_profile_room_wake);
        if (cli_ticket_room(&s_profile_report_ring, ticket))
        {
            break;
        }
        EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_profile_room_wake, .seen = seen);
    }
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, cli_ticket_epoch(), ticket);
    // Explicit cast carries the token of the cell as the place that the passes enter at, and as the job of the place
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)cell;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &s_profile_report_turnstiles, address,
                     &s_profile_report_ring, stamp, &found);
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &s_profile_report_turnstiles, address,
                     &s_profile_report_ring, stamp, (void *)(embed_word)cell, &found);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_profile_wake);
}

// Each report on the ring popped in order and put after the reports so far, each on a line. Its cell goes back, and
// the ring releases its place
static void profile_reports_read(void)
{
    embed_word stamp = 0u;
    while (cli_ticket_pushed(&s_profile_report_ring, s_profile_report_taken, &stamp))
    {
        // Explicit cast carries the address of a local of this thread as the place that the passes enter at
        const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&stamp;
        void *popped = NULL;
        embed_u64 found = 0u;
        (void)EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &s_profile_report_turnstiles, address,
                         &s_profile_report_ring, stamp, &popped, &found);
        (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg,
                         &s_profile_report_turnstiles, &s_profile_report_ring, stamp, &found);
        s_profile_report_taken += 1u;
        // the reader that waits for the room of its place
        EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_profile_room_wake);
        // Explicit cast reads the job of the place as the token of the cell that the reader pushed
        const CarcerMovableEntry *const cell = (const CarcerMovableEntry *)popped;
        unsigned long long size = 0ULL;
        const unsigned long long room = sizeof(s_profile_reports) - 1ULL - s_profile_reports_at;
        if ((cell != NULL) &&
            g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .dst = &size, .bytes = sizeof(size)}) &&
            (size < room) &&
            ((size == 0ULL) || g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = cell, .offset = sizeof(size), .dst = s_profile_reports + s_profile_reports_at, .bytes = size})))
        {
            s_profile_reports_at += size;
            s_profile_reports[s_profile_reports_at] = '\n';
            s_profile_reports_at += 1ULL;
        }
        (void)g_platform_guard->movable_buf_release(cell, g_checks_owner);
    }
}

void test_a_profile_reports_what_the_program_wrote_and_then_its_end(void)
{
    char python[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(cli_test_runs.test_python, CliTestRunsCfg, .python = python))
    {
        TEST_IGNORE_MESSAGE("no Python on this machine");
    }
    char dir[CLI_PATH_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    cli_unity_folder("debug_profile", dir);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = dir, .relative = "said.py", .joined = path);
    static const char s_program[] = "import sys\nprint('out here')\nprint('err here', file=sys.stderr)\n";
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                .bytes = s_program, .size = CLI_UNITY_LENGTH(s_program)));
    s_profile_reports_at = 0ULL;
    char why[512];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_profile.start, CliProfileCfg, .root = dir, .file = path, .remote = NULL,
                                .sink = (CliJsonSink){profile_reported, NULL}, .err_msg = &err_msg));
    // the end comes after both readers of the program ended, the reader of its errors waited on its ticket
    const unsigned long long until = cli_clock_milliseconds() + 60000ULL;
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_profile_wake);
        profile_reports_read();
        s_profile_reports[s_profile_reports_at] = '\0';
        const unsigned long long now = cli_clock_milliseconds();
        if ((cellul.find(&(CatenaFinitaCfg){.src = s_profile_reports,
                                            .cap = sizeof(s_profile_reports),
                                            .other = "\"type\":\"done\"",
                                            .other_cap = CLI_POOL_BYTES}) != NULL) ||
            (now >= until))
        {
            break;
        }
        (void)EMBED_CALL(cli_wake_internal.wake_wait_seen_for, CliWakeCtx, .wake = &s_profile_wake, .seen = seen,
                         .milliseconds_u64 = until - now);
    }
    TEST_ASSERT_NOT_NULL(cellul.find(&(CatenaFinitaCfg){
        .src = s_profile_reports, .cap = sizeof(s_profile_reports), .other = "out here", .other_cap = CLI_POOL_BYTES}));
    TEST_ASSERT_NOT_NULL(cellul.find(&(CatenaFinitaCfg){
        .src = s_profile_reports, .cap = sizeof(s_profile_reports), .other = "err here", .other_cap = CLI_POOL_BYTES}));
    TEST_ASSERT_NOT_NULL(cellul.find(&(CatenaFinitaCfg){.src = s_profile_reports,
                                                        .cap = sizeof(s_profile_reports),
                                                        .other = "The run ended.",
                                                        .other_cap = CLI_POOL_BYTES}));
}

void test_with_no_session_nothing_runs_and_a_stop_of_every_session_and_of_the_profile_changes_nothing(void)
{
    cli_debug_stop_all();
    TEST_ASSERT_FALSE(cli_debug_running());
    cli_debug_stop_all();
    cli_profile_stop();
    TEST_ASSERT_FALSE(cli_debug_running());
}
